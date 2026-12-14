// Beetle Bitz platform bridge.
//
// The game was written for the claude.ai artifact runtime, which gives it
// window.claude.use('user') and window.claude.use('db'). This file provides the same
// two services on top of Firebase, so the game's own online code (friends, chat,
// market, raid, PVP) runs unchanged inside the mobile app. It also adds:
//   - cloud save of the local game save (survives reinstall / new phone once the
//     account is linked)
//   - the premium gem shop (RevenueCat store purchases + server-side cosmetic gacha)
//   - account panel: link Google / Apple login, block and report players in chat,
//     "delete my account" (all required by the stores)
//
// With an empty firebase config the bridge does nothing and the game stays offline.
import { initializeApp } from 'firebase/app';
import {
  getAuth, onAuthStateChanged, signInAnonymously, connectAuthEmulator, GoogleAuthProvider, OAuthProvider,
  linkWithCredential, linkWithPopup, signInWithCredential
} from 'firebase/auth';
import {
  getFirestore, collection, doc, query, orderBy, limit, where, onSnapshot,
  getDoc, getDocs, setDoc, deleteDoc, runTransaction, connectFirestoreEmulator
} from 'firebase/firestore';
import { getFunctions, httpsCallable, connectFunctionsEmulator } from 'firebase/functions';
import { Capacitor } from '@capacitor/core';
import { startWidget } from './widget.js';

const CFG = window.BEETLE_CONFIG || {};
const esc = s => String(s).replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
const SAVE_KEY = 'beetlebitz.v1';

startWidget(); // home-screen widget works offline too
if (CFG.firebase && CFG.firebase.apiKey) start();

function start() {
  const app = initializeApp(CFG.firebase);
  const auth = getAuth(app);
  const fs = getFirestore(app);
  const fns = getFunctions(app, CFG.functionsRegion || 'asia-southeast1');
  const call = name => httpsCallable(fns, name);
  if (CFG.emulator) { // local testing with `firebase emulators:start`
    connectAuthEmulator(auth, 'http://127.0.0.1:9099', { disableWarnings: true });
    connectFirestoreEmulator(fs, '127.0.0.1', 8081);
    connectFunctionsEmulator(fns, '127.0.0.1', 5001);
  }

  const ready = new Promise(resolve => {
    const off = onAuthStateChanged(auth, u => {
      if (u) { off(); resolve(u) } else signInAnonymously(auth).catch(e => console.warn('sign-in failed', e));
    });
  });

  window.claude = {
    async use(name) {
      const user = await ready;
      if (name === 'user') return { id: async () => user.uid };
      if (name === 'db') return makeDb(fs, call, user.uid, chat);
      return null;
    }
  };

  const chat = chatSafety(fs, call);
  ready.then(user => {
    chat.load(user.uid);
    cloudSave(fs, user.uid);
    inbox(fs, user.uid);
    const ui = panels();
    gemShop(fs, call, user.uid, ui);
    accountPanel(auth, call, user, chat, ui);
  });
}

/* ---------- db adapter: the artifact db API on Firestore ---------- */
const meta = s => ({ fromCache: s.metadata.fromCache, hasPendingWrites: s.metadata.hasPendingWrites });
const wrapDoc = s => ({ id: s.id, exists: s.exists(), data: () => s.data(), metadata: meta(s) });
const wrapQuery = s => ({ docs: s.docs.map(wrapDoc), size: s.size, empty: s.empty, metadata: meta(s) });

