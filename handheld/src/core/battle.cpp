#include "battle.h"
#include "creatures.h"
#include <string.h>

namespace bb {

uint32_t battleRand(Battle &b) {
  uint32_t &s = b.rng;
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  return s;
}

Fighter fighterFromBeetle(const Beetle &be, int8_t slot, uint8_t el) {
  Fighter f;
  memset(&f, 0, sizeof(f));
  f.el = (Element)(el % EL_COUNT);
  f.species = be.species;
  f.nameIdx = be.nameIdx;
  f.sizeMm = be.sizeMm;
  // Injured beetles enter with less HP.
  f.maxHp = be.hp;
  f.hp = (int16_t)(be.hp * (1.0f - be.injury / 200.0f));
  if (f.hp < 1) f.hp = 1;
  f.atk = be.atk;
  f.def = be.def;
  f.spd = be.spd;
  f.defMult = 1;
  f.slot = slot;
  f.injury = be.injury;
  f.redEye = be.redEye;
  return f;
}

void applyLevel(Fighter &f, int lv) {
  float m = levelMult(lv);
  auto up = [&](uint8_t v) { return (uint8_t)(v * m > 255 ? 255 : v * m); };
  float hpFrac = f.maxHp > 0 ? (float)f.hp / f.maxHp : 1;
  f.maxHp = (int16_t)(f.maxHp * m);
  f.hp = (int16_t)(f.maxHp * hpFrac);
  if (f.hp < 1) f.hp = 1;
  f.atk = up(f.atk);
  f.def = up(f.def);
  f.spd = up(f.spd);
}

FighterWire wireFromFighter(const Fighter &f) {
  FighterWire w;
  w.species = f.species;
  w.nameIdx = f.nameIdx;
  w.hp = (uint8_t)(f.maxHp > 255 ? 255 : f.maxHp);
  w.atk = f.atk;
  w.def = f.def;
  w.spd = f.spd;
  w.injury = (uint8_t)f.injury;
  w.sizeMm = f.sizeMm;
  w.el = f.el;
  return w;
}

Fighter fighterFromWire(const FighterWire &w) {
  Beetle be;
  memset(&be, 0, sizeof(be));
  be.species = w.species < SPECIES_COUNT ? w.species : 0;
  be.nameIdx = w.nameIdx % NAME_COUNT;
  be.hp = w.hp;
  be.atk = w.atk;
  be.def = w.def;
  be.spd = w.spd;
  be.injury = w.injury > 100 ? 100 : w.injury;
  be.sizeMm = w.sizeMm;
  return fighterFromBeetle(be, -1, w.el);
}

Fighter cpuFighter(uint32_t &rng, int league) {
  auto r = [&]() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
  };
  Beetle be;
  memset(&be, 0, sizeof(be));
  be.species = r() % SPECIES_COUNT;
  be.nameIdx = r() % NAME_COUNT;
  const Species &s = SPECIES[be.species];
  // League 1 is weaker than a well raised beetle, league 5 is close to a
  // perfectly raised and fully trained one.
  float m = 0.82f + 0.09f * league + (r() % 7) / 100.0f;
  be.hp = (uint8_t)(s.hp * m);
  be.atk = (uint8_t)(s.atk * m);
  be.def = (uint8_t)(s.def * m);
  be.spd = (uint8_t)(s.spd * m);
  be.sizeMm = (uint8_t)(s.mmMin + (s.mmMax - s.mmMin) * (0.35f + 0.12f * league + (r() % 10) / 100.0f));
  return fighterFromBeetle(be, -1, (uint8_t)(r() % EL_BASIC));
}

Fighter bossFighter(uint32_t now, int team) {
  Beetle be;
  memset(&be, 0, sizeof(be));
  uint8_t kind = bossKind(now);
  be.species = CREATURE_BASE[kind];  // a venomous creature with a beetle's fighting stats
  const Species &s = SPECIES[be.species];
  be.hp = s.hp;
  be.atk = (uint8_t)(s.atk * 1.15f);
  be.def = (uint8_t)(s.def * 1.05f);
  be.spd = s.spd;
  // a giant: a third bigger than the record beetle of its kind
  be.sizeMm = CREATURE_MM[kind];
  Fighter f = fighterFromBeetle(be, -1, bossElement(now));
  f.boss = (uint8_t)(kind + 1);
  if (team < 1) team = 1;
  if (team > 3) team = 3;
  f.maxHp = f.hp = (int16_t)(be.hp * BOSS_HP * team / 3);
  return f;
}

