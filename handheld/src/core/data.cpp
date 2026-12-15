#include "data.h"

namespace bb {

#define HEX(h) rgb565(((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255)

const char *const EL_NAME[EL_COUNT] = {"EARTH", "WATER", "WIND", "FIRE", "THUNDER", "LIGHT", "DARK", "NORMAL"};
const uint16_t EL_COLOR[EL_COUNT] = {HEX(0xc88a3a), HEX(0x3a9af0), HEX(0x6edcaa), HEX(0xff5a2a),
                                     HEX(0xffd830), HEX(0xfff2b8), HEX(0x8a46c8), HEX(0xf0a8e0)};
const char *const EL_SKILL1[EL_COUNT] = {"ROCK BASH", "AQUA JET", "GUST", "EMBER", "SPARK", "FLASH", "SHADOW", "STAR STRIKE"};
const char *const EL_SKILL2[EL_COUNT] = {"QUAKE", "TIDAL WAVE", "TORNADO", "INFERNO", "THUNDERBOLT", "HOLY RAY",
                                         "NIGHTMARE", "PRISM BURST"};

const FoodInfo FOODS[FOOD_COUNT] = {
    //  name        grow   hp     atk    def    spd    heat
    {"MAT SOIL",    1.00f, 0.24f, 0.03f, 0.03f, 0.03f, 0},
    {"OLD WOOD",    0.85f, 0.09f, 0.02f, 0.09f, 0.02f, 0},
    {"KINSHI",      1.10f, 0.07f, 0.09f, 0.02f, 0.03f, 0},
    {"PROTEIN",     1.45f, 0.06f, 0.10f, 0.01f, 0.01f, 35},
};

// mmMax = largest specimen on record (approximate), used to draw every
// species at its true size relative to the others:
//   Hercules 172, Neptune 160, Caucasus 130, Giraffe stag 124, Black bull
//   (Dorcus titanus) 111, Sambar (Odontolabis) 106, Japanese rhino 88,
//   Saw stag 85, Thai kwang (Xylotrupes) 75.
const Species SPECIES[SPECIES_COUNT] = {
    {"JAPAN RHINO", "ด้วงกว่างญี่ปุ่น", true, EARTH, 100, 24, 22, 20, SOIL, 7, 40, 88,
     HEX(0x5c1a10), HEX(0x8e2416), HEX(0x4a140b), SH_FORK, FX_DEFDOWN, "FORK LIFT"},
    {"THAI KWANG", "ด้วงกว่างโซ้งไทย", true, FIRE, 95, 27, 20, 23, SOIL, 6, 35, 75,
     HEX(0x121213), HEX(0x1d1d20), HEX(0x121213), SH_TWIN, FX_DOUBLE, "TWIN HORN"},
    {"CAUCASUS", "ด้วงกว่างสามเขาคอเคซัส", true, THUNDER, 105, 31, 20, 17, SOIL, 6, 60, 130,
     HEX(0x151719), HEX(0x3d4230), HEX(0x151719), SH_THREE, FX_ALL, "TRIPLE HORN"},
    {"HERCULES", "ด้วงกว่างเฮอร์คิวลีส", true, EARTH, 125, 28, 26, 13, SOIL, 8, 70, 172,
     HEX(0x15110f), HEX(0xb3a55a), HEX(0x15110f), SH_LONG, FX_HEAVY, "GIANT THROW"},
    {"NEPTUNE", "ด้วงกว่างเนปจูน", true, WATER, 110, 27, 24, 16, SOIL, 7, 60, 160,
     HEX(0x1d1a18), HEX(0x2d2723), HEX(0x1d1a18), SH_TRIDENT, FX_DRAIN, "TRIDENT WAVE"},
    {"GIRAFFE STAG", "ด้วงคีมยีราฟ", false, WIND, 90, 30, 18, 24, KINSHI, 7, 50, 124,
     HEX(0x251b14), HEX(0x2d221a), HEX(0x2a1f17), SH_GIRAFFE, FX_PIERCE, "LANCE PINCH"},
    {"BLACK BULL", "ด้วงคีมกระทิงดำ", false, EARTH, 100, 25, 28, 18, KINSHI, 9, 40, 111,
     HEX(0x151313), HEX(0x1e1a19), HEX(0x171414), SH_BULL, FX_STUN, "SHOCK GRIP"},
    {"SAW STAG", "ด้วงคีมฟันเลื่อย", false, THUNDER, 88, 26, 21, 26, KINSHI, 6, 35, 85,
     HEX(0x5c2a12), HEX(0x6e3416), HEX(0x4a200d), SH_SAW, FX_BLEED, "SAW JAW"},
    {"SAMBAR STAG", "ด้วงคีมสมัน", false, WATER, 92, 28, 19, 25, KINSHI, 6, 45, 106,
     HEX(0x1c1512), HEX(0x3a2a18), HEX(0x2a1a10), SH_ANTLER, FX_MULTI, "ANTLER HOOK"},
};

// Big male L3 grubs. Weights and head widths from breeder records
// (beetlebreeding.ch: Hercules L3 14-15 mm heads and up to 37 g in mid L3,
// Japanese rhino 11 mm, Chalcosoma 14 mm, Odontolabis 10-12 mm; giraffe stag
// males 40-60 g at full L3). Lengths are the grub stretched out.
const LarvaInfo GRUB[SPECIES_COUNT] = {
    {100, 11, 35, HEX(0xb86a2a), HEX(0xf0e6c8), HEX(0x6e665c), true},   // Japanese rhino
    {85, 10, 25, HEX(0xa05c28), HEX(0xefe4c4), HEX(0x6a6258), true},    // Thai kwang
    {135, 16, 140, HEX(0x6e3c1c), HEX(0xeee2c2), HEX(0x5e564e), true},  // Caucasus
    {140, 16, 150, HEX(0xa8582a), HEX(0xf2e8cc), HEX(0x5a524a), true},  // Hercules
    {125, 15, 100, HEX(0x9a4e24), HEX(0xf0e4c6), HEX(0x5c544c), true},  // Neptune
    {105, 12, 55, HEX(0xd8983c), HEX(0xf6f0dc), HEX(0x9a8c74), false},  // Giraffe stag
    {90, 11, 35, HEX(0xd08a34), HEX(0xf4eed8), HEX(0x94866e), false},   // Black bull (Dorcus titanus)
    {75, 9, 20, HEX(0xdca040), HEX(0xf6f0dc), HEX(0x9c8e76), false},    // Saw stag
    {90, 11, 30, HEX(0xcc8430), HEX(0xf4ecd4), HEX(0x968870), false},   // Sambar (Odontolabis)
};

const StorySkill STORY_SKILL[STORY_SKILLS] = {
    {"QUICK JAB",   "JAB",     2, 19, SFX_FIRST,  "ALWAYS GOES FIRST"},
    {"SHELL BASH",  "SHELL",   2, 18, SFX_SHELL,  "HIT AND HARDEN"},
    {"VENOM BITE",  "VENOM",   3, 18, SFX_BLEED,  "POISON 3 TURNS"},
    {"STUN HORN",   "STUN",    3, 20, SFX_STUN,   "RIVAL SKIPS A TURN"},
    {"LEECH CLAMP", "LEECH",   3, 22, SFX_DRAIN,  "HEALS HALF THE HIT"},
    {"IRON PIERCE", "PIERCE",  4, 26, SFX_PIERCE, "GOES THROUGH SHELL"},
    {"TWIN HORNS",  "TWIN",    4, 17, SFX_DOUBLE, "HITS TWICE"},
    {"METEOR DROP", "METEOR",  4, 34, SFX_HEAVY,  "HUGE, GOES LAST"},
    {"SKY TOSS",    "SKYTOSS", 5, 30, SFX_TOSS,   "HIT AND BREAK SHELL"},
    {"KING CRUSH",  "KING",    5, 38, SFX_KING,   "PIERCE AND STUN"},
};

const char *const SYMBOL_NAME[S_COUNT] = {"TACKLE", "GRAB", "SPECIAL", "GUARD", "CRIT!", "MISS", "ELEMENT", "ELEMENT!",
                                          "QUICK JAB", "SHELL BASH", "VENOM BITE", "STUN HORN", "LEECH CLAMP",
                                          "IRON PIERCE", "TWIN HORNS", "METEOR DROP", "SKY TOSS", "KING CRUSH"};
const uint8_t SYMBOL_POWER[S_COUNT] = {12, 17, 22, 0, 26, 0, 16, 25, 19, 18, 18, 20, 22, 26, 17, 34, 30, 38};
const uint16_t SYMBOL_COLOR[S_COUNT] = {HEX(0xd69a45), HEX(0xffb627), HEX(0xef5a3f), HEX(0x4fb0e8),
                                        HEX(0xffe066), HEX(0x6b5a4a), HEX(0x9ad0ff), HEX(0xc0a0ff),
                                        HEX(0xffd0a0), HEX(0xa0c8ff), HEX(0xa0e070), HEX(0xffe066), HEX(0xff8080),
                                        HEX(0xd0d0e0), HEX(0xffb627), HEX(0xff6a3a), HEX(0x8ad8ff), HEX(0xffd700)};

const char *const CAUSE_NAME[] = {"",          "STARVED",       "DRIED OUT",  "SOIL TOO WET",
                                  "SOIL HEAT", "STRESS",        "GREEN MOLD", "MITES",
                                  "PUPA BROKEN", "OLD AGE",     "NO JELLY",   "FELL IN BATTLE", "BADLY HURT"};

}  // namespace bb
