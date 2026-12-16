#include "game.h"
#include "creatures.h"
#include <stddef.h>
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

const char *const ITEM_NAME[IT_COUNT] = {"SUPER FOOD", "SPRING WATER", "VITAMIN", "SKIN PAINT", "TIME BOOST"};
const char *const SKIN_NAME[SKIN_COUNT] = {"NATURAL", "GOLD", "SAPPHIRE", "PEARL"};

const char *const DISASTER_NAME[DZ_COUNT] = {"", "FLOOD!", "HEAT WAVE!", "ANTS!", "EARTHQUAKE!"};

const SkillDef SKILLS[SK_COUNT] = {
    {1, S_TACKLE}, {1, S_GUARD}, {2, S_GRAB}, {2, S_ELEM1}, {3, S_SPECIAL}, {4, S_ELEM2}, {4, S_CRIT},
    {2, S_ST0},    {2, S_ST1},   {3, S_ST2},  {3, S_ST3},   {3, S_ST4},     {4, S_ST5},   {4, S_ST6},
    {4, S_ST7},    {5, S_ST8},   {5, S_ST9},
};

// Card-sized names (at most 7 letters) for the element skills.
static const char *const EL_SHORT1[EL_COUNT] = {"ROCK", "AQUA", "GUST", "EMBER", "SPARK", "FLASH", "SHADOW", "STAR"};
static const char *const EL_SHORT2[EL_COUNT] = {"QUAKE", "TIDAL", "TORNADO", "INFERNO", "BOLT", "HOLY", "NIGHT", "PRISM"};

const char *skillName(uint8_t species, uint8_t el, uint8_t id, bool shortName) {
  if (id >= SK_ST0 && id < SK_COUNT)
    return shortName ? STORY_SKILL[id - SK_ST0].shortName : STORY_SKILL[id - SK_ST0].name;
  bool rhino = SPECIES[species % SPECIES_COUNT].horn;
  el %= EL_COUNT;
  switch (id) {
    case SK_RAM: return "RAM";
    case SK_GUARD: return "GUARD";
    case SK_GRIP: return rhino ? "LIFT" : "PINCH";
    case SK_ELEM1: return shortName ? EL_SHORT1[el] : EL_SKILL1[el];
    case SK_SPECIAL: return shortName ? "SPECIAL" : SPECIES[species % SPECIES_COUNT].skill;
    case SK_ELEM2: return shortName ? EL_SHORT2[el] : EL_SKILL2[el];
    default: return shortName ? "CRUSH" : rhino ? "HORN CRUSH" : "JAW BREAK";
  }
}

void slotNew(World &w, int i, uint32_t rnd) {
  memset(&w.ext2[i], 0, sizeof(w.ext2[i]));
  w.ext2[i].el = (uint8_t)(rnd % EL_BASIC + 1);
  static const uint8_t START[4] = {SK_RAM, SK_GRIP, SK_ELEM1, SK_GUARD};
  memcpy(w.ext2[i].equip, START, 4);
}

const uint16_t SKILL_PRICE[SK_COUNT] = {0, 0, 0, 0, 120, 200, 300};

bool buySkill(World &w, uint8_t id) {
  if (id >= SK_ST0 || skillOwned(w, id) || w.coins < SKILL_PRICE[id]) return false;  // story skills are won
  w.coins -= SKILL_PRICE[id];
  w.skillsOwned |= (uint8_t)(1 << id);
  return true;
}

void addCoins(World &w, int n) {
  int64_t c = (int64_t)w.coins + n;
  w.coins = c < 0 ? 0 : c > COINS_MAX ? COINS_MAX : (uint32_t)c;
}

int fightCoins(bool won, bool dungeon, bool linked, bool practice, float ratio) {
  if (ratio < 0.5f) ratio = 0.5f;
  if (ratio > 2.0f) ratio = 2.0f;
  float base;
  if (linked) base = won ? 20 : 6;
  else if (practice) base = won ? 10 : 3;
  else if (dungeon) base = won ? 40 : 8;
  else base = won ? 30 : 6;
  return (int)(base * (linked ? 1.0f : ratio) + 0.5f);
}