Fighter storyFighter(int s, int idx, int team) {
  Beetle be;
  memset(&be, 0, sizeof(be));
  be.species = (uint8_t)((s * 7 + idx * 3 + 2) % STORY_SPECIES);
  be.nameIdx = (uint8_t)((s * 5 + idx) % NAME_COUNT);
  const Species &sp = SPECIES[be.species];
  // stage 1 is easy, stage 50 is tougher than the gold ring league
  int n = storyEnemies(s);
  float m = n == 1 ? 0.75f + 0.03f * s : n == 2 ? 0.95f + 0.02f * (s - 8) : 0.86f + 0.0135f * (s - 20);
  if (s % 10 == 9) m = 0.87f + 0.0046f * s;  // the chapter boss: big, but no team
  be.hp = (uint8_t)(sp.hp * m > 255 ? 255 : sp.hp * m);
  be.atk = (uint8_t)(sp.atk * m);
  be.def = (uint8_t)(sp.def * m);
  be.spd = (uint8_t)(sp.spd * m);
  be.sizeMm = (uint8_t)(sp.mmMin + (sp.mmMax - sp.mmMin) * (0.3f + 0.014f * s));
  bool boss = s % 10 == 9;
  if (boss) be.sizeMm = (uint8_t)(sp.mmMax * 5 / 4 > 255 ? 255 : sp.mmMax * 5 / 4);
  Fighter f = fighterFromBeetle(be, -1, (uint8_t)((s * 3 + idx) % EL_BASIC));
  if (boss) {
    if (team < 1) team = 1;
    f.maxHp = f.hp = (int16_t)(be.hp * (0.5f + 0.95f * team));
  }
  return f;
}

void battleStart(Battle &b, uint32_t seed) {
  b.act[0] = b.act[1] = 0;
  b.rng = seed ? seed : 1;
  b.round = 0;
  b.evN = 0;
  b.winner = -1;
  b.stack[0] = b.stack[1] = 0;
}

void makeReel(const Fighter &f, Symbol out[REEL]) {
  // Base layout; heavy injury swaps attacks for misses.
  static const Symbol base[REEL] = {S_TACKLE, S_GRAB, S_MISS, S_SPECIAL, S_TACKLE, S_GUARD, S_GRAB, S_CRIT};
  memcpy(out, base, sizeof(base));
  if (f.injury >= 40) out[4] = S_MISS;
  if (f.injury >= 65) out[6] = S_MISS;
}

float reelSpeed(const Fighter &f) {
  float v = 13.0f - f.spd / 5.0f;
  return v < 6 ? 6 : (v > 12 ? 12 : v);
}

static Fighter &cur(Battle &b, int side) { return b.t[side][b.act[side]]; }

static int calcDamage(Battle &b, const Fighter &a, const Fighter &d, int power, bool pierce,
                      bool &effective, bool elemental) {
  // element skills get the full element match-up, plain moves a small one
  float el = elMult(a.el, d.el);
  if (!elemental) el = el > 1 ? 1.15f : el < 1 ? 0.92f : 1.0f;
  effective = el > 1;
  float base = power + a.atk * 0.5f;
  float def = pierce ? 0 : d.def * d.defMult;
  float v = base * el * (100.0f / (100.0f + def * 2.0f));
  v *= 0.9f + (battleRand(b) % 21) / 100.0f;
  if (d.guard) v *= 0.4f;
  int dmg = (int)(v + 0.5f);
  return dmg < 1 ? 1 : dmg;
}

static void push(Battle &b, uint8_t side, Symbol s, int dmg, bool ko, bool eff) {
  if (b.evN >= 8) return;
  b.ev[b.evN++] = {side, s, (int16_t)dmg, ko, eff};
}

static bool alive(const Fighter &f) { return f.hp > 0; }

