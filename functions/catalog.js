// Server-side game rules shared by Cloud Functions.
// Keep in sync with the constants in web/index.html (scripts/sync-game.mjs checks RAIDH).

// Raid boss + market windows, Thailand time (UTC+7). Each window lasts 1 hour.
const RAID_HOURS = [12, 17, 21];
const TZ_OFFSET_H = 7;
const MARKET_TRADES_PER_DAY = 3;
const RAID_MAX_HITS = 3;
const RAID_MAX_PLAYERS = 8;
// Chat safety: this many different players reporting someone within REPORT_WINDOW_MS mutes them.
const REPORTS_TO_MUTE = 3;
const REPORT_WINDOW_MS = 7 * 24 * 3600e3;
const MUTE_MS = 24 * 3600e3;
// Highest damage one raid hit can do: 3 beetles x (skill power 26 x 2 x element 1.5 x 1.1 x 14).
const RAID_MAX_DMG_PER_HIT = 4000;

// Premium gacha: cosmetics only (skins + tank decor), so paid gems never buy power.
const PREMIUM_RATES = { SSR: 0.03, SR: 0.17, R: 0.80 };
const PREMIUM_PITY_SR = 10;   // at least SR every 10 pulls
const PREMIUM_PITY_SSR = 60;  // guaranteed SSR on pull 60
const PREMIUM_COST = { 1: 30, 10: 270 };
// Generated from the game's SKINS/DECOR tables by scripts/sync-game.mjs.
const COSMETICS = require('./cosmetics.json');
const PREMIUM_POOL = { R: [], SR: [], SSR: [] };
for (const [k, r] of Object.entries(COSMETICS.skins)) if (PREMIUM_POOL[r]) PREMIUM_POOL[r].push({ t: 'skin', k });
for (const [k, r] of Object.entries(COSMETICS.decor)) if (PREMIUM_POOL[r]) PREMIUM_POOL[r].push({ t: 'decor', k });

// Store products -> gems. Product ids must match Google Play Console / App Store Connect / RevenueCat.
const GEM_PACKS = {
  'gems_60': 60,
  'gems_330': 330,
  'gems_700': 700,
  'gems_1500': 1500
};

function thaiNow(ms = Date.now()) {
  const d = new Date(ms + TZ_OFFSET_H * 3600e3);
  const p = n => String(n).padStart(2, '0');
  return {
    hour: d.getUTCHours(),
    date: `${d.getUTCFullYear()}-${p(d.getUTCMonth() + 1)}-${p(d.getUTCDate())}`
  };
}
const windowOpen = (ms = Date.now()) => RAID_HOURS.includes(thaiNow(ms).hour);

module.exports = {
  RAID_HOURS, TZ_OFFSET_H, MARKET_TRADES_PER_DAY, RAID_MAX_HITS, RAID_MAX_PLAYERS, RAID_MAX_DMG_PER_HIT,
  REPORTS_TO_MUTE, REPORT_WINDOW_MS, MUTE_MS,
  PREMIUM_RATES, PREMIUM_PITY_SR, PREMIUM_PITY_SSR, PREMIUM_COST, PREMIUM_POOL, GEM_PACKS,
  thaiNow, windowOpen
};
