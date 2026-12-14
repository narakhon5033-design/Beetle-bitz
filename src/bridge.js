// Beetle Bitz platform bridge.
//
// The game was written for the claude.ai artifact runtime, which gives it
// window.claude.use('user') and window.claude.use('db'). This file provides the same
// two services on top of Firebase, so the game's own online code (friends, chat,
// market, raid, PVP) runs unchanged inside the mobile app. It also adds:
//   - cloud save of the local game save (survives reinstall / new phone once the
//     account is linked)
//   - the premium gem shop (RevenueCat store purchases + server-side cosmetic gacha)
//   - "delete my account", which both stores require
//
// With an empty firebase config the bridge does nothing and the game stays offline.
import { initializeApp } from 'firebase/app';
import { getAuth, onAuthStateChanged, signInAnonymously, connectAuthEmulator } from 'firebase/auth';
import {
  getFirestore, collection, doc, query, orderBy, limit, where, onSnapshot,
  getDoc, getDocs, setDoc, deleteDoc, runTransaction, connectFirestoreEmulator
} from 'firebase/firestore';
import { getFunctions, httpsCallable, connectFunctionsEmulator } from 'firebase/functions';
import { Capacitor } from '@capacitor/core';

const CFG = window.BEETLE_CONFIG || {};
const SAVE_KEY = 'beetlebitz.v1';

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
      if (name === 'db') return makeDb(fs, call, user.uid);
      return null;
    }
  };

  ready.then(user => {
    cloudSave(fs, user.uid);
    inbox(fs, user.uid);
    gemShop(fs, call, user.uid);
  });
}

/* ---------- db adapter: the artifact db API on Firestore ---------- */
const meta = s => ({ fromCache: s.metadata.fromCache, hasPendingWrites: s.metadata.hasPendingWrites });
const wrapDoc = s => ({ id: s.id, exists: s.exists(), data: () => s.data(), metadata: meta(s) });
const wrapQuery = s => ({ docs: s.docs.map(wrapDoc), size: s.size, empty: s.empty, metadata: meta(s) });

function makeDb(fs, call, uid) {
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
    onSnapshot(next, err) { return onSnapshot(this.q(), s => next(wrapQuery(s)), err) }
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
    if (this === localStorage && k === SAVE_KEY) { if (blocked) return; dirty = true }
    return rawSet.call(this, k, v);
  };
  const readLocal = () => { try { return JSON.parse(localStorage.getItem(SAVE_KEY)) } catch (e) { return null } };
  const push = async () => {
    if (!dirty || blocked) return;
    dirty = false;
    const json = localStorage.getItem(SAVE_KEY);
    if (!json) return;
    try { await setDoc(ref, { json, last: (readLocal() || {}).last || Date.now(), v: 1 }) } catch (e) { dirty = true }
  };

  getDoc(ref).then(s => {
    const cloud = s.exists() ? s.data() : null, local = readLocal();
    // A newer save in the cloud (other phone, reinstall): load it once and restart the game.
    if (cloud && cloud.json && (!local || cloud.last > (local.last || 0) + 60000) && !sessionStorage.getItem('bb.restored')) {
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
function gemShop(fs, call, uid) {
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

  const css = document.createElement('style');
  css.textContent = `
  #bbGemBtn{position:fixed;right:max(10px,env(safe-area-inset-right));bottom:max(10px,env(safe-area-inset-bottom));z-index:50;
    font:600 15px "Kanit",sans-serif;background:#34241a;color:#f6ead4;border:2px solid #4f3826;border-radius:22px;padding:8px 14px;box-shadow:0 3px 0 #0006}
  #bbShop{position:fixed;inset:0;z-index:60;background:#000a;display:grid;place-items:center;padding:16px}
  #bbShop[hidden]{display:none}
  #bbShop .b{background:#2a1d14;border:2px solid #4f3826;border-radius:10px;max-width:460px;width:100%;max-height:90vh;overflow:auto;padding:18px;color:#f6ead4}
  #bbShop h2{font-family:"Kanit",sans-serif;margin:0 0 6px}#bbShop .n{color:#c4ad8c;font-size:14px}
  #bbShop .g{display:grid;gap:8px;margin:12px 0}#bbShop table{width:100%;font-size:14px;border-collapse:collapse}
  #bbShop td{padding:3px 0;border-bottom:1px solid #4f3826}#bbShop .r{display:flex;gap:8px;flex-wrap:wrap;margin-top:10px}
  #bbShop .x{color:#ef5a3f}`;
  document.head.appendChild(css);
  const btn = document.createElement('button');
  btn.id = 'bbGemBtn';
  btn.onclick = () => { box.hidden = false; paint() };
  const box = document.createElement('div');
  box.id = 'bbShop'; box.hidden = true;
  box.onclick = e => { if (e.target === box) box.hidden = true; const a = e.target.dataset && e.target.dataset.bb; if (a) act(a) };
  document.body.append(btn, box);

  const esc = s => String(s).replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
  const pct = x => (x * 100).toFixed(0) + '%';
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
        <a class="n" href="privacy.html" target="_blank">นโยบายความเป็นส่วนตัว</a>
        <button data-bb="delete">ลบบัญชี</button><button data-bb="close">ปิด</button></div></div>`;
  }

  async function act(a) {
    if (a === 'close') { box.hidden = true; return }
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
      } else if (a === 'delete') {
        if (!confirm('ลบบัญชีและข้อมูลทั้งหมดบนเซิร์ฟเวอร์ รวมถึงเพชรที่เหลือ ย้อนกลับไม่ได้ ยืนยันไหม')) { busy = false; paint(); return }
        await call('deleteAccount')();
        localStorage.removeItem(SAVE_KEY);
        location.reload();
      }
    } catch (e) {
      const code = (e && e.code) || '';
      msg = '!' + (code.includes('failed-precondition') ? 'เพชรไม่พอ' : e && e.userCancelled ? 'ยกเลิกการซื้อ' : 'ทำรายการไม่สำเร็จ ลองใหม่อีกครั้ง');
    }
    busy = false; paint();
  }
  paint();
}
