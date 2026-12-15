#include "sprites.h"
#include <math.h>
#include "models.h"

namespace bb {

static uint16_t sprBuf[SPR_W * SPR_H];


// Original pixel art drawn from shapes, so no image files are needed.
void beetleSprite(Px &p, uint8_t species, bool pupa, SpriteState st, int legPhase, float k) {
  p.clear();
  p.xform(24, 70, k);
  Model3D m(p, VIEW_TOP, 24, 58);
  buildModel(m, species, pupa, st == SPR_DEAD, legPhase);
  m.render();
  p.outline(st == SPR_DEAD ? rgb565(0x18, 0x18, 0x18) : rgb565(0x0d, 0x08, 0x06));
}

static uint16_t sideBuf[SIDE_W * SIDE_H];


// Side views, facing right, feet at y ~ 66. Each species is drawn from its
// real profile: the shape of the horns or jaws is what makes it recognisable.
void sideSprite(Px &p, uint8_t species, SpriteState st, int legPhase, float k) {
  p.clear();
  p.xform(28, 66, k);
  Model3D m(p, VIEW_SIDE, 40, 60);
  buildModel(m, species, false, st == SPR_DEAD, legPhase);
  m.render();
  p.outline(st == SPR_DEAD ? rgb565(0x18, 0x18, 0x18) : rgb565(0x0d, 0x08, 0x06));
}

// Pixels per mm. A record Hercules (172 mm) fills the sprite canvas.
static float lenTop[SPECIES_COUNT], lenSide[SPECIES_COUNT];
static const float REF_MM = 172.0f;

static float measured(uint8_t species, bool side) {
  float *cache = side ? lenSide : lenTop;
  if (cache[species] > 0) return cache[species];
  int x0, y0, x1, y1;
  if (side) {
    Px p(SIDE_W, SIDE_H, sideBuf);
    sideSprite(p, species, SPR_OK, 0, 1);
    p.bbox(x0, y0, x1, y1);
    cache[species] = (float)(x1 - x0 + 1);
  } else {
    Px p(SPR_W, SPR_H, sprBuf);
    beetleSprite(p, species, false, SPR_OK, 0, 1);
    p.bbox(x0, y0, x1, y1);
    cache[species] = (float)(y1 - y0 + 1);
  }
  return cache[species];
}

// Top view: a record Hercules is 60 sprite pixels long.
static const float TOP_PX_PER_MM = 60.0f / REF_MM;

float topScale(uint8_t species, uint8_t mm) {
  if (!mm) mm = (SPECIES[species].mmMin + SPECIES[species].mmMax) / 2;
  return mm * TOP_PX_PER_MM / measured(species, false);
}

// Side view: a record Hercules is 62 sprite pixels long (124 px at 2x), so two
// beetles fit facing each other on the round screen.
static const float SIDE_PX_PER_MM = 62.0f / REF_MM;

float sideScale(uint8_t species, uint8_t mm) {
  if (!mm) mm = (SPECIES[species].mmMin + SPECIES[species].mmMax) / 2;
  return mm * SIDE_PX_PER_MM / measured(species, true);
}

void drawSide(Gfx &g, uint8_t species, uint8_t mm, int tipX, int footY, int scale, int frame, bool faceLeft,
              bool dead) {
  Px p(SIDE_W, SIDE_H, sideBuf);
  sideSprite(p, species, dead ? SPR_DEAD : SPR_OK, frame, sideScale(species, mm));
  int x0, y0, x1, y1;
  if (!p.bbox(x0, y0, x1, y1)) return;
  int top = footY - (y1 + 1) * scale;
  if (!faceLeft) {
    p.blit(g, tipX - (x1 + 1) * scale, top, scale);
    return;
  }
  int left = tipX;  // mirrored: grid column x1 (the tip) lands at tipX
  for (int y = 0; y < SIDE_H; y++)
    for (int x = x0; x <= x1; x++) {
      uint16_t c = p.get(x, y);
      if (c != Px::CLEAR) g.fillRect(left + (x1 - x) * scale, top + y * scale, scale, scale, c);
    }
}

void drawSidePose(Gfx &g, uint8_t species, uint8_t mm, int tipX, int footY, float zoom, int frame, bool faceLeft,
                  float tilt, int lift, bool dead) {
  Px p(SIDE_W, SIDE_H, sideBuf);
  sideSprite(p, species, dead ? SPR_DEAD : SPR_OK, frame, sideScale(species, mm) * zoom);
  int x0, y0, x1, y1;
  if (!p.bbox(x0, y0, x1, y1)) return;
  // screen position of sprite pixel (x, y) before tilting
  int len = x1 - x0 + 1;
  int top = footY - (y1 + 1) - lift;
  int left = faceLeft ? tipX : tipX - len;
  // pivot: the back foot
  float px = faceLeft ? (float)(left + len) : (float)left, py = (float)(footY - lift);
  float ca = cosf(tilt), sa = sinf(tilt);
  if (faceLeft) sa = -sa;  // nose up means turning the other way when mirrored
  if (tilt > -0.01f && tilt < 0.01f) {
    for (int y = y0; y <= y1; y++)
      for (int x = x0; x <= x1; x++) {
        uint16_t c = p.get(x, y);
        if (c == Px::CLEAR) continue;
        int sx = faceLeft ? left + (x1 - x) : left + (x - x0);
        g.fillRect(sx, top + y, 1, 1, c);
      }
    return;
  }
  // inverse mapping over the rotated box so the tilted sprite has no holes
  // rotated corners of the sprite box give the area to fill
  float bx0 = 1e9f, by0 = 1e9f, bx1 = -1e9f, by1 = -1e9f;
  float cxs[2] = {(float)left - px, (float)(left + len) - px};
  float cys[2] = {(float)(top + y0) - py, (float)(top + y1 + 1) - py};
  for (float ux : cxs)
    for (float uy : cys) {
      float dx = ux * ca + uy * sa, dy = -ux * sa + uy * ca;
      if (dx < bx0) bx0 = dx;
      if (dx > bx1) bx1 = dx;
      if (dy < by0) by0 = dy;
      if (dy > by1) by1 = dy;
    }
  for (int dy = (int)by0 - 1; dy <= (int)by1 + 1; dy++)
    for (int dx = (int)bx0 - 1; dx <= (int)bx1 + 1; dx++) {
      float ux = dx * ca - dy * sa;  // rotate back by -tilt
      float uy = dx * sa + dy * ca;
      float qx = px + ux, qy = py + uy;
      int sxp = (int)floorf(qx - left + 0.5f), syp = (int)floorf(qy - top + 0.5f);
      int x = faceLeft ? x1 - sxp : x0 + sxp;
      if (x < x0 || x > x1 || syp < y0 || syp > y1) continue;
      uint16_t c = p.get(x, syp);
      if (c != Px::CLEAR) g.fillRect((int)px + dx, (int)py + dy, 1, 1, c);
    }
}

void larvaSprite(Px &p, SpriteState st, bool mold, int wiggle) {
  p.clear();
  uint16_t body = st == SPR_DEAD ? rgb565(0x5d, 0x4c, 0x3e)
                  : st == SPR_SICK ? rgb565(0xcf, 0xc5, 0x9a)
                                   : rgb565(0xef, 0xe3, 0xc2);
  uint16_t head = st == SPR_DEAD ? rgb565(0x44, 0x37, 0x2f) : rgb565(0xc4, 0x76, 0x2c);
  const float cx = 24, cy = 28, R = 11.5f;
  float w = wiggle ? 6 : 0;
  for (int i = 11; i >= 0; i--) {
    float a = (222 - i * 24 + w) * 3.14159f / 180;
    float r = 3.6f + (i < 8 ? i : 8) * 0.22f;
    p.ell(cx + cosf(a) * R, cy - sinf(a) * R, r, r, body);
    // segment rings
    if (i % 2 == 0) p.ell(cx + cosf(a) * R, cy - sinf(a) * R, r * 0.35f, r * 0.35f, shade(body, 0.92f));
  }
  float ha = (238 + w) * 3.14159f / 180;
  p.ell(cx + cosf(ha) * R * 1.1f, cy - sinf(ha) * R * 1.1f, 3.8f, 3.4f, head);
  uint16_t leg = rgb565(0x8a, 0x5a, 0x2a);
  static const int legA[3] = {250, 268, 286};
  for (int a : legA) {
    float r = (a + w) * 3.14159f / 180;
    p.stroke(cx + cosf(r) * R * 0.55f, cy - sinf(r) * R * 0.55f, cx + cosf(r) * R * 0.25f,
             cy - sinf(r) * R * 0.25f + 1, 0.8f, leg);
  }
  if (mold) {
    uint32_t s = 12345;
    for (int i = 0; i < 40; i++) {
      s = s * 1103515245 + 12345;
      int x = 6 + (s >> 8) % 36, y = 10 + (s >> 16) % 34;
      if (p.get(x, y) != Px::CLEAR) p.set(x, y, (s & 1) ? rgb565(0xa9, 0xd8, 0x6e) : rgb565(0xee, 0xf8, 0xd8));
    }
  }
  p.outline(rgb565(0x4a, 0x30, 0x20));
}

// Top-down sprites are centred on what was drawn, so long horns stay on screen.
static void blitTop(Gfx &g, const Px &p, int cx, int cy, int scale, bool flipY) {
  int x0, y0, x1, y1;
  if (!p.bbox(x0, y0, x1, y1)) return;
  int midY = (y0 + y1 + 1) / 2;
  int ay = flipY ? SPR_H - midY : midY;
  p.blit(g, cx - 24 * scale, cy - ay * scale, scale, flipY);
}

void drawSpecies(Gfx &g, uint8_t species, uint8_t mm, int cx, int cy, int scale, int frame, bool dead, bool flipY) {
  Px p(SPR_W, SPR_H, sprBuf);
  beetleSprite(p, species, false, dead ? SPR_DEAD : SPR_OK, frame, topScale(species, mm));
  blitTop(g, p, cx, cy, scale, flipY);
}

void drawBeetle(Gfx &g, const Beetle &b, int cx, int cy, int scale, int frame) {
  Px p(SPR_W, SPR_H, sprBuf);
  int bob = (frame & 1) ? scale : 0;
  switch (b.stage) {
    case LARVA:
      larvaSprite(p, (b.mold || b.mites || b.heat > 70) ? SPR_SICK : SPR_OK, b.mold, frame & 1);
      bob = 0;
      break;
    case PUPA:
      beetleSprite(p, b.species, true, SPR_OK, 0, topScale(b.species, 0));
      bob = 0;
      break;
    case ADULT:
      beetleSprite(p, b.species, false, SPR_OK, frame, topScale(b.species, b.sizeMm));
      break;
    case DEAD:
      if (b.hp == 0) larvaSprite(p, SPR_DEAD, false, 0);  // died before adulthood
      else beetleSprite(p, b.species, false, SPR_DEAD, 0, topScale(b.species, b.sizeMm));
      bob = 0;
      break;
    default:
      return;
  }
  if (b.stage == LARVA || (b.stage == DEAD && b.hp == 0)) p.blit(g, cx - SPR_W * scale / 2, cy - 28 * scale, scale);
  else blitTop(g, p, cx, cy + bob, scale, false);
}

}  // namespace bb
