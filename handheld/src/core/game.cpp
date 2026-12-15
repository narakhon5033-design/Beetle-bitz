#include "game.h"
#include <string.h>

namespace bb {

const char *const NAMES[] = {"KHAO", "DAM", "THONG", "KHUN", "SUEA", "FAI",  "PAYU", "HIN",
                             "MAKHAM", "KAFAE", "KOKO", "PHET", "TAWAN", "INSI", "LOM", "KRADUK"};
const int NAME_COUNT = sizeof(NAMES) / sizeof(NAMES[0]);

static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static uint32_t xs(uint32_t &s) {
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  return s;
}

void worldInit(World &w, uint32_t now) {
  memset(&w, 0, sizeof(w));
  w.magic = SAVE_MAGIC;
  w.lastSim = now;
}

void startLarva(Beetle &b, uint8_t species, uint8_t nameIdx, uint32_t now) {
  memset(&b, 0, sizeof(b));
  b.stage = LARVA;
  b.species = species;
  b.nameIdx = nameIdx;
  b.born = b.stageAt = now;
  b.food = SOIL;
  b.foodLeft = 70;
  b.moist = 60;
}

void feedLarva(Beetle &b, Food f) {
  if (b.stage != LARVA) return;
  // Swapping food type replaces what is left; topping up the same food adds.
  if (b.food != f) b.foodLeft = 0;
  b.food = f;
  b.foodLeft = clampf(b.foodLeft + 60, 0, 100);
  b.heat = clampf(b.heat + FOODS[f].heat, 0, 100);
}

void waterLarva(Beetle &b) {
  if (b.stage != LARVA) return;
  b.moist = clampf(b.moist + 30, 0, 100);
}

bool cleanTank(World &w, Beetle &b, uint32_t now, uint32_t rnd) {
  if (b.stage == LARVA) {
    b.dirt = 0;
    b.mold = b.mites = false;
    b.tMold = b.tMites = 0;
    b.heat *= 0.5f;
    b.stress = clampf(b.stress + 22, 0, 100);  // digging it up is scary
    if (b.stress >= 100) {
      killBeetle(w, b, C_STRESS, now);
      return true;
    }
  } else if (b.stage == PUPA) {
    if (rnd % 100 < 35) {  // breaking the pupal chamber is often fatal
      killBeetle(w, b, C_PUPA, now);
      return true;
    }
  } else if (b.stage == ADULT) {
    b.injury = clampf(b.injury - 5, 0, 100);
  }
  return false;
}

void feedJelly(Beetle &b) {
  if (b.stage != ADULT) return;
  b.hunger = clampf(b.hunger - 45, 0, 100);
  b.tHunger = 0;
}

static uint8_t baseStat(const Species &s, int stat) {
  switch (stat) {
    case 0: return s.hp;
    case 1: return s.atk;
    case 2: return s.def;
    default: return s.spd;
  }
}

int trainingCap(const Beetle &b, int stat) {
  // Training can add at most 25% of the species' base value to each stat.
  return baseStat(SPECIES[b.species], stat) / 4;
}

int applyTraining(Beetle &b, int stat, int hits) {
  if (b.stage != ADULT || b.stamina < 1) return 0;
  b.stamina -= 1;
  b.hunger = clampf(b.hunger + 12, 0, 100);
  int cap = trainingCap(b, stat);
  int remaining = cap - b.trained[stat];
  if (remaining <= 0) return 0;
  // Diminishing returns: the closer to the cap, the smaller the gain.
  int gain = (int)(hits * 0.07f * remaining + 0.5f);
  if (gain < 1 && hits >= 3) gain = 1;
  if (gain > remaining) gain = remaining;
  b.trained[stat] += gain;
  uint8_t *p = stat == 0 ? &b.hp : stat == 1 ? &b.atk : stat == 2 ? &b.def : &b.spd;
  *p = (uint8_t)(*p + gain > 255 ? 255 : *p + gain);
  return gain;
}

int courseStat(int course, int which) {
  static const int S[2][2] = {{1, 2}, {3, 0}};
  return S[course & 1][which & 1];
}

void applyCourse(Beetle &b, int course, int hits, int &gain1, int &gain2) {
  gain1 = gain2 = 0;
  if (b.stage != ADULT || b.stamina < 1) return;
  gain1 = applyTraining(b, courseStat(course, 0), hits);
  b.stamina += 1;  // the second stat rides on the same session
  b.hunger = clampf(b.hunger - 12, 0, 100);
  gain2 = applyTraining(b, courseStat(course, 1), hits);
}

float careQuality(const Beetle &b) { return b.careN > 0 ? b.careSum / b.careN : 0.5f; }

int readyAdults(const World &w, uint8_t out[SLOTS]) {
  int n = 0;
  for (int i = 0; i < SLOTS; i++)
    if (w.slot[i].stage == ADULT && w.slot[i].injury < 80) out[n++] = i;
  return n;
}

void killBeetle(World &w, Beetle &b, Cause c, uint32_t now) {
  if (b.stage == DEAD || b.stage == EMPTY) return;
  bool adult = b.stage == ADULT;
  b.stage = DEAD;
  b.cause = c;
  b.died = now;
  BookEntry e;
  e.species = b.species;
  e.nameIdx = b.nameIdx;
  e.sizeMm = adult ? b.sizeMm : 0;
  e.hp = b.hp;
  e.atk = b.atk;
  e.def = b.def;
  e.spd = b.spd;
  e.cause = c;
  e.wins = b.wins;
  e.losses = b.losses;
  e.born = b.born;
  e.died = now;
  e.reachedAdult = adult;
  if (w.bookCount < BOOK_MAX) {
    w.book[w.bookCount++] = e;
  } else {  // full: drop the oldest entry
    memmove(&w.book[0], &w.book[1], sizeof(BookEntry) * (BOOK_MAX - 1));
    w.book[BOOK_MAX - 1] = e;
  }
}

void archiveDead(World &w, int i) {
  if (w.slot[i].stage == DEAD) memset(&w.slot[i], 0, sizeof(Beetle));
}

static void becomeAdult(Beetle &b, uint32_t now, uint32_t &rng) {
  const Species &s = SPECIES[b.species];
  float q = careQuality(b);           // 0..1
  float mult = 0.85f + 0.20f * q;     // good care: up to +5%, bad care: -15%
  auto st = [&](uint8_t base, float g) {
    float v = base * mult + g;
    return (uint8_t)clampf(v, 1, 255);
  };
  b.hp = st(s.hp, b.gHp);
  b.atk = st(s.atk, b.gAtk);
  b.def = st(s.def, b.gDef);
  b.spd = st(s.spd, b.gSpd);
  float sizeT = clampf(q * 0.85f + (xs(rng) % 16) / 100.0f, 0, 1);
  b.sizeMm = (uint8_t)(s.mmMin + (s.mmMax - s.mmMin) * sizeT);
  b.stage = ADULT;
  b.stageAt = now;
  b.hunger = 20;
  b.stamina = 3;
  b.injury = 0;
}

uint8_t alertsFor(const Beetle &b) {
  uint8_t a = 0;
  if (b.stage == LARVA) {
    if (b.foodLeft < 15) a |= AL_FOOD;
    if (b.moist < 25 || b.moist > 88) a |= AL_WATER;
    if (b.dirt > 70) a |= AL_DIRTY;
    if (b.mold || b.mites || b.heat > 70) a |= AL_SICK;
  } else if (b.stage == ADULT) {
    if (b.hunger > 70) a |= AL_HUNGRY;
  }
  return a;
}

// One simulated minute for one beetle. Returns event alerts.
static uint8_t stepMinute(World &w, Beetle &b, uint32_t now, uint32_t &rng) {
  const float H = 1.0f / 60.0f;  // fraction of an hour
  if (b.stage == LARVA) {
    const FoodInfo &f = FOODS[b.food];
    const Species &s = SPECIES[b.species];
    bool eating = b.foodLeft > 0;
    b.foodLeft = clampf(b.foodLeft - 5.0f * f.grow * H, 0, 100);  // ~20 h per refill
    b.moist = clampf(b.moist - 3.3f * H, 0, 100);
    b.heat = clampf(b.heat - 1.5f * H, 0, 100);
    b.dirt = clampf(b.dirt + 2.5f * H, 0, 100);
    b.stress = clampf(b.stress - 2.0f * H, 0, 100);
    bool goodMoist = b.moist >= 30 && b.moist <= 85;

    float care = 0;
    care += eating ? 1 : 0;
    care += goodMoist ? 1 : 0.3f;
    care += b.dirt < 60 ? 1 : 0.4f;
    care += b.heat < 50 ? 1 : 0.3f;
    care += b.stress < 50 ? 1 : 0.5f;
    care += (!b.mold && !b.mites) ? 1 : 0.2f;
    care /= 6;
    b.careSum += care;
    b.careN += 1;

    if (eating) {
      float pref = (b.food == s.pref) ? 1.3f : 1.0f;
      b.growth += LARVA_GROW_PER_HOUR * f.grow * (goodMoist ? 1.0f : 0.5f) * H;
      float k = pref * care * H;
      b.gHp += f.gHp * k;
      b.gAtk += f.gAtk * k;
      b.gDef += f.gDef * k;
      b.gSpd += f.gSpd * k;
    }
    // danger timers
    b.tStarve = eating ? 0 : b.tStarve + 1;
    b.tDry = b.moist < 12 ? b.tDry + 1 : 0;
    b.tWet = b.moist > 92 ? b.tWet + 1 : 0;
    b.tHeat = b.heat > 75 ? b.tHeat + 1 : 0;
    if (!b.mold && b.dirt > 70 && b.moist > 70 && xs(rng) % 1500 == 0) b.mold = true;
    if (!b.mites && b.dirt > 85 && xs(rng) % 2000 == 0) b.mites = true;
    if (b.mold) b.tMold++;
    if (b.mites) b.tMites++;

    Cause c = C_NONE;
    if (b.tStarve > 18 * 60) c = C_STARVE;
    else if (b.tDry > 12 * 60) c = C_DRY;
    else if (b.tWet > 10 * 60) c = C_WET;
    else if (b.tHeat > 4 * 60) c = C_HEAT;
    else if (b.tMold > 24 * 60) c = C_MOLD;
    else if (b.tMites > 30 * 60) c = C_MITES;
    if (c != C_NONE) {
      killBeetle(w, b, c, now);
      return AL_DIED;
    }
    if (b.growth >= 100) {
      b.growth = 100;
      b.stage = PUPA;
      b.stageAt = now;
      return AL_EVOLVE;
    }
  } else if (b.stage == PUPA) {
    if (now - b.stageAt >= PUPA_TIME) {
      becomeAdult(b, now, rng);
      return AL_EVOLVE;
    }
  } else if (b.stage == ADULT) {
    const Species &s = SPECIES[b.species];
    b.hunger = clampf(b.hunger + (100.0f / 26.0f) * H, 0, 100);
    b.tHunger = b.hunger >= 100 ? b.tHunger + 1 : 0;
    b.injury = clampf(b.injury - (b.hunger < 70 ? 3.0f : 0.5f) * H, 0, 100);
    b.stamina = clampf(b.stamina + H / 3.0f, 0, 3);
    if (b.tHunger > 12 * 60) {
      killBeetle(w, b, C_HUNGER, now);
      return AL_DIED;
    }
    if (now - b.stageAt > (uint32_t)s.lifeDays * DAY) {
      killBeetle(w, b, C_OLD, now);
      return AL_DIED;
    }
  }
  return 0;
}

uint8_t worldCatchUp(World &w, uint32_t now, uint32_t seed) {
  uint8_t ev = 0;
  if (now < w.lastSim) {  // clock moved backwards: just resync
    w.lastSim = now;
    return 0;
  }
  // Never simulate more than 30 days in one go (e.g. a dead battery).
  if (now - w.lastSim > 30 * DAY) w.lastSim = now - 30 * DAY;
  uint32_t rng = seed ^ w.lastSim ^ 0x9E3779B9u;
  if (!rng) rng = 1;
  while (now - w.lastSim >= MIN) {
    w.lastSim += MIN;
    for (int i = 0; i < SLOTS; i++) ev |= stepMinute(w, w.slot[i], w.lastSim, rng);
  }
  for (int i = 0; i < SLOTS; i++) ev |= alertsFor(w.slot[i]);
  return ev;
}

}  // namespace bb