static void hit(Battle &b, int side, Symbol s, int power, bool pierce, float scale = 1) {
  Fighter &a = cur(b, side);
  Fighter &d = cur(b, 1 - side);
  if (!alive(d)) return;
  bool eff;
  scale *= 1.0f + SHAKE_BONUS * (b.pw[side] > 100 ? 100 : b.pw[side]) / 100.0f;
  scale *= STACK_MULT[b.stack[side] & 3];
  int dmg = (int)(calcDamage(b, a, d, power, pierce, eff, s == S_ELEM1 || s == S_ELEM2) * scale + 0.5f);
  if (dmg < 1) dmg = 1;
  d.hp -= dmg;
  if (d.hp < 0) d.hp = 0;
  push(b, side, s, dmg, d.hp == 0, eff);
}

// Fire, thunder and water skills may leave the rival burning, stunned or dizzy.
static void elementEffect(Battle &b, const Fighter &a, Fighter &d) {
  if (!alive(d)) return;
  int r = (int)(battleRand(b) % 100);
  switch (a.el) {
    case FIRE: if (r < BURN_CHANCE) d.burn = BURN_ROUNDS; break;
    case THUNDER: if (r < STUN_CHANCE) d.stun = 1; break;
    case WATER: if (r < DIZZY_CHANCE) d.dizzy = 2; break;
    default: break;
  }
}

static void doAction(Battle &b, int side, Symbol s) {
  Fighter &a = cur(b, side);
  Fighter &d = cur(b, 1 - side);
  if (!alive(a) || !alive(d)) return;
  if (a.stun) {
    a.stun = 0;
    push(b, side, S_MISS, 0, false, false);
    return;
  }
  switch (s) {
    case S_TACKLE:
    case S_GRAB:
    case S_CRIT:
      hit(b, side, s, SYMBOL_POWER[s], false);
      break;
    case S_SPECIAL: {
      int p = SYMBOL_POWER[S_SPECIAL];
      switch (SPECIES[a.species].fx) {
        case FX_DEFDOWN:
          hit(b, side, s, p, false);
          d.defMult *= 0.75f;
          break;
        case FX_DOUBLE:
        case FX_MULTI:
          hit(b, side, s, p, false, 0.6f);
          hit(b, side, s, p, false, 0.6f);
          break;
        case FX_ALL: {
          hit(b, side, s, p, false);
          // splash damage on the next beetle waiting in the enemy team
          int n = b.act[1 - side] + 1;
          if (n < TEAM && alive(b.t[1 - side][n])) {
            Fighter &nx = b.t[1 - side][n];
            int sp = nx.hp / 8 + 3;
            nx.hp = nx.hp > sp ? nx.hp - sp : 1;
          }
          break;
        }
        case FX_HEAVY:
          hit(b, side, s, p + 8, false);
          break;
        case FX_DRAIN: {
          int before = d.hp;
          hit(b, side, s, p, false);
          int heal = (before - d.hp) / 2;
          a.hp = a.hp + heal > a.maxHp ? a.maxHp : a.hp + heal;
          break;
        }
        case FX_PIERCE:
          hit(b, side, s, p, true);
          break;
        case FX_STUN:
          hit(b, side, s, p - 4, false);
          if (alive(d)) d.stun = 1;
          break;
        case FX_BLEED:
          hit(b, side, s, p - 4, false);
          d.bleed = 3;
          break;
      }
      break;
    }
    case S_ELEM1:
      hit(b, side, s, SYMBOL_POWER[s], false);
      elementEffect(b, a, d);
      break;
    case S_ELEM2: {  // element ultimate: a hit plus the element's own effect
      int before = d.hp;
      hit(b, side, s, SYMBOL_POWER[s], false);
      int dealt = before - d.hp;
      elementEffect(b, a, d);
      switch (a.el) {
        case EARTH: a.defMult *= 0.8f; break;            // hard shell: takes less damage
        case WATER: a.hp = a.hp + dealt / 2 > a.maxHp ? a.maxHp : a.hp + dealt / 2; break;  // heals
        case WIND: hit(b, side, s, SYMBOL_POWER[s] / 2, false); break;  // a second gust
        case LIGHT: a.hp = a.hp + a.maxHp / 6 > a.maxHp ? a.maxHp : a.hp + a.maxHp / 6; break;
        case DARK: d.defMult *= 0.75f; break;             // weakens the shell
        case NORMAL:                                       // prism: shell down and a heal
          d.defMult *= 0.85f;
          a.hp = a.hp + a.maxHp / 10 > a.maxHp ? a.maxHp : a.hp + a.maxHp / 10;
          break;
        default: break;
      }
      break;
    }
    case S_ST0: case S_ST1: case S_ST2: case S_ST3: case S_ST4:
    case S_ST5: case S_ST6: case S_ST7: case S_ST8: case S_ST9: {
      const StorySkill &k = STORY_SKILL[s - S_ST0];
      int p = k.power;
      switch (k.fx) {
        case SFX_SHELL: hit(b, side, s, p, false); a.defMult *= 0.85f; break;
        case SFX_BLEED: hit(b, side, s, p, false); if (alive(d)) d.bleed = 3; break;
        case SFX_STUN: hit(b, side, s, p, false); if (alive(d)) d.stun = 1; break;
        case SFX_DRAIN: {
          int before = d.hp;
          hit(b, side, s, p, false);
          int heal = (before - d.hp) / 2;
          a.hp = a.hp + heal > a.maxHp ? a.maxHp : a.hp + heal;
          break;
        }
        case SFX_PIERCE: hit(b, side, s, p, true); break;
        case SFX_DOUBLE: hit(b, side, s, p, false); hit(b, side, s, p, false); break;
        case SFX_TOSS: hit(b, side, s, p, false); if (alive(d)) d.defMult *= 0.7f; break;
        case SFX_KING: hit(b, side, s, p, true); if (alive(d)) d.stun = 1; break;
        default: hit(b, side, s, p, false); break;  // FIRST, HEAVY: the order is set in battleRound
      }
      break;
    }
    case S_GUARD:
    case S_MISS:
    default:
      push(b, side, s, 0, false, false);
      break;
  }
}

