// Raising simulation: larva -> pupa -> adult -> death -> encyclopedia.
// Pure logic with no hardware calls, so it runs the same on the ESP32 and in
// the desktop test build.
#pragma once
#include <stdint.h>
#include "data.h"

namespace bb {

enum Stage : uint8_t { EMPTY, LARVA, PUPA, ADULT, DEAD, EGG };
// A new egg hatches into an L1 larva after a few seconds.
constexpr uint32_t EGG_HATCH_S = 3;

// Timing (seconds). Tuned for a pocket pet you check a few times a day.
constexpr uint32_t MIN = 60, HOUR = 3600, DAY = 86400;
constexpr uint32_t PUPA_TIME = 6 * HOUR;        // pupa is short
constexpr float LARVA_GROW_PER_HOUR = 100.0f / 6.0f;  // ~6 hours as a larva on leaf soil
// Stats a larva earns per hour of good care (raised as the larva stage got
// shorter, so a finished larva earns the same as the 2-day larva did).
constexpr float LARVA_STAT_RATE = 8.0f;

struct Beetle {
  Stage stage;
  uint8_t species;
  uint8_t nameIdx;
  Food food;             // what is currently in the soil
  uint32_t born, stageAt, died;
  // larva tank
  float foodLeft;        // 0..100
  float moist;           // 0..100, best 40..75
  float heat;            // 0..100, protein raises it
  float dirt;            // 0..100
  float stress;          // 0..100
  bool mold, mites;
  float growth;          // 0..100, pupates at 100
  float gHp, gAtk, gDef, gSpd;  // stats earned as a larva
  float careSum, careN;  // running average of care quality
  // danger timers (minutes spent in a bad state)
  uint16_t tStarve, tDry, tWet, tHeat, tMold, tMites, tHunger;
  // adult
  uint8_t hp, atk, def, spd;   // final stats
  uint8_t sizeMm;
  float hunger;          // 0..100, 100 = starving
  float injury;          // 0..100
  float stamina;         // 0..3 training sessions
  uint8_t trained[4];    // stat points earned by training (hp, atk, def, spd)
  uint16_t wins, losses;
  Cause cause;
  // Added in version 14 (it sits in what was padding, so the size is the same).
  uint8_t redEye;        // 1 = rare red-eyed beetle: a little stronger at everything
};
static_assert(sizeof(Beetle) == 112, "Beetle size is part of the save");
// About one egg in 40 hatches a red-eyed beetle; as an adult its stats are 6% higher.
constexpr int RED_EYE_ODDS = 40;
constexpr float RED_EYE_MULT = 1.06f;

struct BookEntry {
  uint8_t species, nameIdx, sizeMm, hp, atk, def, spd;
  Cause cause;
  uint16_t wins, losses;
  uint32_t born, died;
  bool reachedAdult;
};

constexpr int SLOTS = 4;
constexpr int BOOK_MAX = 48;
constexpr uint32_t SAVE_MAGIC = 0xBEE71E0E;
constexpr uint32_t SAVE_MAGIC_V13 = 0xBEE71E0D;  // before red eyes and the 11 new species
constexpr uint32_t SAVE_MAGIC_V12 = 0xBEE71E0C;  // before venomous bosses and the prize of the day
constexpr uint32_t SAVE_MAGIC_V11 = 0xBEE71E0B;  // before the separate wall clock
constexpr uint32_t SAVE_MAGIC_V10 = 0xBEE71E0A;  // before settings and the keeper's birthday
constexpr uint32_t SAVE_MAGIC_V9 = 0xBEE71E09;  // before home scenes
constexpr uint32_t SAVE_MAGIC_V8 = 0xBEE71E08;  // before levels and story replays
constexpr uint32_t SAVE_MAGIC_V7 = 0xBEE71E07;  // before story mode and ranks
constexpr uint32_t SAVE_MAGIC_V6 = 0xBEE71E06;  // before coins and the skill shop
constexpr uint32_t SAVE_MAGIC_V5 = 0xBEE71E05;  // before eggs, the dungeon and tank clocks
constexpr uint32_t SAVE_MAGIC_V4 = 0xBEE71E04;  // before elements, skills and disasters
constexpr uint32_t SAVE_MAGIC_V3 = 0xBEE71E03;  // older saves without WorldExt

// Disasters that strike a tank now and then. Press B on the home screen to
// deal with one; left alone it hurts the beetle every 20 minutes.
enum Disaster : uint8_t { DZ_NONE, DZ_FLOOD, DZ_HEAT, DZ_ANTS, DZ_QUAKE, DZ_COUNT };
extern const char *const DISASTER_NAME[DZ_COUNT];

// Skill library: every beetle knows these seven and fights with the four it
// has equipped. Tier 1..4: stronger skills need a harder timing press.
enum SkillId : uint8_t { SK_RAM, SK_GUARD, SK_GRIP, SK_ELEM1, SK_SPECIAL, SK_ELEM2, SK_CRUSH,
                         SK_ST0, SK_COUNT = SK_ST0 + STORY_SKILLS };  // SK_ST0.. come from story mode
struct SkillDef {
  uint8_t tier;
  Symbol sym;
};
extern const SkillDef SKILLS[SK_COUNT];
const char *skillName(uint8_t species, uint8_t el, uint8_t id, bool shortName);
// Skill shop: four skills come free, the strong ones are bought with coins.
// Coins come from training (a few), fights (many) and the dungeon boss
// (more for a stronger boss).
constexpr uint8_t SKILLS_FREE = (1 << SK_RAM) | (1 << SK_GUARD) | (1 << SK_GRIP) | (1 << SK_ELEM1);
extern const uint16_t SKILL_PRICE[SK_COUNT];
constexpr uint32_t COINS_MAX = 99999;

// Items won in the mini game.
enum Item : uint8_t { IT_FOOD, IT_WATER, IT_VITA, IT_SKIN, IT_TIME, IT_COUNT };
constexpr int ITEM_MAX = 9;   // most of one item the bag holds
constexpr int SKIN_COUNT = 4; // 0 = natural colours

struct World {
  uint32_t magic;
  uint32_t lastSim;      // epoch seconds of last simulated minute
  uint8_t active;        // slot shown on the home screen
  uint8_t league;        // arena league cleared (0..5)
  uint16_t bookCount;
  Beetle slot[SLOTS];
  BookEntry book[BOOK_MAX];
  // Added after version 3; old saves are loaded with these zeroed.
  struct SlotExt {
    uint8_t skin;      // colour skin, 0 = natural
    uint8_t zip;       // 1 = in the ZIP box: time stops for this beetle
    uint32_t zipAt;    // when it went into the box
  } ext[SLOTS];
  uint8_t items[IT_COUNT];
  uint32_t prizeAt;    // last time the mini game gave prizes
  // Added in version 5.
  struct SlotExt2 {
    uint8_t el;        // element + 1 (0 = not given yet)
    uint8_t equip[4];  // equipped skills (SkillId)
    uint8_t dis;       // Disaster going on
    uint16_t disHits;  // times it has hurt the beetle
    uint32_t disAt;    // when it started
  } ext2[SLOTS];
  // Added in version 6.
  // Each tank keeps its own time: only the tank on screen lives, the others
  // wait. idleAt is when a tank was left (0 = it is the one on screen).
  uint32_t idleAt[SLOTS];
  uint8_t eggs, rareEggs;  // eggs in the bag (rare = NORMAL element)
  uint32_t dunDay;         // day the dungeon tries below count for
  uint8_t dunTries;        // boss fights started that day
  uint8_t pity;            // boss wins since the last rare egg
  uint16_t bossWins;
  // Added in version 7.
  uint32_t coins;
  uint8_t skillsOwned;  // bit per SkillId below SK_ST0
  // Added in version 8.
  uint16_t storyOwned;  // bit per story skill
  uint8_t storyDone;    // stages cleared in a row from stage 1 (0..50)
  uint8_t storyClears[50];
  uint8_t storyGot[50]; // which of the stage's three drops it has given (bits)
  uint32_t rankPts;
  // Added in version 9.
  uint8_t lv[SLOTS];       // adult level (0 = 1)
  uint16_t exp[SLOTS];     // exp toward the next level
  uint32_t replayDay;      // day the replay counts below are for
  uint8_t replays[50];     // replays of a cleared story stage that day
  // Added in version 10.
  uint8_t homeBg;          // home scenery: 0 plain, 1..5 the story chapters
  // Added in version 11: settings and the keeper (the player).
  char owner[9];           // keeper's name, A-Z, empty = not asked yet
  uint8_t bdDay, bdMonth;  // keeper's birthday (0 = not set)
  uint8_t brightSet;       // screen brightness: 0 = full (5), else 1..5
  uint8_t volSet;          // sound: 0 = loud (3), else 1..4 = level 0..3
  uint16_t bdYear;         // (unused since version 12)
  // Added in version 12. The game runs on the device's own clock, which is
  // only set once; setting the clock later just moves what is shown (the
  // time on screen, the sky, the birthday date) by wallOffset seconds, so
  // changing the date never speeds the game up or resets a daily limit.
  int32_t wallOffset;
  uint32_t bdGiftAt;       // game time the last birthday gifts were given
  uint32_t partyDay;       // game day (+1) of the last birthday party
  // Added in version 13.
  uint8_t pityLoss;        // boss fights lost since the last rare egg (they help a little too)
  uint8_t rareQ[16];       // species in each rare egg held, oldest first
};
inline int brightLevel(const World &w) { return w.brightSet ? w.brightSet : 5; }
inline int volumeLevel(const World &w) { return w.volSet ? w.volSet - 1 : 3; }
// Home scenery c (1..5) opens once story mode reaches that chapter.
inline bool sceneOpen(const World &w, int c) { return c == 0 || w.storyDone >= (c - 1) * 10; }

// ---- levels: adults earn exp from training, fights and the dungeon ----
constexpr int LV_MAX = 50;
inline int levelOf(const World &w, int i) { return w.lv[i] ? w.lv[i] : 1; }
inline int expNeed(int lv) { return 10 + lv * 4; }
// Adds exp to the adult in slot i. Returns the levels gained.
int addExp(World &w, int i, int n);
// Stats grow 0.6% a level (+29% at level 50).
inline float levelMult(int lv) { return 1.0f + (lv - 1) * 0.006f; }

inline bool skillOwned(const World &w, uint8_t id) {
  return id < SK_ST0 ? (w.skillsOwned >> id) & 1 : (w.storyOwned >> (id - SK_ST0)) & 1;
}

// Buys skill id with coins. Returns false if owned already or too few coins.
bool buySkill(World &w, uint8_t id);
void addCoins(World &w, int n);
// Coins for a fight: more for a stronger rival (ratio = rival power / mine).
int fightCoins(bool won, bool dungeon, bool linked, bool practice, float ratio);
// Coins for a training session, 0..5 hits.
inline int trainCoins(int hits) { return 1 + hits / 2; }

// Shows tank i on the home screen. The tank left behind stops its clock and
// the new one picks up where it stopped.
void setActive(World &w, int i, uint32_t now);
// Puts an egg of this species and element in tank i.
void placeEgg(World &w, int i, uint8_t species, uint8_t el, uint8_t nameIdx, uint32_t now, uint32_t rnd);
// Hatches eggs that have waited EGG_HATCH_S. Returns the slot hatched, or -1.
int hatchEggs(World &w, uint32_t now);
// Uses an egg from the bag: random species, random element (NORMAL for the
// rare one) in an empty tank. Returns the tank, -1 if no egg, -2 if no room.
int useEgg(World &w, bool rare, uint32_t now, uint32_t rnd);

// Daily dungeon: a few boss fights a day. The boss changes every day.
constexpr int DUNGEON_TRIES = 3;
int dungeonTriesLeft(const World &w, uint32_t now);
void dungeonUseTry(World &w, uint32_t now);
Element bossElement(uint32_t now);
uint8_t bossSpecies(uint32_t now);
// Today's dungeon boss (a venomous creature, see creatures.h) and top prize:
// a rare (NORMAL element) egg of one beetle species.
uint8_t bossKind(uint32_t now);
uint8_t bossPrize(uint32_t now);
constexpr int RARE_BASE = 5, RARE_PER_WIN = 15, RARE_PER_LOSS = 5, RARE_MAX = 500;  // per mille
void dungeonLost(World &w);
// Call before changing w.rareEggs: the species queue of the rare eggs held.
uint8_t rarePop(World &w);
void rarePush(World &w, uint8_t speciesPlus1);
// Chance of the rare egg on the next boss win, in tenths of a percent. It
// starts tiny and grows with every win that did not give one.
int rareEggRate(const World &w);
// Prizes for beating the boss: put in the bag. kind: Item, or LOOT_EGG / LOOT_RARE / LOOT_SKILL + i.
constexpr uint8_t LOOT_EGG = 100, LOOT_RARE = 101;
struct Loot {
  uint8_t n;
  uint8_t kind[4];
  uint8_t tier[4];  // 0 common, 1 medium, 2 big, 3 rare
};
Loot dungeonLoot(World &w, uint32_t rnd, uint32_t now = 0);

// ---- story mode: 50 stages, harder and richer as you go ----
constexpr int STORY_STAGES = 50;
extern const char *const CHAPTER_NAME[5];
// Rivals in stage s (0-based): 1, 2 or 3 beetles; every tenth stage is a boss.
int storyEnemies(int s);
inline bool storyBoss(int s) { return s % 10 == 9; }
// The rank needed to enter stage s (a new chapter every ten stages).
inline int storyRankNeed(int s) { return s / 10; }
// What stage s can give: two items and its story skill (LOOT_SKILL + index).
constexpr uint8_t LOOT_SKILL = 110;
void storyDrops(int s, uint8_t kind[3]);
// Chance in percent of drop k (0..2) on the next win. Drops not found yet
// get easier with every clear; the third clear always gives the skill.
int storyRate(const World &w, int s, int k);
// Prizes for clearing stage s (coins are counted apart).
Loot storyLoot(World &w, int s, uint32_t rnd);
int storyCoins(int s);
// A story stage needs a beetle of at least that level (stage 13: Lv.13).
inline int storyLvNeed(int s) { return s + 1; }
// Cleared stages can be played again three times a day each.
constexpr int REPLAYS_PER_DAY = 3;
int replaysLeft(const World &w, int s, uint32_t now);
void useReplay(World &w, int s, uint32_t now);

// ---- rank: points from every win (and a little for a loss) ----
constexpr int RANKS = 8;
extern const char *const RANK_NAME[RANKS];
extern const uint16_t RANK_PTS[RANKS];
extern const uint16_t RANK_COLOR[RANKS];
int rankOf(const World &w);
// Adds rank points. Returns true on a new rank.
bool addRankPts(World &w, int n);

// Gives a new larva in slot i its random element and the starting skills.
void slotNew(World &w, int i, uint32_t rnd);
inline Element elementOf(const World &w, int i) { return (Element)(w.ext2[i].el ? (w.ext2[i].el - 1) % EL_COUNT : 0); }
// Deals with the disaster in slot i. Returns false if there is none.
bool fixDisaster(World &w, int i);
// Heals injuries (from disasters or lost fights). Returns false if not hurt.
bool healBeetle(Beetle &b);

// Checks a loaded save of n bytes. Upgrades an older save in place.
// Returns false if it is not a save at all (start a new world then).
bool worldLoad(World &w, uint32_t n);

extern const char *const NAMES[];
extern const int NAME_COUNT;

// Alerts that make the device beep / wake the screen.
enum Alert : uint8_t { AL_NONE = 0, AL_FOOD = 1, AL_WATER = 2, AL_DIRTY = 4, AL_SICK = 8,
                       AL_HUNGRY = 16, AL_EVOLVE = 32, AL_DIED = 64, AL_DISASTER = 128 };
// injured enough to need the HEAL menu (shown as a badge, no beep)
inline bool needsHeal(const Beetle &b) {
  return (b.stage == LARVA || b.stage == PUPA || b.stage == ADULT) && b.injury >= 25;
}

void worldInit(World &w, uint32_t now);
// Advances the simulation to `now` minute by minute. Returns alert flags.
uint8_t worldCatchUp(World &w, uint32_t now, uint32_t seed);

void startLarva(Beetle &b, uint8_t species, uint8_t nameIdx, uint32_t now);
void feedLarva(Beetle &b, Food f);
void waterLarva(Beetle &b);
// Cleaning disturbs the larva (stress) and can break a pupa.
// Returns true if the beetle died because of it.
bool cleanTank(World &w, Beetle &b, uint32_t now, uint32_t rnd);
void feedJelly(Beetle &b);
// Applies a training result (hits 0..5) to one stat. Returns points gained.
int applyTraining(Beetle &b, int stat, int hits);
// The two training courses on the device: 0 = POWER (ATK + DEF),
// 1 = SPEED (SPD + HP). One session costs one stamina. Returns the gains.
void applyCourse(Beetle &b, int course, int hits, int &gain1, int &gain2);
int courseStat(int course, int which);
int trainingCap(const Beetle &b, int stat);

// Living adults that can fight (not too hurt).
int readyAdults(const World &w, uint8_t out[SLOTS]);
float careQuality(const Beetle &b);
uint8_t alertsFor(const Beetle &b);
void killBeetle(World &w, Beetle &b, Cause c, uint32_t now);
void archiveDead(World &w, int slotIdx);

// ZIP box: puts a beetle in (or takes it out of) a box where time stops.
// Nothing grows, gets hungry or gets older while it is inside.
// Returns false if this beetle can't go in (empty tank or dead).
bool zipToggle(World &w, int slotIdx, uint32_t now);
inline bool zipped(const World &w, int i) { return w.ext[i].zip != 0; }

// Uses one item from the bag on a beetle. Returns a short result text, or
// nullptr if it can't be used now (the item is kept).
const char *useItem(World &w, int slotIdx, Item it, uint32_t now);
extern const char *const ITEM_NAME[IT_COUNT];
extern const char *const SKIN_NAME[SKIN_COUNT];

}  // namespace bb