// Skills that a save from before the shop already used stay owned.
static void ownEquipped(World &w) {
  w.skillsOwned |= SKILLS_FREE;
  for (int i = 0; i < SLOTS; i++)
    for (int k = 0; k < 4; k++)
      if (w.ext2[i].equip[k] < SK_ST0) w.skillsOwned |= (uint8_t)(1 << w.ext2[i].equip[k]);
}

// An older save ends where a newer field starts, give or take the padding
// the compiler put after its last field.
static bool savedUpTo(uint32_t n, uint32_t off) { return n >= off && n <= ((off + 3) & ~3u); }

static bool worldLoadAny(World &w, uint32_t n) {
  bool ok = false;
  if (w.magic == SAVE_MAGIC && n == sizeof(World)) return true;
  if (w.magic == SAVE_MAGIC_V13 && n == sizeof(World)) {  // same layout; worldLoad clears the red-eye byte
    w.magic = SAVE_MAGIC;
    return true;
  }
  if (w.magic == SAVE_MAGIC_V12 && savedUpTo(n, offsetof(World, pityLoss))) {
    n = offsetof(World, pityLoss);
    memset((uint8_t *)&w + n, 0, sizeof(World) - n);
    w.magic = SAVE_MAGIC;
    return true;
  }
  if (w.magic == SAVE_MAGIC_V11 && savedUpTo(n, offsetof(World, wallOffset))) {
    n = offsetof(World, wallOffset);
    memset((uint8_t *)&w + n, 0, sizeof(World) - n);
    w.magic = SAVE_MAGIC;
    return true;
  }
  if (w.magic == SAVE_MAGIC_V10 && savedUpTo(n, offsetof(World, owner))) {
    n = offsetof(World, owner);
    memset((uint8_t *)&w + n, 0, sizeof(World) - n);
    w.magic = SAVE_MAGIC;
    return true;
  }
  if (w.magic == SAVE_MAGIC_V9 && savedUpTo(n, offsetof(World, homeBg))) {
    n = offsetof(World, homeBg);
    memset((uint8_t *)&w + n, 0, sizeof(World) - n);
    w.magic = SAVE_MAGIC;
    return true;
  }
  if (w.magic == SAVE_MAGIC_V8 && savedUpTo(n, offsetof(World, lv))) {
    n = offsetof(World, lv);
    memset((uint8_t *)&w + n, 0, sizeof(World) - n);
    w.magic = SAVE_MAGIC;
    return true;
  }
  if (w.magic == SAVE_MAGIC_V7 && savedUpTo(n, offsetof(World, storyOwned))) {
    n = offsetof(World, storyOwned);
    memset((uint8_t *)&w + n, 0, sizeof(World) - n);
    w.magic = SAVE_MAGIC;
    return true;
  }
  if (w.magic == SAVE_MAGIC_V6 && savedUpTo(n, offsetof(World, coins))) {
    n = offsetof(World, coins);
    memset((uint8_t *)&w + n, 0, sizeof(World) - n);
    w.magic = SAVE_MAGIC;
    ownEquipped(w);
    return true;
  }
  if (w.magic == SAVE_MAGIC_V5 && savedUpTo(n, offsetof(World, idleAt))) {
    n = offsetof(World, idleAt);
    memset((uint8_t *)&w + n, 0, sizeof(World) - n);
    w.magic = SAVE_MAGIC;
    ownEquipped(w);
    return true;
  }
  if (w.magic == SAVE_MAGIC_V4 && savedUpTo(n, offsetof(World, ext2))) ok = true, n = offsetof(World, ext2);
  if (w.magic == SAVE_MAGIC_V3 && savedUpTo(n, offsetof(World, ext))) ok = true, n = offsetof(World, ext);
  if (!ok) return false;
  memset((uint8_t *)&w + n, 0, sizeof(World) - n);
  w.magic = SAVE_MAGIC;
  // beetles from before elements: give each one now
  for (int i = 0; i < SLOTS; i++) slotNew(w, i, w.lastSim * 2654435761u + i * 40503u + w.slot[i].born);
  ownEquipped(w);
  return true;
}

