// Copies the latest game HTML (exported from the claude.ai artifact) into web/index.html
// and wires in the mobile/online platform layer. Safe to run again after every game update.
//
//   node scripts/sync-game.mjs path/to/exported-index.html
//
// What it does:
//  1. Adds <script src="platform/config.js"> and <script src="platform/bridge.js"> to <head>.
//     bridge.js provides window.claude.use('user'|'db') on top of Firebase, so the game's
//     existing online code (friends, chat, market, raid, PVP) runs unchanged.
//  2. Exposes a tiny hook (window.BeetleGame) just before boot() so the premium gem shop
//     can hand cosmetics it bought server-side to the game, and the home-screen widget
//     can read the rearing boxes and run care actions (game code lives inside a { } block,
//     so its variables are not on window).
//  3. Makes the daily reset, raid boss and market hours follow Thai time (UTC+7) on every
//     phone, so they match the server wherever the player is.
//  4. Rewrites the offline hints that mention claude.ai.
//  5. Extracts SKINS/DECOR rarities into functions/cosmetics.json for the server gacha.
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const MARK = '<!-- beetle-platform -->';

// Names the widget may read. Older game versions lack some, so each one is guarded.
const PEEK = ['ACT', 'SP', 'FOOD', 'clock', 'grOf', 'foodOf', 'binds', 'warns', 'stageLabel', 'thumb', 'toast'];
const HOOK = 'window.BeetleGame={grant(items){for(const it of items)grant(it);save();render(true)},name:it=>itemName(it),save:()=>{save()},state:()=>S,' +
  `peek:()=>({S,busy,${PEEK.map(n => `${n}:typeof ${n}==='undefined'?undefined:${n}`).join(',')}})};/*beetle-hook*/\n`;

// Puts the current hook just before boot(); replaces an older hook if there is one.
export function hook(html) {
  html = html.replace(/window\.BeetleGame=\{.*\};(\/\*beetle-hook\*\/)?\n/, '');
  const boot = html.lastIndexOf('boot();');
  if (boot < 0) throw new Error('boot(); not found – game structure changed, update sync-game.mjs');
  return html.slice(0, boot) + HOOK + html.slice(boot);
}

export function wire(html) {
  html = hook(html);
  if (html.includes(MARK)) return html;
  if (!html.includes('</head>')) throw new Error('no </head> found');
  // viewport-fit=cover lets the game use the full screen on notched phones.
  html = html.replace(/<meta name="viewport" content="([^"]*)">/, (m, c) =>
    c.includes('viewport-fit') ? m : `<meta name="viewport" content="${c},viewport-fit=cover">`);
  return html.replace('</head>',
    `${MARK}\n<script src="platform/config.js"></script>\n<script src="platform/bridge.js"></script>\n</head>`);
}

// Thai-time patch. Each entry: [name, exact original code, replacement]. Idempotent.
const TH = 'const thNow=()=>{const d=new Date(Date.now()+7*3600e3);return{y:d.getUTCFullYear(),m:d.getUTCMonth(),d:d.getUTCDate(),h:d.getUTCHours()}};/*th-time*/';
const TH_PATCHES = [
  ['today',
    "const today=()=>{const d=new Date();return d.getFullYear()+'-'+pad(d.getMonth()+1)+'-'+pad(d.getDate())};",
    TH + "const today=()=>{const t=thNow();return t.y+'-'+pad(t.m+1)+'-'+pad(t.d)};"],
  ['yday',
    "const yday=()=>{const d=new Date();d.setDate(d.getDate()-1);return d.getFullYear()+'-'+pad(d.getMonth()+1)+'-'+pad(d.getDate())};",
    "const yday=()=>{const d=new Date(Date.now()+7*3600e3-864e5);return d.getUTCFullYear()+'-'+pad(d.getUTCMonth()+1)+'-'+pad(d.getUTCDate())};"],
  ['raidNow',
    "function raidNow(){const d=new Date(),h=d.getHours(),i=RAIDH.indexOf(h);return i<0?null:{rid:today()+'-'+h,boss:RBOSS[i],end:new Date(d.getFullYear(),d.getMonth(),d.getDate(),h+1).getTime()}}",
    "function raidNow(){const t=thNow(),h=t.h,i=RAIDH.indexOf(h);return i<0?null:{rid:today()+'-'+h,boss:RBOSS[i],end:Date.UTC(t.y,t.m,t.d,h+1)-7*3600e3}}"],
  ['nextRaidText',
    "function nextRaidText(){const h=new Date().getHours(),n=RAIDH.find(x=>x>h);return n?`วันนี้ ${n}:00 น.`:`พรุ่งนี้ ${RAIDH[0]}:00 น.`}",
    "function nextRaidText(){const h=thNow().h,n=RAIDH.find(x=>x>h);return n?`วันนี้ ${n}:00 น. (เวลาไทย)`:`พรุ่งนี้ ${RAIDH[0]}:00 น. (เวลาไทย)`}"]
];

