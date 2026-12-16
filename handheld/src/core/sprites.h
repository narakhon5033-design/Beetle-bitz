#pragma once
#include "gfx.h"
#include "game.h"

namespace bb {

constexpr int SPR_W = 48, SPR_H = 92;

enum SpriteState : uint8_t { SPR_OK, SPR_SICK, SPR_DEAD, SPR_PUPA };

// Builds a top-down pixel beetle (head up) into px (SPR_W x SPR_H).
// k scales the beetle around its body centre (1 = record-size Hercules scale).
void beetleSprite(Px &px, uint8_t species, bool pupa, SpriteState st, int legPhase, float k = 1);
constexpr int SIDE_W = 128, SIDE_H = 72;
// Side view (facing right), feet at y ~ 45.
void sideSprite(Px &px, uint8_t species, SpriteState st, int legPhase, float k = 1);
// Real-scale drawing: every beetle uses the same pixels-per-mm, so a 172 mm
// Hercules is drawn more than twice as long as a 75 mm Thai kwang.
// tipX is where the front tip (horn or jaws) ends; the beetle faces the tip.
void drawSide(Gfx &g, uint8_t species, uint8_t sizeMm, int tipX, int footY, int scale, int frame, bool faceLeft,
              bool dead = false);
// Battle pose: side view drawn at `zoom` times its real-scale size, tilted by
// `tilt` radians around the back foot (positive = nose up, rearing), raised by
// `lift` pixels. The front tip sits at tipX when not tilted.
void drawSidePose(Gfx &g, uint8_t species, uint8_t sizeMm, int tipX, int footY, float zoom, int frame, bool faceLeft,
                  float tilt, int lift, SpriteState st = SPR_OK);
// Any angle: the 3D model turned by yaw (0 = head to screen right, -pi/2 =
// facing you, pi/2 = walking away) and seen from pitch radians above.
// (cx, footY) is the middle of the body on the ground; lift raises it.
// flap < 0 = walking, 0..1 = flying with that wing beat.
void drawBeetle3D(Gfx &g, uint8_t species, uint8_t sizeMm, int cx, int footY, float zoom, float yaw, float pitch,
                  int frame, float flap, int lift, SpriteState st = SPR_OK);
// The big scratch buffer (144 x 112) the side and 3D views draw into; other
// models may borrow it between those draws.
uint16_t *spriteScratch();
float topScale(uint8_t species, uint8_t sizeMm);
float sideScale(uint8_t species, uint8_t sizeMm);
void larvaSprite(Px &px, SpriteState st, bool mold, int wiggle);

// ---- realistic grubs (side view, curled in a C) ----
// Instars: L1 0-15 % growth, L2 15-35 %, L3 35-100 % (L3 is the long one).
int larvaInstar(float growth);
// Size now, from the species' L3 record: length (mm), weight (g), body
// radius and head width (mm). Inside an instar the grub gets fatter, but the
// head stays the same until the next moult.
void larvaSize(uint8_t species, float growth, float &lenMm, float &weightG, float &radiusMm, float &headMm);
constexpr int LARVA_W = 80, LARVA_H = 72;
// Draws the grub into px (LARVA_W x LARVA_H), centred, at real scale
// (LARVA_PX_PER_MM buffer pixels per mm).
constexpr float LARVA_PX_PER_MM = 0.47f;
void larvaModel(Px &px, uint8_t species, float growth, SpriteState st, bool mold, int wiggle);
// Half the width of the curled grub on screen at `scale` (for its chamber).
int larvaRadius(uint8_t species, float growth, int scale);
// Draws the right sprite for a beetle's stage, centred at (cx, cy).
void drawBeetle(Gfx &g, const Beetle &b, int cx, int cy, int scale, int frame);
void drawSpecies(Gfx &g, uint8_t species, uint8_t sizeMm, int cx, int cy, int scale, int frame, bool dead, bool flipY);

}  // namespace bb