bool worldLoad(World &w, uint32_t n) {
  bool old = w.magic != SAVE_MAGIC;
  if (!worldLoadAny(w, n)) return false;
  // before version 14 the red-eye byte was padding: clear whatever was there
  if (old)
    for (int i = 0; i < SLOTS; i++) w.slot[i].redEye = 0;
  return true;
}

void setActive(World &w, int i, uint32_t now) {
  i = i < 0 ? 0 : i % SLOTS;
  if (i == w.active) return;
  w.idleAt[w.active] = now;
  uint32_t since = w.idleAt[i];
  w.active = (uint8_t)i;
  w.idleAt[i] = 0;
  if (!since || now <= since || zipped(w, i)) return;  // a boxed tank counts its own pause
  // the clocks that count from a start time skip the time the tank waited
  uint32_t away = now - since;
  Beetle &b = w.slot[i];
  if (b.stage == PUPA || b.stage == ADULT) b.stageAt += away;
  if (w.ext2[i].dis) w.ext2[i].disAt += away;
}

void placeEgg(World &w, int i, uint8_t species, uint8_t el, uint8_t nameIdx, uint32_t now, uint32_t rnd) {
  Beetle &b = w.slot[i];
  memset(&b, 0, sizeof(b));
  b.stage = EGG;
  b.species = species % SPECIES_COUNT;
  b.nameIdx = nameIdx % NAME_COUNT;
  b.born = b.stageAt = now;
  memset(&w.ext[i], 0, sizeof(w.ext[i]));
  slotNew(w, i, rnd);
  w.ext2[i].el = (uint8_t)(el % EL_COUNT + 1);
  b.redEye = ((rnd * 2246822519u + 0x9e37u) >> 16) % RED_EYE_ODDS == 0;
  w.lv[i] = 1;
  w.exp[i] = 0;
}

int addExp(World &w, int i, int n) {
  if (w.slot[i].stage != ADULT || n <= 0) return 0;
  int lv = levelOf(w, i), got = 0;
  int e = w.exp[i] + n;
  while (lv < LV_MAX && e >= expNeed(lv)) {
    e -= expNeed(lv);
    lv++;
    got++;
  }
  if (lv >= LV_MAX) e = 0;
  w.lv[i] = (uint8_t)lv;
  w.exp[i] = (uint16_t)(e > 65535 ? 65535 : e);
  return got;
}

int replaysLeft(const World &w, int s, uint32_t now) {
  if (s < 0 || s >= STORY_STAGES) return 0;
  if (w.replayDay != now / DAY) return REPLAYS_PER_DAY;
  return w.replays[s] >= REPLAYS_PER_DAY ? 0 : REPLAYS_PER_DAY - w.replays[s];
}

void useReplay(World &w, int s, uint32_t now) {
  if (s < 0 || s >= STORY_STAGES) return;
  if (w.replayDay != now / DAY) {
    w.replayDay = now / DAY;
    memset(w.replays, 0, sizeof(w.replays));
  }
  if (w.replays[s] < 255) w.replays[s]++;
}

int hatchEggs(World &w, uint32_t now) {
  int got = -1;
  for (int i = 0; i < SLOTS; i++) {
    Beetle &b = w.slot[i];
    if (b.stage != EGG || now < b.stageAt + EGG_HATCH_S) continue;
    uint8_t red = b.redEye;
    startLarva(b, b.species, b.nameIdx, now);
    b.redEye = red;
    got = i;
  }
  return got;
}

int useEgg(World &w, bool rare, uint32_t now, uint32_t rnd) {
  uint8_t &n = rare ? w.rareEggs : w.eggs;
  if (!n) return -1;
  int slot = -1;
  if (w.slot[w.active].stage == EMPTY) slot = w.active;
  for (int i = 0; i < SLOTS && slot < 0; i++)
    if (w.slot[i].stage == EMPTY) slot = i;
  if (slot < 0) return -2;
  uint32_t r = rnd * 2654435761u + 12345u;
  uint8_t sp = (uint8_t)((r >> 8) % SPECIES_COUNT);
  if (rare) {  // a rare egg hatches the species it was won as (old ones: any)
    uint8_t q = rarePop(w);
    if (q) sp = (uint8_t)((q - 1) % SPECIES_COUNT);
  }
  n--;
  uint8_t el = rare ? NORMAL : (uint8_t)((r >> 16) % EL_BASIC);
  placeEgg(w, slot, sp, el, (uint8_t)((r >> 3) % NAME_COUNT), now, rnd);
  setActive(w, slot, now);
  return slot;
}

