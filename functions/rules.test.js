const test = require('node:test');
const assert = require('node:assert');
const C = require('./catalog');
const { rollPremium, validRid, checkRaidHit } = require('./rules');

test('premium pool is cosmetics only', () => {
  for (const r of ['R', 'SR', 'SSR']) {
    assert.ok(C.PREMIUM_POOL[r].length > 0, r + ' empty');
    for (const it of C.PREMIUM_POOL[r]) assert.ok(['skin', 'decor'].includes(it.t));
  }
});

test('premium rates add up to 1', () => {
  const s = Object.values(C.PREMIUM_RATES).reduce((a, b) => a + b, 0);
  assert.ok(Math.abs(s - 1) < 1e-9);
});

test('SSR guaranteed by pull 60, SR every 10', () => {
  const always = () => 0.999; // worst luck: always R
  const { items } = rollPremium(60, 0, 0, always);
  assert.strictEqual(items[59].r, 'SSR');
  for (let i = 9; i < 59; i += 10) assert.strictEqual(items[i].r, 'SR');
  assert.ok(items.slice(0, 9).every(x => x.r === 'R'));
});

test('measured rates close to published rates', () => {
  let seed = 7; const rng = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
  let p = 0, s = 0; const c = { R: 0, SR: 0, SSR: 0 };
  for (let i = 0; i < 2000; i++) { const r = rollPremium(10, p, s, rng); p = r.pity; s = r.pitySSR; r.items.forEach(x => c[x.r]++) }
  assert.ok(c.SSR / 20000 > 0.025 && c.SSR / 20000 < 0.06, 'SSR ' + c.SSR);
});

test('raid id only valid during its Thai raid hour', () => {
  const at = (iso) => Date.parse(iso);
  assert.ok(validRid('2026-12-14-12', at('2026-12-14T05:30:00Z')));   // 12:30 Bangkok
  assert.ok(!validRid('2026-12-14-12', at('2026-12-14T06:01:00Z')));  // 13:01
  assert.ok(!validRid('2026-12-14-13', at('2026-12-14T06:30:00Z')));  // not a raid hour
  assert.ok(validRid('2026-12-14-21', at('2026-12-14T14:59:00Z')));   // 21:59
  assert.ok(!validRid('2026-12-13-21', at('2026-12-14T14:30:00Z')));  // wrong day
});

test('market window follows raid hours', () => {
  assert.ok(C.windowOpen(Date.parse('2026-12-14T10:15:00Z')));  // 17:15
  assert.ok(!C.windowOpen(Date.parse('2026-12-14T11:00:00Z'))); // 18:00
});

test('raid hit checks', () => {
  assert.strictEqual(checkRaidHit(null, { n: 1, dmg: 900 }), null);
  assert.ok(checkRaidHit(null, { n: 2, dmg: 900 }));
  assert.ok(checkRaidHit({ n: 3, dmg: 5000 }, { n: 4, dmg: 6000 }));
  assert.ok(checkRaidHit({ n: 1, dmg: 500 }, { n: 2, dmg: 99999 }));
  assert.ok(checkRaidHit({ n: 1, dmg: 500 }, { n: 2, dmg: 100 }));
});
