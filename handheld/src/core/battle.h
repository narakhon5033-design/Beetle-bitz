// Slot-reel battle, 3 vs 3. Deterministic for a given seed, so two linked
// devices that exchange only their reel picks always see the same fight.
#pragma once
#include <stdint.h>
#include "data.h"
#include "game.h"

namespace bb {

constexpr int TEAM = 3;
constexpr int REEL = 8;

// Element skill side effects (both element skills of that element).
constexpr int BURN_CHANCE = 40, BURN_ROUNDS = 3, BURN_HP = 10;  // fire
constexpr int STUN_CHANCE = 20;                                   // thunder: skips its next move
constexpr int DIZZY_CHANCE = 30;                                  // water: next skill press is harder
struct Fighter {
  uint8_t species, nameIdx, sizeMm;
  Element el;       // this beetle's own element
  int16_t hp, maxHp;
  uint8_t atk, def, spd;
  float defMult;
  uint8_t stun, bleed;
  uint8_t burn;     // fire: loses BURN_HP at the end of each round, this many rounds
  uint8_t dizzy;    // water: 2 = just hit, 1 = dizzy this round (its skill press is harder)
  bool guard;
  int8_t slot;      // owner's tank slot, -1 for CPU / remote beetles
  float injury;     // injury carried into the fight
  uint8_t boss;     // dungeon boss creature + 1 (0 = a beetle)
  uint8_t redEye;   // rare red eyes (only drawn; the stats already include it)
};

// Compact form sent over the link cable.
struct FighterWire {
  uint8_t species, nameIdx, hp, atk, def, spd, injury, sizeMm, el;
};

struct HitEvent {
  uint8_t side;     // attacker side
  Symbol sym;
  int16_t dmg;      // damage dealt (negative = healing)
  bool ko;          // defender knocked out by this event
  bool effective;   // element advantage
};

// Damage for 1, 2 or 3 landed slider presses: half, double, triple.
constexpr float STACK_MULT[4] = {1.0f, 0.5f, 2.0f, 3.0f};

struct Battle {
  Fighter t[2][TEAM];
  uint8_t act[2];
  uint32_t rng;
  uint16_t round;
  HitEvent ev[8];
  uint8_t evN;
  int8_t winner;    // -1 ongoing, 0 or 1
  uint8_t pw[2];    // shake power this round, 0..100 (+0..30% damage)
  // skill slider: how many of its 3 presses landed (0 = no slider, plain damage)
  uint8_t stack[2];
};

Fighter fighterFromBeetle(const Beetle &b, int8_t slot, uint8_t el = 0);
Fighter fighterFromWire(const FighterWire &w);
// A levelled adult hits harder and lasts longer (see levelMult).
void applyLevel(Fighter &f, int lv);
FighterWire wireFromFighter(const Fighter &f);
// CPU opponent for an arena league (0..4).
Fighter cpuFighter(uint32_t &rng, int league);
// The dungeon boss of the day: one big beetle of the day's element with the
// HP of several.
// Its HP is sized to the team that comes in (1..3 beetles).
Fighter bossFighter(uint32_t now, int team = 3);
constexpr float BOSS_HP = 3.6f;
// Rival idx (0..2) in story stage s (0..49), against a team of `team`.
// Stronger with every stage; every tenth stage is a single big boss.
Fighter storyFighter(int s, int idx, int team);

void battleStart(Battle &b, uint32_t seed);
void makeReel(const Fighter &f, Symbol out[REEL]);
// Reel speed in cells per second: faster beetles get a slower, easier reel.
float reelSpeed(const Fighter &f);
// Most extra damage a full shake-charge gives (0.30 = +30%).
constexpr float SHAKE_BONUS = 0.30f;
// Runs one round with both sides' picks and shake power (0..100).
// Fills b.ev and may set b.winner.
// stack0/1: slider presses landed (0 = plain damage), see STACK_MULT
void battleRound(Battle &b, Symbol pick0, Symbol pick1, uint8_t power0 = 0, uint8_t power1 = 0,
                 uint8_t stack0 = 0, uint8_t stack1 = 0);
uint32_t battleRand(Battle &b);

}  // namespace bb
