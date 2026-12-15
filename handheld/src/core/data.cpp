#include "data.h"

namespace bb {

#define HEX(h) rgb565(((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255)

const char *const EL_NAME[EL_COUNT] = {"WOOD", "FIRE", "EARTH", "METAL", "WATER"};
const uint16_t EL_COLOR[EL_COUNT] = {HEX(0x8cc152), HEX(0xef5a3f), HEX(0xd69a45), HEX(0xc3cfd6), HEX(0x4fb0e8)};

const FoodInfo FOODS[FOOD_COUNT] = {
    //  name        grow   hp     atk    def    spd    heat
    {"LEAF SOIL",   1.00f, 0.24f, 0.03f, 0.03f, 0.03f, 0},
    {"OLD WOOD",    0.85f, 0.09f, 0.02f, 0.09f, 0.02f, 0},
    {"MUSHROOM LOG",1.10f, 0.07f, 0.09f, 0.02f, 0.03f, 0},
    {"PROTEIN",     1.45f, 0.06f, 0.10f, 0.01f, 0.01f, 35},
};

// mmMax = largest specimen on record (approximate), used to draw every
// species at its true size relative to the others:
//   Hercules 172, Neptune 160, Caucasus 130, Giraffe stag 124, Black bull
//   (Dorcus titanus) 111, Sambar (Odontolabis) 106, Japanese rhino 88,
//   Saw stag 85, Thai kwang (Xylotrupes) 75.
const Species SPECIES[SPECIES_COUNT] = {
    {"JAPAN RHINO", "ด้วงกว่างญี่ปุ่น", true, WOOD, 100, 24, 22, 20, SOIL, 7, 40, 88,
     HEX(0x6e2e17), HEX(0x7b3a1d), HEX(0x5a2412), SH_FORK, FX_DEFDOWN, "FORK LIFT"},
    {"THAI KWANG", "ด้วงกว่างโซ้งไทย", true, FIRE, 95, 27, 20, 23, SOIL, 6, 35, 75,
     HEX(0x40200f), HEX(0x5c2d14), HEX(0x3a1a0c), SH_TWIN, FX_DOUBLE, "TWIN HORN"},
    {"CAUCASUS", "ด้วงกว่างสามเขาคอเคซัส", true, METAL, 105, 31, 20, 17, SOIL, 6, 60, 130,
     HEX(0x1d2a2c), HEX(0x28403f), HEX(0x1b2828), SH_THREE, FX_ALL, "TRIPLE HORN"},
    {"HERCULES", "ด้วงกว่างเฮอร์คิวลีส", true, EARTH, 125, 28, 26, 13, SOIL, 8, 70, 172,
     HEX(0x1b1716), HEX(0xbba45c), HEX(0x1b1716), SH_LONG, FX_HEAVY, "GIANT THROW"},
    {"NEPTUNE", "ด้วงกว่างเนปจูน", true, WATER, 110, 27, 24, 16, WOODCHIP, 7, 60, 160,
     HEX(0x1d1a18), HEX(0x2d2723), HEX(0x1d1a18), SH_TRIDENT, FX_DRAIN, "TRIDENT WAVE"},
    {"GIRAFFE STAG", "ด้วงคีมยีราฟ", false, WOOD, 90, 30, 18, 24, KINSHI, 7, 50, 124,
     HEX(0x251b14), HEX(0x2d221a), HEX(0x2a1f17), SH_GIRAFFE, FX_PIERCE, "LANCE PINCH"},
    {"BLACK BULL", "ด้วงคีมกระทิงดำ", false, EARTH, 100, 25, 28, 18, WOODCHIP, 9, 40, 111,
     HEX(0x151313), HEX(0x1e1a19), HEX(0x171414), SH_BULL, FX_STUN, "SHOCK GRIP"},
    {"SAW STAG", "ด้วงคีมฟันเลื่อย", false, METAL, 88, 26, 21, 26, WOODCHIP, 6, 35, 85,
     HEX(0x5c2a12), HEX(0x6e3416), HEX(0x4a200d), SH_SAW, FX_BLEED, "SAW JAW"},
    {"SAMBAR STAG", "ด้วงคีมสมัน", false, WATER, 92, 28, 19, 25, KINSHI, 6, 45, 106,
     HEX(0x1c1512), HEX(0x3a2a18), HEX(0x2a1a10), SH_ANTLER, FX_MULTI, "ANTLER HOOK"},
};

const char *const SYMBOL_NAME[S_COUNT] = {"TACKLE", "GRAB", "SPECIAL", "GUARD", "CRIT!", "MISS"};
const uint8_t SYMBOL_POWER[S_COUNT] = {12, 17, 22, 0, 26, 0};
const uint16_t SYMBOL_COLOR[S_COUNT] = {HEX(0xd69a45), HEX(0xffb627), HEX(0xef5a3f),
                                        HEX(0x4fb0e8), HEX(0xffe066), HEX(0x6b5a4a)};

const char *const CAUSE_NAME[] = {"",          "STARVED",       "DRIED OUT",  "SOIL TOO WET",
                                  "SOIL HEAT", "STRESS",        "GREEN MOLD", "MITES",
                                  "PUPA BROKEN", "OLD AGE",     "NO JELLY",   "FELL IN BATTLE"};

}  // namespace bb
