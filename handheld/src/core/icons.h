// Small 16x16 pixel icons for menus, so the game can be played without
// reading. Drawn from character maps in icons.cpp.
#pragma once
#include <stdint.h>
#include "gfx.h"

namespace bb {

enum Icon : uint8_t {
  IC_STATUS,
  IC_FEED,
  IC_WATER,
  IC_CLEAN,
  IC_TRAIN,
  IC_ARENA,
  IC_LINK,
  IC_BOOK,
  IC_TANK,
  IC_CLOCK,
  IC_MAT,
  IC_KINSHI,
  IC_POWER,
  IC_SPEED,
  IC_PRACTICE,
  IC_HOST,
  IC_JOIN,
  IC_COUNT
};

// Draws icon `id` centred on (cx, cy), each icon pixel scale x scale.
void drawIcon(Gfx &g, Icon id, int cx, int cy, int scale);

}  // namespace bb
