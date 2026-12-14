// Pure game-rule checks used by index.js. No Firebase imports, so they are unit-tested directly.
const C = require('./catalog');
const RANK = { R: 1, SR: 2, SSR: 3 };

// Premium capsule roll. Same pity idea as the free machine in the game:
// SR or better at least every PREMIUM_PITY_SR pulls, SSR guaranteed on pull PREMIUM_PITY_SSR.
function rollPremium(n, pity, pitySSR, rng) {
  const items = [];
  for (let i = 0; i < n; i++) {
    pity++; pitySSR++;
    let rar = 'R';
    if (pitySSR >= C.PREMIUM_PITY_SSR) rar = 'SSR';
    else {
      const r = rng();
      let acc = 0;
      for (const k of ['SSR', 'SR', 'R']) { acc += C.PREMIUM_RATES[k]; if (r < acc) { rar = k; break } }
      if (pity >= C.PREMIUM_PITY_SR && RANK[rar] < 2) rar = 'SR';
    }
    if (RANK[rar] >= 2) pity = 0;
    if (rar === 'SSR') pitySSR = 0;
    const pool = C.PREMIUM_POOL[rar];
    items.push({ ...pool[Math.floor(rng() * pool.length)], r: rar });
  }
  return { items, pity, pitySSR };
}

// Raid id from the game is "YYYY-MM-DD-H". Accept it only during that raid hour (Thai time).
function validRid(rid, now = Date.now()) {
  const m = /^(\d{4}-\d{2}-\d{2})-(\d{1,2})$/.exec(rid);
  if (!m) return false;
  const t = C.thaiNow(now);
  return Number(m[2]) === t.hour && C.RAID_HOURS.includes(t.hour) && m[1] === t.date;
}

// prev = this player's stored hit doc (or null), next = what the game wants to write.
function checkRaidHit(prev, next) {
  const pn = prev ? prev.n || 0 : 0, pd = prev ? prev.dmg || 0 : 0;
  if (!Number.isInteger(next.n) || next.n !== pn + 1) return 'hit count must go up by one';
  if (next.n > C.RAID_MAX_HITS) return 'no hits left';
  const add = Number(next.dmg) - pd;
  if (!Number.isFinite(add) || add < 0 || add > C.RAID_MAX_DMG_PER_HIT) return 'damage out of range';
  return null;
}

module.exports = { rollPremium, validRid, checkRaidHit };