static uint32_t dayOf(uint32_t now) { return now / DAY; }

int dungeonTriesLeft(const World &w, uint32_t now) {
  if (w.dunDay != dayOf(now)) return DUNGEON_TRIES;
  return w.dunTries >= DUNGEON_TRIES ? 0 : DUNGEON_TRIES - w.dunTries;
}

void dungeonUseTry(World &w, uint32_t now) {
  if (w.dunDay != dayOf(now)) {
    w.dunDay = dayOf(now);
    w.dunTries = 0;
  }
  if (w.dunTries < 255) w.dunTries++;
}

Element bossElement(uint32_t now) { return (Element)(dayOf(now) % EL_BASIC); }
uint8_t bossSpecies(uint32_t now) { return (uint8_t)((dayOf(now) * 5 + 3) % SPECIES_COUNT); }
uint8_t bossKind(uint32_t now) { return (uint8_t)((dayOf(now) * 5 + 1) % CREATURES); }
uint8_t bossPrize(uint32_t now) { return (uint8_t)((dayOf(now) * 7 + 2) % SPECIES_COUNT); }

int rareEggRate(const World &w) {
  // 0.5% at first; every boss win adds 1.5%, every loss 0.5%, up to 50%
  int r = RARE_BASE + RARE_PER_WIN * w.pity + RARE_PER_LOSS * w.pityLoss;
  return r > RARE_MAX ? RARE_MAX : r;
}

// rareQ holds species + 1 for each rare egg, in step with w.rareEggs
// (0 = an egg from before, any species).
uint8_t rarePop(World &w) {
  int n = w.rareEggs < 16 ? w.rareEggs : 16;
  if (!n) return 0;
  uint8_t q = w.rareQ[0];
  memmove(w.rareQ, w.rareQ + 1, 15);
  w.rareQ[15] = 0;
  return q;
}
void rarePush(World &w, uint8_t q) {
  if (w.rareEggs < 16) w.rareQ[w.rareEggs] = q;
}

void dungeonLost(World &w) {
  if (w.pityLoss < 255) w.pityLoss++;
}

static void lootAdd(Loot &l, uint8_t kind, uint8_t tier) {
  if (l.n < 4) {
    l.kind[l.n] = kind;
    l.tier[l.n++] = tier;
  }
}

Loot dungeonLoot(World &w, uint32_t rnd, uint32_t now) {
  Loot l;
  memset(&l, 0, sizeof(l));
  uint32_t r = rnd ? rnd : 1;
  auto roll = [&](uint32_t n) {
    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    return r % n;
  };
  auto give = [&](uint8_t &slot) {
    if (slot < ITEM_MAX) slot++;
  };
  // common: always one food or water
  uint8_t c = roll(2) ? IT_FOOD : IT_WATER;
  give(w.items[c]);
  lootAdd(l, c, 0);
  // medium: a time item or vitamins, half the time
  if (roll(100) < 50) {
    uint8_t m = roll(3) ? IT_TIME : IT_VITA;
    give(w.items[m]);
    lootAdd(l, m, 1);
  }
  // big: an egg of a random species and element
  if (roll(100) < 12) {
    give(w.eggs);
    lootAdd(l, LOOT_EGG, 2);
  }
  // the rare NORMAL egg: tiny at first, a little better every time
  w.bossWins++;
  if ((int)roll(1000) < rareEggRate(w)) {
    if (w.rareEggs < ITEM_MAX) rarePush(w, (uint8_t)(bossPrize(now) + 1));  // today's prize species
    give(w.rareEggs);
    lootAdd(l, LOOT_RARE, 3);
    w.pity = 0;
    w.pityLoss = 0;
  } else if (w.pity < 255) {
    w.pity++;
  }
  return l;
}

