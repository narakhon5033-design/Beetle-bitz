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
//     can hand cosmetics it bought server-side to the game.
//  3. Extracts SKINS/DECOR rarities into functions/cosmetics.json for the server gacha.
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const MARK = '<!-- beetle-platform -->';

export function wire(html) {
  if (html.includes(MARK)) return html;
  if (!html.includes('</head>')) throw new Error('no </head> found');
  const boot = html.lastIndexOf('boot();');
  if (boot < 0) throw new Error('boot(); not found – game structure changed, update sync-game.mjs');
  const hook = 'window.BeetleGame={grant(items){for(const it of items)grant(it);save();render(true)},name:it=>itemName(it),save:()=>{save()},state:()=>S};\n';
  html = html.slice(0, boot) + hook + html.slice(boot);
  // viewport-fit=cover lets the game use the full screen on notched phones.
  html = html.replace(/<meta name="viewport" content="([^"]*)">/, (m, c) =>
    c.includes('viewport-fit') ? m : `<meta name="viewport" content="${c},viewport-fit=cover">`);
  return html.replace('</head>',
    `${MARK}\n<script src="platform/config.js"></script>\n<script src="platform/bridge.js"></script>\n</head>`);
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
  writeFileSync(join(root, 'web/index.html'), wire(html));
  writeFileSync(join(root, 'functions/cosmetics.json'), JSON.stringify(cos, null, 2) + '\n');
  console.log(`web/index.html updated; ${Object.keys(cos.skins).length} skins, ${Object.keys(cos.decor).length} decor`);
}
