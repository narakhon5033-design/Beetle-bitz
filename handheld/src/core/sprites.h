#pragma once
#include "gfx.h"
#include "game.h"

namespace bb {

constexpr int SPR_W = 48, SPR_H = 92;

enum SpriteState : uint8_t { SPR_OK, SPR_SICK, SPR_DEAD };

// Builds a top-down pixel beetle (head up) into px (SPR_W x SPR_H).
// k scales the beetle around its body centre (1 = record-size Hercules scale).
void beetleSprite(Px &px, uint8_t species, bool pupa, SpriteState st, int legPhase, float k = 1);
constexpr int SIDE_W = 100, SIDE_H = 48;
// Side view (facing right), feet at y ~ 45.
void sideSprite(Px &px, uint8_t species, SpriteState st, int legPhase, float k = 1);
// Real-scale drawing: every beetle uses the same pixels-per-mm, so a 172 mm
// Hercules is drawn more than twice as long as a 75 mm Thai kwang.
// tipX is where the front tip (horn or jaws) ends; the beetle faces the tip.
void drawSide(Gfx &g, uint8_t species, uint8_t sizeMm, int tipX, int footY, int scale, int frame, bool faceLeft,
              bool dead = false);
float topScale(uint8_t species, uint8_t sizeMm);
float sideScale(uint8_t species, uint8_t sizeMm);
void larvaSprite(Px &px, SpriteState st, bool mold, int wiggle);
// Draws the right sprite for a beetle's stage, centred at (cx, cy).
void drawBeetle(Gfx &g, const Beetle &b, int cx, int cy, int scale, int frame);
void drawSpecies(Gfx &g, uint8_t species, uint8_t sizeMm, int cx, int cy, int scale, int frame, bool dead, bool flipY);

}  // namespace bb