// ---------------------------------------------------------------- story
const char *const CHAPTER_NAME[5] = {"MOSSY WOOD", "RIVER BANK", "FIRE HILL", "SKY TREE", "KING'S LOG"};
const char *const RANK_NAME[RANKS] = {"ROOKIE", "BRONZE", "SILVER", "GOLD", "PLATINUM", "DIAMOND", "MASTER", "LEGEND"};
const uint16_t RANK_PTS[RANKS] = {0, 30, 80, 160, 280, 450, 700, 1000};
const uint16_t RANK_COLOR[RANKS] = {0x9CF3, 0xCC27, 0xC618, 0xFEA0, 0x9F5F, 0x5E7F, 0xF81F, 0xFD20};

int storyEnemies(int s) {
  if (storyBoss(s)) return 1;
  return s < 8 ? 1 : s < 20 ? 2 : 3;
}

void storyDrops(int s, uint8_t kind[3]) {
  static const uint8_t A[5] = {IT_FOOD, IT_WATER, IT_VITA, IT_TIME, IT_FOOD};
  static const uint8_t B[5] = {IT_WATER, IT_TIME, IT_FOOD, IT_VITA, IT_SKIN};
  kind[0] = A[s % 5];
  kind[1] = B[(s / 2 + s) % 5];
  if (kind[1] == kind[0]) kind[1] = (uint8_t)((kind[0] + 2) % IT_COUNT);
  kind[2] = (uint8_t)(LOOT_SKILL + s / 5);  // five stages share one skill
}

int storyRate(const World &w, int s, int k) {
  if (s < 0 || s >= STORY_STAGES) return 0;
  uint8_t kind[3];
  storyDrops(s, kind);
  int clears = w.storyClears[s];
  bool got = (w.storyGot[s] >> k) & 1;
  if (k == 2) {
    uint8_t sk = (uint8_t)(SK_ST0 + kind[2] - LOOT_SKILL);
    if (skillOwned(w, sk)) return 0;          // nothing left to find here
    if (clears >= 2) return 100;              // the third clear always gives it
    return 6 + clears * 10;                   // skills drop rarely
  }
  int base = k == 0 ? 60 : 35;                // ordinary items drop a lot
  if (!got) base += clears * 15;              // not found yet: easier each time
  return base > 100 ? 100 : base;
}

int storyCoins(int s) { return 12 + 2 * s; }

Loot storyLoot(World &w, int s, uint32_t rnd) {
  Loot l;
  memset(&l, 0, sizeof(l));
  if (s < 0 || s >= STORY_STAGES) return l;
  uint32_t r = rnd ? rnd : 1;
  auto roll = [&]() {
    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    return (int)(r % 100);
  };
  uint8_t kind[3];
  storyDrops(s, kind);
  int qty = s >= 25 ? 2 : 1;  // later stages give double
  for (int k = 0; k < 3; k++) {
    int rate = storyRate(w, s, k);
    if (roll() >= rate) continue;
    if (k < 2) {
      for (int q = 0; q < qty; q++)
        if (w.items[kind[k]] < ITEM_MAX) w.items[kind[k]]++;
      lootAdd(l, kind[k], (uint8_t)k);
    } else {
      w.storyOwned |= (uint16_t)(1 << (kind[2] - LOOT_SKILL));
      lootAdd(l, kind[2], 3);
    }
    w.storyGot[s] |= (uint8_t)(1 << k);
  }
  if (w.storyClears[s] < 255) w.storyClears[s]++;
  if (w.storyDone == s && w.storyDone < STORY_STAGES) w.storyDone++;
  return l;
}

int rankOf(const World &w) {
  int r = 0;
  while (r + 1 < RANKS && w.rankPts >= RANK_PTS[r + 1]) r++;
  return r;
}

bool addRankPts(World &w, int n) {
  int before = rankOf(w);
  w.rankPts += n > 0 ? n : 0;
  return rankOf(w) > before;
}

bool fixDisaster(World &w, int i) {
  if (!w.ext2[i].dis) return false;
  w.ext2[i].dis = DZ_NONE;
  w.ext2[i].disHits = 0;
  return true;
}