// Offline hints in the game talk about claude.ai; in the app the fix is just a connection.
const APP_TEXT = [
  ['ระบบเพื่อนทำงานเมื่อเปิดเกมจากลิงก์บน claude.ai และลงชื่อเข้าใช้อยู่ เพื่อนที่จะเล่นด้วยต้องได้รับเชิญเป็นผู้ร่วมเล่น ระหว่างนี้',
   'ระบบเพื่อนต้องต่ออินเทอร์เน็ต ลองเช็กสัญญาณแล้วเปิดเกมใหม่ ระหว่างนี้'],
  ['เปิดเกมจากลิงก์บน claude.ai และลงชื่อเข้าใช้ เพื่อเห็นร้านของผู้เล่นคนอื่น', 'ต่ออินเทอร์เน็ตแล้วเปิดเกมใหม่ เพื่อเห็นร้านของผู้เล่นคนอื่น'],
  ['เปิดเกมจากลิงก์บน claude.ai และลงชื่อเข้าใช้ แล้วชวนเพื่อนมาตีบอสด้วยกัน', 'ต่ออินเทอร์เน็ตแล้วเปิดเกมใหม่ แล้วชวนเพื่อนมาตีบอสด้วยกัน']
];

export function appText(html) {
  for (const [from, to] of APP_TEXT) html = html.split(from).join(to);
  if (html.includes('claude.ai')) console.warn('!! game text still mentions claude.ai – add it to APP_TEXT in sync-game.mjs');
  return html;
}

export function thaiTime(html) {
  const missing = [];
  for (const [name, from, to] of TH_PATCHES) {
    if (html.includes(to)) continue;
    if (html.includes(from)) html = html.replace(from, to);
    else missing.push(name);
  }
  if (missing.length) console.warn(`!! Thai-time patch: game code changed for ${missing.join(', ')} – those still use the phone's clock; update TH_PATCHES`);
  return html;
}

export function cosmetics(html) {
  const table = name => {
    const m = html.match(new RegExp(`const ${name}=\\{([\\s\\S]*?)\\}\\};`));
    if (!m) throw new Error(`${name} table not found`);
    const out = {};
    for (const x of m[1].matchAll(/([a-z0-9_]+):\{n:'[^']*',r:'(N|R|SR|SSR)'/g)) out[x[1]] = x[2];
    return out;
  };
  return { skins: table('SKINS'), decor: table('DECOR') };
}

export function raidHours(html) {
  const m = html.match(/const RAIDH=\[([\d,]+)\]/);
  return m ? m[1].split(',').map(Number) : null;
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const src = process.argv[2] || join(root, 'web/index.html');
  let html = readFileSync(src, 'utf8');
  const cos = cosmetics(html);
  const hours = raidHours(html);
  const server = readFileSync(join(root, 'functions/catalog.js'), 'utf8').match(/RAID_HOURS = \[([\d, ]+)\]/)[1].replace(/ /g, '');
  if (hours && hours.join() !== server)
    console.warn(`!! Game raid hours [${hours}] differ from server [${server}] – update functions/catalog.js`);
  writeFileSync(join(root, 'web/index.html'), appText(thaiTime(wire(html))));
  writeFileSync(join(root, 'functions/cosmetics.json'), JSON.stringify(cos, null, 2) + '\n');
  console.log(`web/index.html updated; ${Object.keys(cos.skins).length} skins, ${Object.keys(cos.decor).length} decor`);
}
