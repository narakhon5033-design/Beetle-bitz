// Home-screen widget link (Android App Widget + iOS WidgetKit).
//
// The widget is drawn natively and cannot run the game, so this file:
//   1. sends a small snapshot of the rearing boxes (picture, stage, bars, care menu
//      choices, time multiplier) to the native BeetleWidget plugin, which stores it
//      where the widget can read it;
//   2. runs the care / training / time-speed command when the player picks one on the
//      widget. The widget opens the app with a link like
//      beetlebitz://care?t=2&a=feed&v=soil and the game's own action runs, so the
//      rules, prices and minigames are exactly the same as in the game.
//
// The game code sits inside a { } block, so its variables are not on window.
// scripts/sync-game.mjs adds window.BeetleGame.peek(), which hands them over.
import { Capacitor, registerPlugin } from '@capacitor/core';
import { App } from '@capacitor/app';

const Widget = registerPlugin('BeetleWidget');
const SAVE_KEY = 'beetlebitz.v1';
const ACTS = ['open', 'feed', 'mist', 'clean', 'jelly', 'train', 'speed'];
const SPEEDS = [[0, 'หยุดเวลา'], [1, 'x1'], [4, 'x4'], [12, 'x12']];

function game(name) {
  try { const p = window.BeetleGame && window.BeetleGame.peek && window.BeetleGame.peek(); return p ? p[name] : undefined } catch (e) { return undefined }
}
const call = (name, ...a) => { const f = game(name); try { return typeof f === 'function' ? f(...a) : undefined } catch (e) { return undefined } };

function state() {
  const S = game('S');
  if (S && S.tanks) return S;
  try { return JSON.parse(localStorage.getItem(SAVE_KEY) || 'null') } catch (e) { return null }
}

const BARS = {
  larva: [['อาหาร', 'nut'], ['ความชื้น', 'moist'], ['เติบโต', 'growth']],
  pupa: [['ความชื้น', 'moist'], ['ดักแด้', 'pupa'], ['สุขภาพ', 'hp']],
  adult: [['อิ่ม', 'hunger'], ['พลังงาน', 'energy'], ['บาดเจ็บ', 'inj']]
};
const num = v => Math.max(0, Math.min(100, Math.round(+v || 0)));

// Menu choices for one rearing box. Each choice is {a: action, v: value, l: label}.
// When a menu has no choice, why[menu] tells the player the reason.
function careMenus(c, SP) {
  const acts = { feed: [], mist: [], clean: [], train: [] }, why = {};
  if (!c) { for (const k in acts) why[k] = 'ตู้ว่าง ซื้อหนอนในเกมก่อน'; return { acts, why } }
  if (c.dead) { for (const k in acts) why[k] = 'ตายแล้ว เปิดเกมเพื่อฝัง'; return { acts, why } }
  const sp = SP && SP[c.sp] || {}, G = call('grOf', c.sp) || {};
  if (c.stage === 'larva') {
    const F = call('foodOf', c) || G.food || game('FOOD') || {};
    acts.feed = Object.entries(F).map(([k, f]) => ({ a: 'feed', v: k, l: `${k === sp.pref ? '♥' : ''}${f.n} ${f.price}` }));
    acts.mist = [{ a: 'mist', v: '', l: 'พ่นน้ำ' }];
    acts.clean = [{ a: 'clean', v: '', l: `${G.clean || 'เปลี่ยนดิน'} 10` }];
    why.train = 'ฝึกได้ตอนโตเต็มวัย';
  } else if (c.stage === 'pupa') {
    why.feed = 'ดักแด้ไม่กินอาหาร';
    acts.mist = [{ a: 'mist', v: '', l: 'พ่นน้ำเบา ๆ' }];
    why.clean = 'ห้ามรบกวนดักแด้';
    why.train = 'ฝึกได้ตอนโตเต็มวัย';
  } else {
    acts.feed = [{ a: 'jelly', v: '', l: `${G.adultFood || 'เยลลี่'} 4` }];
    why.mist = 'ตัวเต็มวัยไม่ต้องพ่นน้ำ';
    why.clean = 'ตัวเต็มวัยไม่ต้องเปลี่ยนดิน';
    const b = call('binds', c) || {};
    if (b.canTrain) acts.train = [['atk', 'ดันขอนไม้ ATK'], ['def', 'รับแรงปะทะ DEF'], ['spd', 'ไต่กิ่งไม้ SPD']].map(([v, l]) => ({ a: 'train', v, l }));
    else why.train = c.trainN >= 3 ? 'วันนี้ฝึกครบ 3 ครั้งแล้ว' : 'พลังงานหรือความอิ่มไม่พอ';
  }
  for (const k in acts) if (!acts[k].length && !why[k]) why[k] = 'ตอนนี้ใช้ไม่ได้';
  return { acts, why };
}