bool healBeetle(Beetle &b) {
  if (b.injury <= 0 || b.stage == DEAD || b.stage == EMPTY) return false;
  b.injury = b.injury > 50 ? b.injury - 50 : 0;
  return true;
}

bool zipToggle(World &w, int i, uint32_t now) {
  Beetle &b = w.slot[i];
  World::SlotExt &e = w.ext[i];
  if (e.zip) {
    // out of the box: the clocks that count from stageAt skip the boxed time
    uint32_t away = now > e.zipAt ? now - e.zipAt : 0;
    if (b.stage == PUPA || b.stage == ADULT) b.stageAt += away;
    e.zip = 0;
    return true;
  }
  if (b.stage != LARVA && b.stage != PUPA && b.stage != ADULT) return false;
  e.zip = 1;
  e.zipAt = now;
  return true;
}

const char *useItem(World &w, int i, Item it, uint32_t now) {
  Beetle &b = w.slot[i];
  if (w.items[it] == 0) return nullptr;
  if (b.stage == EMPTY || b.stage == DEAD) return nullptr;
  if (zipped(w, i) && it != IT_SKIN) return nullptr;
  const char *r = nullptr;
  switch (it) {
    case IT_FOOD:
      if (b.stage == LARVA) {
        b.foodLeft = 100;
        b.gHp += 1;
        b.gAtk += 1;
        r = "FOOD FULL +HP +ATK";
      } else if (b.stage == ADULT) {
        b.hunger = 0;
        b.tHunger = 0;
        r = "NOT HUNGRY";
      }
      break;
    case IT_WATER:
      if (b.stage == LARVA) {
        b.moist = 60;
        b.tDry = b.tWet = 0;
        r = "SOIL JUST RIGHT";
      } else if (b.stage == ADULT) {
        b.stamina = clampf(b.stamina + 1, 0, 3);
        r = "STAMINA +1";
      }
      break;
    case IT_VITA:
      if (b.stage == LARVA) {
        b.gHp += 1.5f;
        b.gAtk += 1.5f;
        b.gDef += 1.5f;
        b.gSpd += 1.5f;
        r = "ALL STATS UP";
      } else if (b.stage == ADULT) {
        b.hp = b.hp < 255 ? b.hp + 1 : 255;
        b.atk = b.atk < 255 ? b.atk + 1 : 255;
        b.def = b.def < 255 ? b.def + 1 : 255;
        b.spd = b.spd < 255 ? b.spd + 1 : 255;
        r = "ALL STATS +1";
      }
      break;
    case IT_SKIN:
      w.ext[i].skin = (uint8_t)((w.ext[i].skin + 1) % SKIN_COUNT);
      r = SKIN_NAME[w.ext[i].skin];
      break;
    case IT_TIME:
      if (b.stage == LARVA) {
        b.growth = b.growth + 20 > 99.5f ? 99.5f : b.growth + 20;
        r = "GROWTH +20%";
      } else if (b.stage == PUPA) {
        uint32_t cut = 2 * HOUR;
        b.stageAt = b.stageAt > cut ? b.stageAt - cut : 0;
        if (now - b.stageAt >= PUPA_TIME) b.stageAt = now - PUPA_TIME + MIN;  // hatches next minute
        r = "HATCH 2H SOONER";
      }
      break;
    default:
      break;
  }
  if (r) w.items[it]--;
  return r;
}

void worldInit(World &w, uint32_t now) {
  memset(&w, 0, sizeof(w));
  w.magic = SAVE_MAGIC;
  w.lastSim = now;
  for (int i = 0; i < SLOTS; i++) slotNew(w, i, now * 2654435761u + i * 40503u);
  w.skillsOwned = SKILLS_FREE;
}

void startLarva(Beetle &b, uint8_t species, uint8_t nameIdx, uint32_t now) {
  memset(&b, 0, sizeof(b));
  b.stage = LARVA;
  b.species = species;
  b.nameIdx = nameIdx;
  b.born = b.stageAt = now;
  b.food = SOIL;
  b.foodLeft = 45;  // feed it at least once before it pupates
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
    if (w.slot[i].stage == ADULT && w.slot[i].injury < 100 && !zipped(w, i)) out[n++] = i;  // hurt ones may go, at a risk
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
  if (w.slot[i].stage == DEAD) {
    memset(&w.slot[i], 0, sizeof(Beetle));
    memset(&w.ext[i], 0, sizeof(w.ext[i]));
    memset(&w.ext2[i], 0, sizeof(w.ext2[i]));
    w.lv[i] = 0;
    w.exp[i] = 0;
  }
}

