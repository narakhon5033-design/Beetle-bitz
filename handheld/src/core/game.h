// Raising simulation: larva -> pupa -> adult -> death -> encyclopedia.
// Pure logic with no hardware calls, so it runs the same on the ESP32 and in
// the desktop test build.
#pragma once
#include <stdint.h>
#include "data.h"

namespace bb {

enum Stage : uint8_t { EMPTY, LARVA, PUPA, ADULT, DEAD };

// Timing (seconds). Tuned for a pocket pet you check a few times a day.
constexpr uint32_t MIN = 60, HOUR = 3600, DAY = 86400;
constexpr uint32_t PUPA_TIME = 6 * HOUR;        // pupa is short
constexpr float LARVA_GROW_PER_HOUR = 100.0f / 48.0f;  // ~2 days as a larva on leaf soil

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
};

struct BookEntry {
  uint8_t species, nameIdx, sizeMm, hp, atk, def, spd;
  Cause cause;
  uint16_t wins, losses;
  uint32_t born, died;
  bool reachedAdult;
};

constexpr int SLOTS = 4;
constexpr int BOOK_MAX = 48;
constexpr uint32_t SAVE_MAGIC = 0xBEE71E03;

struct World {
  uint32_t magic;
  uint32_t lastSim;      // epoch seconds of last simulated minute
  uint8_t active;        // slot shown on the home screen
  uint8_t league;        // arena league cleared (0..5)
  uint16_t bookCount;
  Beetle slot[SLOTS];
  BookEntry book[BOOK_MAX];
};

extern const char *const NAMES[];
extern const int NAME_COUNT;

// Alerts that make the device beep / wake the screen.
enum Alert : uint8_t { AL_NONE = 0, AL_FOOD = 1, AL_WATER = 2, AL_DIRTY = 4, AL_SICK = 8,
                       AL_HUNGRY = 16, AL_EVOLVE = 32, AL_DIED = 64 };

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

}  // namespace bb