export function snapshot() {
  const S = state();
  if (!S || !Array.isArray(S.tanks)) return null;
  const SP = game('SP');
  const clock = game('clock');
  const tanks = S.tanks.map((c, i) => {
    const { acts, why } = careMenus(c, SP);
    if (!c) return { i, empty: true, n: `ตู้ ${i + 1}`, st: 'ตู้ว่าง', acts, why, bars: [] };
    const b = c.dead ? {} : (call('binds', c) || {});
    const warn = (call('warns', c) || [])[0] || '';
    return {
      i, empty: false, dead: !!c.dead,
      n: String(c.name || ''), sp: (SP && SP[c.sp] && SP[c.sp].n) || '',
      st: call('stageLabel', c) || c.stage,
      warn: c.dead ? 'ตายแล้ว' : warn,
      bars: c.dead ? [] : (BARS[c.stage] || []).map(([l, k]) => ({ l, v: num(b[k]) })),
      img: call('thumb', c) || '',
      acts, why
    };
  });
  return {
    v: 1, at: Date.now(),
    clock: typeof clock === 'function' ? clock(S.gm || 0) : '',
    speed: +S.speed || 0,
    coins: Math.floor(S.coins || 0),
    speeds: SPEEDS.map(([v, l]) => ({ a: 'speed', v: String(v), l: (v === +S.speed ? '• ' : '') + l })),
    tanks
  };
}

let lastSent = '', lastAt = 0;
async function push(force) {
  const snap = snapshot();
  if (!snap) return;
  const { at, ...rest } = snap, sig = JSON.stringify(rest);
  if (!force && sig === lastSent && Date.now() - lastAt < 5 * 60000) return;
  lastSent = sig; lastAt = Date.now();
  try { await Widget.update({ data: JSON.stringify(snap) }) } catch (e) { console.warn('widget update failed', e) }
}

// beetlebitz://care?t=2&a=feed&v=soil
export function parseLink(url) {
  let u;
  try { u = new URL(url) } catch (e) { return null }
  if (u.protocol !== 'beetlebitz:') return null;
  const t = parseInt(u.searchParams.get('t') || '0', 10), a = u.searchParams.get('a') || 'open', v = u.searchParams.get('v') || '';
  if (!ACTS.includes(a) || !(t >= 0 && t < 12) || !/^[a-z0-9]{0,12}$/.test(v)) return null;
  return { t, a, v };
}

function whenGameReady() {
  return new Promise(resolve => {
    const tick = () => { const A = game('ACT'), S = game('S'); if (A && S && S.tanks) setTimeout(resolve, 600); else setTimeout(tick, 200) };
    tick();
  });
}

async function runLink(url) {
  const cmd = parseLink(url);
  if (!cmd) return;
  await whenGameReady();
  const ACT = game('ACT');
  if (cmd.a === 'speed') { ACT.speed(cmd.v); push(true); return }
  if (game('busy')) { call('toast', 'ปิดหน้าต่างที่เปิดอยู่ก่อน แล้วค่อยดูแลจากวิดเจ็ตอีกครั้ง', 1); return }
  ACT.tab('farm');
  if (game('S').tanks[cmd.t] !== undefined) ACT.sel(String(cmd.t));
  if (cmd.a !== 'open' && typeof ACT[cmd.a] === 'function') ACT[cmd.a](cmd.v);
  push(true);
}

export function startWidget() {
  if (!Capacitor.isNativePlatform()) return;
  App.addListener('appUrlOpen', e => runLink(e.url));
  App.getLaunchUrl().then(r => { if (r && r.url) runLink(r.url) }).catch(() => {});
  whenGameReady().then(() => push(true));
  setInterval(() => push(false), 20000);
  document.addEventListener('visibilitychange', () => { if (document.hidden) push(true) });
  App.addListener('pause', () => push(true));
}