static void advance(Battle &b) {
  for (int s = 0; s < 2; s++) {
    while (b.act[s] < TEAM && !alive(b.t[s][b.act[s]])) b.act[s]++;
  }
  if (b.act[0] >= TEAM) b.winner = 1;
  else if (b.act[1] >= TEAM) b.winner = 0;
  if (b.winner >= 0)
    for (int s = 0; s < 2; s++)
      if (b.act[s] >= TEAM) b.act[s] = TEAM - 1;
}

void battleRound(Battle &b, Symbol p0, Symbol p1, uint8_t pw0, uint8_t pw1, uint8_t st0, uint8_t st1) {
  b.evN = 0;
  b.pw[0] = pw0;
  b.pw[1] = pw1;
  b.stack[0] = st0 & 3;
  b.stack[1] = st1 & 3;
  if (b.winner >= 0) return;
  b.round++;
  Fighter &f0 = cur(b, 0);
  Fighter &f1 = cur(b, 1);
  f0.guard = (p0 == S_GUARD);
  f1.guard = (p1 == S_GUARD);
  // Speed decides who acts first; Hercules' heavy throw always goes last.
  // QUICK JAB always goes first, METEOR DROP always last.
  bool heavy0 = (p0 == S_SPECIAL && SPECIES[f0.species].fx == FX_HEAVY) || p0 == S_ST7;
  bool heavy1 = (p1 == S_SPECIAL && SPECIES[f1.species].fx == FX_HEAVY) || p1 == S_ST7;
  bool quick0 = p0 == S_ST0, quick1 = p1 == S_ST0;
  int first;
  if (quick0 != quick1) first = quick0 ? 0 : 1;
  else if (heavy0 != heavy1) first = heavy0 ? 1 : 0;
  else if (f0.spd != f1.spd) first = f0.spd > f1.spd ? 0 : 1;
  else first = battleRand(b) & 1;
  Symbol picks[2] = {p0, p1};
  doAction(b, first, picks[first]);
  doAction(b, 1 - first, picks[1 - first]);
  // bleeding
  for (int s = 0; s < 2; s++) {
    Fighter &f = cur(b, s);
    if (f.bleed && f.hp > 0) {
      f.bleed--;
      f.hp = f.hp > 4 ? f.hp - 4 : 0;
    }
    if (f.burn && f.hp > 0) {  // burning: a fixed loss every round
      f.burn--;
      f.hp = f.hp > BURN_HP ? f.hp - BURN_HP : 0;
    }
    if (f.dizzy) f.dizzy--;  // 2 -> 1: dizzy for the next round's press; 1 -> 0: over
    f.guard = false;
  }
  advance(b);
}

}  // namespace bb