function makeDb(fs, call, uid, chat) {
  // Writes that affect other players go through Cloud Functions, which check the rules.
  const routes = [
    [/^claims\/([^/]+)$/, (m, data) => call('marketClaim')({ offerId: m[1], ...data })],
    [/^raids\/([^/]+)\/hits\/([^/]+)$/, (m, data) => call('raidHit')({ rid: m[1], ...data })]
  ];

  class Query {
    constructor(path, cons = []) { this.path = path; this.cons = cons }
    orderBy(f, dir) { return new Query(this.path, [...this.cons, orderBy(f, dir)]) }
    limit(n) { return new Query(this.path, [...this.cons, limit(n)]) }
    where(f, op, v) { return new Query(this.path, [...this.cons, where(f, op, v)]) }
    q() { return query(collection(fs, this.path), ...this.cons) }
    onSnapshot(next, err) {
      if (this.path === 'chat') return chat.watch(this.q(), next, err);
      return onSnapshot(this.q(), s => next(wrapQuery(s)), err);
    }
    async get() { return wrapQuery(await getDocs(this.q())) }
  }

  class Doc {
    constructor(path) { this.path = path; this.ref = doc(fs, path) }
    async get() { return wrapDoc(await getDoc(this.ref)) }
    onSnapshot(next, err) { return onSnapshot(this.ref, s => next(wrapDoc(s)), err) }
    async set(data) {
      for (const [re, fn] of routes) { const m = re.exec(this.path); if (m) return fn(m, data) }
      return setDoc(this.ref, data);
    }
    delete() { return deleteDoc(this.ref) }
    async acquire({ holder = uid, ttlMs = 5000 } = {}) {
      const lref = doc(fs, 'locks', this.path.replace(/\//g, '__'));
      try {
        const ok = await runTransaction(fs, async tx => {
          const cur = (await tx.get(lref)).data();
          if (cur && cur.holder !== uid && cur.exp > Date.now()) return false;
          tx.set(lref, { holder: uid, exp: Date.now() + Math.min(ttlMs, 30000) });
          return true;
        });
        return { acquired: ok, release: () => deleteDoc(lref).catch(() => {}) };
      } catch (e) { return { acquired: false, release() {} } }
    }
  }

  return { collection: p => new Query(p), doc: p => new Doc(p) };
}

/* ---------- cloud save ---------- */
function cloudSave(fs, uid) {
  const ref = doc(fs, 'saves', uid);
  let dirty = false, blocked = false;
  const rawSet = Storage.prototype.setItem;
  Storage.prototype.setItem = function (k, v) {
    if (this === localStorage && k === SAVE_KEY) { if (blocked || window.BeetlePlatformSwitching) return; dirty = true }
    return rawSet.call(this, k, v);
  };
  const readLocal = () => { try { return JSON.parse(localStorage.getItem(SAVE_KEY)) } catch (e) { return null } };
  const push = async () => {
    if (!dirty || blocked || window.BeetlePlatformSwitching) return;
    dirty = false;
    const json = localStorage.getItem(SAVE_KEY);
    if (!json) return;
    try { await setDoc(ref, { json, last: (readLocal() || {}).last || Date.now(), v: 1 }) } catch (e) { dirty = true }
  };

  getDoc(ref).then(s => {
    const cloud = s.exists() ? s.data() : null, local = readLocal();
    // A newer save in the cloud (other phone, reinstall): load it once and restart the game.
    // After switching to an existing Google/Apple account, always take that account's save.
    const force = sessionStorage.getItem('bb.forceCloud');
    sessionStorage.removeItem('bb.forceCloud');
    if (cloud && cloud.json && (force || !local || cloud.last > (local.last || 0) + 60000) && !sessionStorage.getItem('bb.restored')) {
      sessionStorage.setItem('bb.restored', '1');
      rawSet.call(localStorage, SAVE_KEY, cloud.json);
      blocked = true; // stop the running game from overwriting it on the way out
      location.reload();
      return;
    }
    dirty = true; push();
  }).catch(() => {});
  setInterval(push, 30000);
  document.addEventListener('visibilitychange', () => { if (document.hidden) setTimeout(push, 50) });
}

/* ---------- inbox: server-granted items (premium gacha) into the local save ---------- */
function inbox(fs, uid) {
  onSnapshot(collection(fs, 'inbox', uid, 'items'), async s => {
    const G = window.BeetleGame;
    if (!G || s.empty) return;
    const st = G.state();
    st.platformRx = st.platformRx || [];
    const fresh = s.docs.filter(d => !st.platformRx.includes(d.id));
    if (fresh.length) {
      st.platformRx = [...st.platformRx, ...fresh.map(d => d.id)].slice(-300);
      G.grant(fresh.map(d => { const x = d.data(); return { t: x.t, k: x.k, r: x.r } }));
    }
    for (const d of s.docs) deleteDoc(d.ref).catch(() => {});
  }, () => {});
}

/* ---------- premium gem shop ---------- */
function gemShop(fs, call, uid, ui) {
  let gems = 0, packages = [], purchases = null, busy = false, msg = '';
  const native = Capacitor.isNativePlatform();
  const rcKey = native && CFG.revenuecat && CFG.revenuecat[Capacitor.getPlatform()];

  onSnapshot(doc(fs, 'wallets', uid), s => { gems = (s.data() || {}).gems || 0; paint() }, () => {});

  if (rcKey) {
    import('@revenuecat/purchases-capacitor').then(async ({ Purchases }) => {
      await Purchases.configure({ apiKey: rcKey, appUserID: uid });
      purchases = Purchases;
      const o = await Purchases.getOfferings();
      packages = (o.current && o.current.availablePackages) || [];
      paint();
    }).catch(e => console.warn('RevenueCat', e));
  }

  const btn = ui.button('bbGemBtn', () => { box.hidden = false; paint() });
  const box = ui.modal(a => act(a));
  function paint() {
    btn.textContent = `💎 ${gems}`;
    if (box.hidden) return;
    const shop = packages.length
      ? packages.map((p, i) => `<button data-bb="buy:${i}">${esc(p.product.title || p.product.identifier)} · ${esc(p.product.priceString)}</button>`).join('')
      : `<p class="n">${native ? 'กำลังโหลดร้านค้า…' : 'ซื้อเพชรได้ในแอปบน Android และ iOS'}</p>`;
    box.innerHTML = `<div class="b">
      <h2>ร้านเพชรพรีเมียม 💎 ${gems}</h2>
      <p class="n">เพชรพรีเมียม (แยกจากเพชรธรรมดาในเกม) ใช้หมุนตู้กาชาของแต่ง คือสกินและของตกแต่งตู้ เท่านั้น ไม่เพิ่มพลังด้วง</p>
      <div class="g">${shop}</div>
      <h2>ตู้กาชาพรีเมียม</h2>
      <div class="r"><button data-bb="pull:1">หมุน 1 ครั้ง (30 💎)</button><button data-bb="pull:10">หมุน 10 ครั้ง (270 💎)</button></div>
      <table><tr><td>SSR</td><td>3%</td></tr><tr><td>SR</td><td>17%</td></tr><tr><td>R</td><td>80%</td></tr></table>
      <p class="n">การันตี SR ขึ้นไปทุก 10 ครั้ง และ SSR ภายใน 60 ครั้ง ของที่ได้เข้ากระเป๋าในเกมทันที</p>
      ${msg ? `<p class="${msg.startsWith('!') ? 'x' : 'n'}">${esc(msg.replace(/^!/, ''))}</p>` : ''}
      <div class="r">${native && packages.length ? '<button data-bb="restore">กู้คืนการซื้อ</button>' : ''}
        <button data-bb="close">ปิด</button></div></div>`;
  }

  async function act(a) {
    if (busy) return;
    busy = true; msg = ''; paint();
    try {
      if (a.startsWith('buy:')) {
        await purchases.purchasePackage({ aPackage: packages[+a.slice(4)] });
        msg = 'ซื้อสำเร็จ เพชรจะเข้าภายในไม่กี่วินาที';
      } else if (a === 'restore') {
        await purchases.restorePurchases(); msg = 'กู้คืนแล้ว';
      } else if (a.startsWith('pull:')) {
        const r = await call('gachaPull')({ n: +a.slice(5) });
        const G = window.BeetleGame, nm = it => (G && G.name ? G.name(it) : it.k);
        msg = 'ได้: ' + r.data.items.map(it => `${it.r} ${nm(it)}`).join(', ');
      }
    } catch (e) {
      const code = (e && e.code) || '';
      msg = '!' + (code.includes('failed-precondition') ? 'เพชรไม่พอ' : e && e.userCancelled ? 'ยกเลิกการซื้อ' : 'ทำรายการไม่สำเร็จ ลองใหม่อีกครั้ง');
    }
    busy = false; paint();
  }
  paint();
}

/* ---------- shared floating buttons + modal ---------- */
function panels() {
  const css = document.createElement('style');
  css.textContent = `
  .bbDock{position:fixed;right:max(10px,env(safe-area-inset-right));bottom:max(10px,env(safe-area-inset-bottom));z-index:50;display:flex;gap:8px}
  .bbDock button{font:600 15px "Kanit",sans-serif;background:#34241a;color:#f6ead4;border:2px solid #4f3826;border-radius:22px;padding:8px 14px;box-shadow:0 3px 0 #0006;min-height:40px}
  .bbModal{position:fixed;inset:0;z-index:60;background:#000a;display:grid;place-items:center;padding:16px}
  .bbModal[hidden]{display:none}
  .bbModal .b{background:#2a1d14;border:2px solid #4f3826;border-radius:10px;max-width:460px;width:100%;max-height:90vh;overflow:auto;padding:18px;color:#f6ead4}
  .bbModal h2{font-family:"Kanit",sans-serif;margin:14px 0 6px}.bbModal h2:first-child{margin-top:0}.bbModal .n{color:#c4ad8c;font-size:14px}
  .bbModal .g{display:grid;gap:8px;margin:12px 0}.bbModal table{width:100%;font-size:14px;border-collapse:collapse}
  .bbModal td{padding:4px 0;border-bottom:1px solid #4f3826;vertical-align:top}.bbModal .r{display:flex;gap:8px;flex-wrap:wrap;margin-top:10px;align-items:center}
  .bbModal .x{color:#ef5a3f}.bbModal a{color:#ffb627}.bbModal td button{min-height:36px;padding:4px 10px;margin:2px}`;
  document.head.appendChild(css);
  const dock = document.createElement('div');
  dock.className = 'bbDock';
  document.body.appendChild(dock);
  return {
    button(id, onclick) {
      const b = document.createElement('button');
      b.id = id; b.onclick = onclick;
      dock.appendChild(b);
      return b;
    },
    modal(act) {
      const m = document.createElement('div');
      m.className = 'bbModal'; m.hidden = true;
      m.onclick = e => {
        if (e.target === m) { m.hidden = true; return }
        const a = e.target.closest && e.target.closest('[data-bb]');
        if (!a) return;
        if (a.dataset.bb === 'close') m.hidden = true; else act(a.dataset.bb);
      };
      document.body.appendChild(m);
      return m;
    }
  };
}

/* ---------- chat safety: hide blocked players, remember who spoke for reporting ---------- */
function chatSafety(fs, call) {
  let uid = null, blocked = new Set(), last = null;
  const watchers = new Set();
  const speakers = new Map(); // uid -> { nick, msgs: [latest texts] }
  const deliver = () => {
    if (!last) return;
    const docs = last.docs.filter(d => !blocked.has(d.id));
    const snap = { docs: docs.map(wrapDoc), size: docs.length, empty: !docs.length, metadata: meta(last) };
    watchers.forEach(w => w(snap));
  };
  const api = {
    load(id) {
      uid = id;
      getDoc(doc(fs, 'blocks', id)).then(s => { blocked = new Set((s.data() || {}).ids || []); deliver() }).catch(() => {});
    },
    watch(q, next, err) {
      watchers.add(next);
      const off = onSnapshot(q, s => {
        last = s;
        speakers.clear();
        for (const d of s.docs) {
          const x = d.data() || {};
          const msgs = Array.isArray(x.msgs) ? x.msgs.filter(m => m && typeof m.x === 'string').slice(-3).map(m => m.x.slice(0, 200)) : [];
          if (d.id !== uid && msgs.length) speakers.set(d.id, { nick: String(x.nick || '').slice(0, 20), msgs });
        }
        deliver();
      }, err);
      return () => { watchers.delete(next); off() };
    },
    speakers: () => [...speakers.entries()],
    blockedList: () => [...blocked],
    isBlocked: id => blocked.has(id),
    async setBlocked(id, on) {
      if (on) blocked.add(id); else blocked.delete(id);
      deliver();
      await setDoc(doc(fs, 'blocks', uid), { ids: [...blocked].slice(-500) });
    },
    report(id, reason) {
      const sp = speakers.get(id) || {};
      return call('reportPlayer')({ target: id, reason, nick: sp.nick || '', text: (sp.msgs || []).join(' | ') });
    }
  };
  return api;
}

/* ---------- account: login, block/report, privacy, delete ---------- */
function accountPanel(auth, call, user, chat, ui) {
  const native = Capacitor.isNativePlatform();
  const platform = Capacitor.getPlatform();
  let busy = false, msg = '', reportFor = null;
  const btn = ui.button('bbAccBtn', () => { box.hidden = false; paint() });
  btn.textContent = '👤';
  const box = ui.modal(a => act(a));
  const REASONS = [['abuse', 'หยาบคาย ด่าทอ'], ['spam', 'สแปม โฆษณา'], ['sexual', 'เนื้อหาทางเพศ'], ['cheat', 'โกงเกม'], ['other', 'อื่น ๆ']];
  const providerName = { 'google.com': 'Google', 'apple.com': 'Apple' };

  function paint() {
    if (box.hidden) return;
    const u = auth.currentUser || user;
    const linked = u.providerData.map(p => providerName[p.providerId]).filter(Boolean);
    const login = linked.length
      ? `<p>เชื่อมกับ ${linked.join(' และ ')} แล้ว เซฟเกมจะตามไปทุกเครื่องที่ล็อกอินบัญชีนี้</p>`
      : `<p class="n">ตอนนี้เล่นแบบไม่ระบุตัวตน ถ้าลบแอปหรือเปลี่ยนเครื่อง เซฟจะหาย ล็อกอินเพื่อเก็บเซฟไว้กับบัญชี</p>
         <div class="r"><button data-bb="link:google">ล็อกอินด้วย Google</button>${platform !== 'android' ? '<button data-bb="link:apple">ล็อกอินด้วย Apple</button>' : ''}</div>`;
    const sp = chat.speakers();
    const rows = sp.length
      ? sp.map(([id, s]) => `<tr><td><b>${esc(s.nick || 'ผู้เล่น')}</b><div class="n">${esc(s.msgs[s.msgs.length - 1])}</div></td>
          <td style="text-align:right;white-space:nowrap"><button data-bb="report:${esc(id)}">รายงาน</button><button data-bb="block:${esc(id)}">บล็อก</button></td></tr>`).join('')
      : '<tr><td class="n">ยังไม่มีผู้เล่นคนอื่นพูดในแชท</td></tr>';
    const bl = chat.blockedList();
    const reportBox = reportFor
      ? `<div class="g"><b>รายงาน ${esc((sp.find(([id]) => id === reportFor) || [, { nick: '' }])[1].nick)} เพราะ</b>
          ${REASONS.map(([k, t]) => `<button data-bb="reason:${k}">${t}</button>`).join('')}<button data-bb="reason:">ยกเลิก</button></div>` : '';
    box.innerHTML = `<div class="b">
      <h2>บัญชี</h2>${login}
      <h2>ผู้เล่นในแชท</h2>
      <p class="n">บล็อกแล้วจะไม่เห็นข้อความของคนนั้นอีก รายงานแล้วทีมงานจะตรวจสอบ ถ้าโดนรายงานจากหลายคน ระบบจะปิดแชทของคนนั้นทันที 24 ชั่วโมง</p>
      ${reportBox}<table>${rows}</table>
      ${bl.length ? `<p class="n">บล็อกไว้ ${bl.length} คน <button data-bb="unblockall">เลิกบล็อกทั้งหมด</button></p>` : ''}
      ${msg ? `<p class="${msg.startsWith('!') ? 'x' : 'n'}">${esc(msg.replace(/^!/, ''))}</p>` : ''}
      <div class="r"><a href="privacy.html" target="_blank">นโยบายความเป็นส่วนตัว</a>
        <button data-bb="delete">ลบบัญชี</button><button data-bb="close">ปิด</button></div></div>`;
  }

  async function credentialFor(kind) {
    const { FirebaseAuthentication } = await import('@capacitor-firebase/authentication');
    if (kind === 'google') {
      const r = await FirebaseAuthentication.signInWithGoogle({ skipNativeAuth: true });
      return GoogleAuthProvider.credential(r.credential.idToken);
    }
    const r = await FirebaseAuthentication.signInWithApple({ skipNativeAuth: true });
    return new OAuthProvider('apple.com').credential({ idToken: r.credential.idToken, rawNonce: r.credential.nonce });
  }

  async function link(kind, testCred) {
    const provider = kind === 'google' ? new GoogleAuthProvider() : new OAuthProvider('apple.com');
    let used = null;
    try {
      if (native || testCred) { used = testCred || await credentialFor(kind); await linkWithCredential(auth.currentUser, used) }
      else await linkWithPopup(auth.currentUser, provider);
      msg = 'เชื่อมบัญชีเรียบร้อย';
    } catch (e) {
      if (e && e.code === 'auth/credential-already-in-use') {
        // That Google/Apple account already has its own save: switch to it.
        const cred = (kind === 'google' ? GoogleAuthProvider : OAuthProvider).credentialFromError(e) || used;
        if (!cred || !confirm('บัญชีนี้เคยใช้เล่นเกมแล้ว จะสลับไปใช้เซฟของบัญชีนั้นไหม เซฟที่เล่นอยู่ในเครื่องนี้ตอนนี้จะหายไป')) { msg = '!ยกเลิกแล้ว'; return }
        await signInWithCredential(auth, cred);
        window.BeetlePlatformSwitching = true;
        localStorage.removeItem(SAVE_KEY);
        sessionStorage.removeItem('bb.restored');
        sessionStorage.setItem('bb.forceCloud', '1');
        location.reload();
        return;
      }
      console.warn('link failed', e && e.code, e && e.message);
      if (e && e.code === 'auth/email-already-in-use') { msg = '!อีเมลนี้ผูกกับบัญชีเกมอื่นอยู่แล้ว ลองล็อกอินด้วยวิธีที่เคยใช้ครั้งก่อน'; return }
      msg = '!' + (e && /cancel/i.test(String(e.code || e.message)) ? 'ยกเลิกการล็อกอิน' : 'ล็อกอินไม่สำเร็จ ลองใหม่อีกครั้ง');
    }
  }

  // Emulator only: lets automated tests link a fake Google account (the emulator accepts JSON id tokens).
  if (CFG.emulator) window.BeetlePlatformTest = {
    linkGoogle: async claims => { await link('google', GoogleAuthProvider.credential(JSON.stringify(claims))); return msg }
  };

  async function act(a) {
    if (busy) return;
    if (a.startsWith('report:')) { reportFor = a.slice(7); msg = ''; paint(); return }
    busy = true; msg = '';
    try {
      if (a.startsWith('link:')) await link(a.slice(5));
      else if (a.startsWith('block:')) { await chat.setBlocked(a.slice(6), true); msg = 'บล็อกแล้ว' }
      else if (a === 'unblockall') { for (const id of chat.blockedList()) await chat.setBlocked(id, false); msg = 'เลิกบล็อกแล้ว' }
      else if (a.startsWith('reason:')) {
        const reason = a.slice(7), target = reportFor;
        reportFor = null;
        if (reason) {
          await chat.report(target, reason);
          await chat.setBlocked(target, true);
          msg = 'ส่งรายงานแล้ว และบล็อกผู้เล่นคนนี้ให้แล้ว ขอบคุณที่ช่วยดูแลชุมชน';
        }
      } else if (a === 'delete') {
        if (!confirm('ลบบัญชีและข้อมูลทั้งหมดบนเซิร์ฟเวอร์ รวมถึงเพชรที่เหลือ ย้อนกลับไม่ได้ ยืนยันไหม')) { busy = false; return }
        await call('deleteAccount')();
        window.BeetlePlatformSwitching = true;
        localStorage.removeItem(SAVE_KEY);
        location.reload();
      }
    } catch (e) { msg = '!ทำรายการไม่สำเร็จ ลองใหม่อีกครั้ง' }
    busy = false; paint();
  }
}
