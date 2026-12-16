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
  IC_ZIP,
  IC_PLAY,
  IC_GAME,
  IC_BAG,
  IC_IT_FOOD,
  IC_IT_WATER,
  IC_IT_VITA,
  IC_IT_SKIN,
  IC_IT_TIME,
  IC_STAR,
  IC_ANT,
  IC_ROCK,
  IC_PAPER,
  IC_SCISSORS,
  IC_SHAKE,
  IC_TAP,
  IC_HEAL,
  IC_SKILL,
  IC_SHIELD,
  IC_EL_EARTH,
  IC_EL_WIND,
  IC_EL_FIRE,
  IC_EL_THUNDER,
  IC_EL_LIGHT,
  IC_EL_DARK,
  IC_FLOOD,
  IC_HEAT,
  IC_QUAKE,
  IC_EGG,
  IC_RARE_EGG,
  IC_DUNGEON,
  IC_BOSS,
  IC_COIN,
  IC_LOCK,
  IC_STORY,
  IC_RANK,
  IC_HURT,
  IC_SCENE,
  IC_TRADE,
  IC_SETUP, IC_CAKE, IC_GIFT,
  IC_CARE, IC_ITEMS, IC_BATTLE, IC_HOME, IC_HORNET,
  IC_COUNT
};

// Draws icon `id` centred on (cx, cy), each icon pixel scale x scale.
void drawIcon(Gfx &g, Icon id, int cx, int cy, int scale);
// Same, with every colour faded towards bg by `fade` (0 = full, 1 = gone).
void drawIconFaded(Gfx &g, Icon id, int cx, int cy, int scale, float fade, uint16_t bg);
// Picture for an element.
Icon elementIcon(uint8_t el);

}  // namespace bb