static void becomeAdult(Beetle &b, uint32_t now, uint32_t &rng) {
  const Species &s = SPECIES[b.species];
  float q = careQuality(b);           // 0..1
  float mult = 0.85f + 0.20f * q;     // good care: up to +5%, bad care: -15%
  float red = b.redEye ? RED_EYE_MULT : 1.0f;  // rare red eyes: a little better at everything
  auto st = [&](uint8_t base, float g) {
    float v = (base * mult + g) * red;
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

// Disasters: about one every 6 hours per tank. Left alone, one hurts the
// beetle every 20 minutes and passes after an hour.
static uint8_t stepDisaster(World &w, int i, uint32_t now, uint32_t &rng) {
  Beetle &b = w.slot[i];
  World::SlotExt2 &e = w.ext2[i];
  if (b.stage != LARVA && b.stage != PUPA && b.stage != ADULT) {
    e.dis = DZ_NONE;
    return 0;
  }
  if (!e.dis) {
    if (xs(rng) % 360 != 0) return 0;
    e.dis = (uint8_t)(1 + xs(rng) % (DZ_COUNT - 1));
    e.disAt = now;
    e.disHits = 0;
    return AL_DISASTER;
  }
  uint32_t mins = (now - e.disAt) / 60;
  if (mins >= (uint32_t)(e.disHits + 1) * 20 && e.disHits < 3) {
    e.disHits++;
    b.injury = clampf(b.injury + (b.stage == PUPA ? 14 : 10), 0, 100);
    if (e.dis == DZ_FLOOD && b.stage == LARVA) b.moist = clampf(b.moist + 15, 0, 100);
    if (e.dis == DZ_HEAT && b.stage == LARVA) b.heat = clampf(b.heat + 15, 0, 100);
    if (e.dis == DZ_QUAKE) b.stress = clampf(b.stress + 10, 0, 100);
  }
  if (mins >= 60) {  // it passes by itself, the harm is done
    e.dis = DZ_NONE;
    e.disHits = 0;
  }
  if (b.injury >= 100) {
    killBeetle(w, b, C_HURT, now);
    return AL_DIED;
  }
  return 0;
}

// One simulated minute for one beetle. Returns event alerts.
static uint8_t stepMinute(World &w, Beetle &b, uint32_t now, uint32_t &rng) {
  const float H = 1.0f / 60.0f;  // fraction of an hour
  if (b.stage == LARVA) {
    const FoodInfo &f = FOODS[b.food];
    const Species &s = SPECIES[b.species];
    bool eating = b.foodLeft > 0;
    b.foodLeft = clampf(b.foodLeft - 12.0f * f.grow * H, 0, 100);  // a refill lasts ~5 h
    b.moist = clampf(b.moist - 7.0f * H, 0, 100);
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
      float hurt = 1.0f - b.injury / 200.0f;  // an injured larva grows slower
      b.growth += LARVA_GROW_PER_HOUR * f.grow * (goodMoist ? 1.0f : 0.5f) * hurt * H;
      float k = pref * care * H * LARVA_STAT_RATE;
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
    // injuries no longer heal by themselves: use HEAL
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
    for (int i = 0; i < SLOTS; i++)
      if (!zipped(w, i) && i == w.active) {  // boxed or not on screen: time stands still
        ev |= stepMinute(w, w.slot[i], w.lastSim, rng);
        ev |= stepDisaster(w, i, w.lastSim, rng);
      }
  }
  for (int i = 0; i < SLOTS; i++)
    if (!zipped(w, i) && i == w.active) {
      ev |= alertsFor(w.slot[i]);
      if (w.ext2[i].dis) ev |= AL_DISASTER;
    }
  return ev;
}

}  // namespace bb
