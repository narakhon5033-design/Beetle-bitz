#pragma once
#include "gfx.h"
#include "game.h"

namespace bb {

constexpr int SPR_W = 48, SPR_H = 52;

enum SpriteState : uint8_t { SPR_OK, SPR_SICK, SPR_DEAD };

// Builds a top-down pixel beetle (head up) into px (SPR_W x SPR_H).
void beetleSprite(Px &px, uint8_t species, bool pupa, SpriteState st, int legPhase);
void larvaSprite(Px &px, SpriteState st, bool mold, int wiggle);
// Draws the right sprite for a beetle's stage, centred at (cx, cy).
void drawBeetle(Gfx &g, const Beetle &b, int cx, int cy, int scale, int frame);
void drawSpecies(Gfx &g, uint8_t species, int cx, int cy, int scale, int frame, bool dead, bool flipY);

}  // namespace bb
