// Game data for the Beetle Bitz handheld. Mirrors the numbers used by the
// web game (web/index.html: EL, BEATS, SP, FOOD, SK) so both versions feel
// the same.
#pragma once
#include <stdint.h>

namespace bb {

// Seven elements, given at random to every larva and shown as its aura.
// fire > wind > earth > thunder > water > fire; light and dark beat each other.
enum Element : uint8_t { EARTH, WATER, WIND, FIRE, THUNDER, LIGHT, DARK, NORMAL, EL_COUNT };
// Eggs from the shop and the dungeon roll one of the first seven. NORMAL only
// comes from the rare dungeon egg: it has no weakness and hits every element.
constexpr int EL_BASIC = 7;
inline bool elBeats(Element a, Element d) {
  static const Element t[5] = {THUNDER, FIRE, EARTH, WIND, WATER};  // what each of the first five beats
  if (a == NORMAL || d == NORMAL) return false;
  if (a == LIGHT) return d == DARK;
  if (a == DARK) return d == LIGHT;
  return d < LIGHT && t[a] == d;
}
// The element that beats e (NORMAL: none, returns NORMAL).
inline Element weakTo(Element e) {
  for (int a = 0; a < EL_BASIC; a++)
    if (elBeats((Element)a, e)) return (Element)a;
  return NORMAL;
}
// Element skills: 1.5x on a weak element, 0.7x on a strong one.
inline float elMult(Element atk, Element def) {
  if (atk == NORMAL) return 1.25f;   // gets through every element
  if (def == NORMAL) return 1.0f;    // and nothing is strong against it
  if (elBeats(atk, def)) return 1.5f;
  if (elBeats(def, atk) && atk < LIGHT) return 0.7f;
  return 1.0f;
}
extern const char *const EL_SKILL1[EL_COUNT];  // basic element skill
extern const char *const EL_SKILL2[EL_COUNT];  // element ultimate
extern const char *const EL_NAME[EL_COUNT];
extern const uint16_t EL_COLOR[EL_COUNT];

enum Food : uint8_t { SOIL, WOODCHIP, KINSHI, PROTEIN, FOOD_COUNT };
struct FoodInfo {
  const char *name;
  float grow;  // growth speed multiplier
  // stat gain per hour of eating (hp, atk, def, spd)
  float gHp, gAtk, gDef, gSpd;
  float heat;  // heat added to the soil per feeding
};
extern const FoodInfo FOODS[FOOD_COUNT];

enum Special : uint8_t {
  FX_DEFDOWN, FX_DOUBLE, FX_ALL, FX_HEAVY, FX_DRAIN, FX_PIERCE, FX_STUN, FX_BLEED, FX_MULTI
};

enum Shape : uint8_t {
  // horn beetles
  SH_FORK, SH_TWIN, SH_THREE, SH_LONG, SH_TRIDENT,
  // stag beetles
  SH_GIRAFFE, SH_BULL, SH_SAW, SH_ANTLER,
  // added in version 14
  SH_RABBIT, SH_ACTAEON, SH_FIVE, SH_ATLAS, SH_GOLDSTAG, SH_SIVA, SH_GOLIATH, SH_RAINBOW, SH_DRAGON,
  SH_GRANT, SH_METAL
};

struct Species {
  const char *name;     // short English name shown on screen
  const char *nameTh;   // Thai name (for docs / future Thai font)
  bool horn;            // true: rhinoceros beetle, false: stag beetle
  Element el;
  uint8_t hp, atk, def, spd;
  Food pref;            // favourite larva food
  uint8_t lifeDays;     // adult lifespan in days
  uint8_t mmMin, mmMax; // adult size range
  uint16_t body, elytra, hornCol;  // RGB565 colours
  Shape shape;
  Special fx;
  const char *skill;
};
constexpr int SPECIES_COUNT = 20;
// Story mode rivals come from the first nine species: its 50 stages were
// tuned with them, so adding species does not change their difficulty.
constexpr int STORY_SPECIES = 9;
extern const Species SPECIES[SPECIES_COUNT];

// Larva (grub) of each species, for a big male at the end of the 3rd instar
// (L3). See docs/LARVA.th.md for where the numbers come from.
struct LarvaInfo {
  uint8_t lenMm;     // body length stretched out
  uint8_t headMm;    // head capsule width (it does not grow inside an instar)
  uint8_t weightG;   // weight in grams
  uint16_t head;     // head capsule colour
  uint16_t body;     // skin colour
  uint16_t gut;      // dark food showing through the skin at the rear
  bool hairy;        // rhinoceros grubs: short brown bristles
};
extern const LarvaInfo GRUB[SPECIES_COUNT];

// ELEM1 / ELEM2: the beetle's element skills (basic / ultimate)
enum Symbol : uint8_t { S_TACKLE, S_GRAB, S_SPECIAL, S_GUARD, S_CRIT, S_MISS, S_ELEM1, S_ELEM2,
                        S_ST0, S_ST1, S_ST2, S_ST3, S_ST4, S_ST5, S_ST6, S_ST7, S_ST8, S_ST9, S_COUNT };
// Strong skills found only in story mode, one for every five stages.
enum StoryFx : uint8_t { SFX_FIRST, SFX_SHELL, SFX_BLEED, SFX_STUN, SFX_DRAIN, SFX_PIERCE, SFX_DOUBLE, SFX_HEAVY,
                         SFX_TOSS, SFX_KING };
struct StorySkill {
  const char *name, *shortName;
  uint8_t tier, power;
  StoryFx fx;
  const char *help;
};
constexpr int STORY_SKILLS = 10;
extern const StorySkill STORY_SKILL[STORY_SKILLS];
extern const char *const SYMBOL_NAME[S_COUNT];
extern const uint8_t SYMBOL_POWER[S_COUNT];
extern const uint16_t SYMBOL_COLOR[S_COUNT];

enum Cause : uint8_t {
  C_NONE, C_STARVE, C_DRY, C_WET, C_HEAT, C_STRESS, C_MOLD, C_MITES, C_PUPA, C_OLD, C_HUNGER, C_BATTLE, C_HURT
};
extern const char *const CAUSE_NAME[];

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

}  // namespace bb
