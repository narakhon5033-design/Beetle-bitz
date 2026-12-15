#include "sprites.h"
#include <math.h>

namespace bb {

static uint16_t sprBuf[SPR_W * SPR_H];

// Original pixel art drawn from shapes, so no image files are needed.
void beetleSprite(Px &p, uint8_t species, bool pupa, SpriteState st, int legPhase, float k) {
  p.clear();
  p.xform(24, 46, k);
  const Species &s = SPECIES[species];
  uint16_t body = s.body, ely = s.elytra, horn = s.hornCol;
  if (pupa) {
    body = rgb565(0xc9, 0x8a, 0x4a);
    ely = rgb565(0xd9, 0xa0, 0x5c);
    horn = rgb565(0xb8, 0x78, 0x3c);
  }
  if (st == SPR_DEAD) {
    body = grey565(body);
    ely = grey565(ely);
    horn = grey565(horn);
  }
  // Very dark species still need to read on a dark screen.
  uint16_t bodyL = shade(body, 1.25f), elyL = shade(ely, 1.35f);
  const float cx = 24, by = 48;  // abdomen centre

  // legs
  if (!pupa) {
    uint16_t leg = shade(body, 1.15f);
    int wig = (legPhase & 1) ? 1 : 0;
    for (int side = -1; side <= 1; side += 2) {
      p.stroke(cx + side * 6, by - 9, cx + side * 14, by - 13 - wig, 0.7f, leg);
      p.stroke(cx + side * 14, by - 13 - wig, cx + side * 16, by - 17, 0.6f, leg);
      p.stroke(cx + side * 7, by - 3, cx + side * 16, by - 1 + wig, 0.7f, leg);
      p.stroke(cx + side * 16, by - 1 + wig, cx + side * 18, by + 3, 0.6f, leg);
      p.stroke(cx + side * 6, by + 4, cx + side * 13, by + 11 - wig, 0.7f, leg);
      p.stroke(cx + side * 13, by + 11 - wig, cx + side * 14, by + 15, 0.6f, leg);
    }
  }

  // abdomen / wing covers
  float ex = s.horn ? 9.5f : 8.0f, ey = s.horn ? 11.0f : 10.0f;
  p.ell(cx, by, ex, ey, ely);
  // highlight
  p.ell(cx - 3.5f, by - 3, 2.2f, 4.5f, elyL);
  p.ell(cx + 3.5f, by - 3, 1.5f, 3.5f, shade(ely, 1.18f));
  // seam
  bool herc = s.shape == SH_LONG && !pupa;
  for (int y = (int)(by - ey + 2); y < (int)(by + ey - 1); y++)
    p.dot(cx, y, herc ? rgb565(0x10, 0x0c, 0x0a) : shade(ely, 0.55f));
  if (herc) {
    // Hercules: olive-yellow wing covers with a black seam and sparse,
    // irregular black spots (they darken to black in humid air).
    static const float spots[][3] = {{-5, -6, 1.0f}, {-3, 2, 1.3f},  {-6.5f, 4, 0.9f}, {-2, 7, 1.1f},
                                     {4, -5, 1.2f},  {6.5f, 1, 1.0f}, {3, 5, 1.3f},    {5, 8, 0.8f},
                                     {-4, -1, 0.8f}, {2, -1, 0.7f},  {-6, -3, 0.6f},  {7, -2, 0.6f}};
    uint16_t spot = st == SPR_DEAD ? rgb565(0x30, 0x30, 0x30) : rgb565(0x14, 0x10, 0x0c);
    for (auto &sp : spots) p.ell(cx + sp[0], by + sp[1], sp[2], sp[2] * 0.9f, spot);
  }

  // pronotum
  float pry = by - ey - 2.5f;
  p.ell(cx, pry, s.horn ? 8.0f : 6.5f, 4.2f, body);
  p.ell(cx - 2.5f, pry - 1.2f, 2.0f, 1.2f, bodyL);
  // head
  float hy = pry - 5.0f;
  p.ell(cx, hy, s.horn ? 3.6f : 5.0f, 2.6f, body);

  // horns / jaws
  switch (s.shape) {
    case SH_FORK:  // Japanese rhino: one forked head horn
      p.stroke(cx, hy, cx, hy - 10, 1.4f, horn);
      p.stroke(cx, hy - 10, cx - 4, hy - 14, 1.0f, horn);
      p.stroke(cx, hy - 10, cx + 4, hy - 14, 1.0f, horn);
      p.stroke(cx, pry - 2, cx, pry - 5, 1.0f, horn);
      break;
    case SH_TWIN:  // Thai kwang: two long thoracic horns
      p.stroke(cx - 3, pry - 2, cx - 6, hy - 14, 1.2f, horn);
      p.stroke(cx + 3, pry - 2, cx + 6, hy - 14, 1.2f, horn);
      p.stroke(cx - 6, hy - 14, cx - 4, hy - 17, 0.8f, horn);
      p.stroke(cx + 6, hy - 14, cx + 4, hy - 17, 0.8f, horn);
      p.stroke(cx, hy, cx, hy - 6, 1.0f, horn);
      break;
    case SH_THREE:  // Caucasus: two side horns and one head horn
      p.stroke(cx - 6, pry - 1, cx - 11, hy - 9, 1.2f, horn);
      p.stroke(cx - 11, hy - 9, cx - 9, hy - 15, 1.0f, horn);
      p.stroke(cx + 6, pry - 1, cx + 11, hy - 9, 1.2f, horn);
      p.stroke(cx + 11, hy - 9, cx + 9, hy - 15, 1.0f, horn);
      p.stroke(cx, hy, cx, hy - 12, 1.3f, horn);
      break;
    case SH_LONG:  // Hercules: very long thoracic horn above a head horn
      // the thoracic horn is about as long as the whole body
      p.stroke(cx, pry - 2, cx, 1, 1.5f, horn);
      p.stroke(cx - 1.5f, 10, cx + 1.5f, 10, 0.6f, rgb565(0xc8, 0xa0, 0x60));
      p.stroke(cx - 1.5f, 16, cx + 1.5f, 16, 0.6f, rgb565(0xc8, 0xa0, 0x60));
      p.stroke(cx, 1, cx - 2, 4, 0.7f, horn);
      p.stroke(cx, 1, cx + 2, 4, 0.7f, horn);
      p.stroke(cx - 2, hy - 2, cx - 2, hy - 16, 1.0f, horn);
      break;
    case SH_TRIDENT:
      // Neptune: the lower (head) horn is the longest, longer than the body;
      // the upper (thoracic) horn is shorter, with a short spike on each side.
      p.stroke(cx, hy, cx, 1, 1.2f, horn);
      p.stroke(cx, 1, cx - 1.5f, 3, 0.6f, horn);
      p.stroke(cx, 1, cx + 1.5f, 3, 0.6f, horn);
      p.stroke(cx, pry - 2, cx, hy - 14, 1.6f, horn);
      p.stroke(cx - 4.5f, pry - 1, cx - 7, hy - 6, 1.0f, horn);
      p.stroke(cx + 4.5f, pry - 1, cx + 7, hy - 6, 1.0f, horn);
      break;
    case SH_GIRAFFE:  // very long, nearly straight jaws
      p.stroke(cx - 3, hy - 1, cx - 7, hy - 20, 1.1f, horn);
      p.stroke(cx + 3, hy - 1, cx + 7, hy - 20, 1.1f, horn);
      p.stroke(cx - 7, hy - 20, cx - 4, hy - 23, 0.8f, horn);
      p.stroke(cx + 7, hy - 20, cx + 4, hy - 23, 0.8f, horn);
      break;
    case SH_BULL:  // short thick curved jaws
      p.stroke(cx - 3, hy - 1, cx - 7, hy - 6, 1.7f, horn);
      p.stroke(cx - 7, hy - 6, cx - 3, hy - 10, 1.4f, horn);
      p.stroke(cx + 3, hy - 1, cx + 7, hy - 6, 1.7f, horn);
      p.stroke(cx + 7, hy - 6, cx + 3, hy - 10, 1.4f, horn);
      break;
    case SH_SAW:  // curved jaws with teeth
      p.stroke(cx - 3, hy - 1, cx - 8, hy - 9, 1.2f, horn);
      p.stroke(cx - 8, hy - 9, cx - 3, hy - 15, 1.0f, horn);
      p.stroke(cx + 3, hy - 1, cx + 8, hy - 9, 1.2f, horn);
      p.stroke(cx + 8, hy - 9, cx + 3, hy - 15, 1.0f, horn);
      for (int i = 0; i < 3; i++) {
        p.dot(cx - 5 + i, hy - 6 - i * 2, horn);
        p.dot(cx + 5 - i, hy - 6 - i * 2, horn);
      }
      break;
    case SH_ANTLER:  // branched jaws like deer antlers
      p.stroke(cx - 3, hy - 1, cx - 9, hy - 10, 1.1f, horn);
      p.stroke(cx - 9, hy - 10, cx - 6, hy - 16, 0.9f, horn);
      p.stroke(cx - 7, hy - 7, cx - 3, hy - 9, 0.8f, horn);
      p.stroke(cx + 3, hy - 1, cx + 9, hy - 10, 1.1f, horn);
      p.stroke(cx + 9, hy - 10, cx + 6, hy - 16, 0.9f, horn);
      p.stroke(cx + 7, hy - 7, cx + 3, hy - 9, 0.8f, horn);
      break;
  }
  if (!s.horn && species == 8) {  // sambar stag: golden shoulder patches
    p.ell(cx - 4.5f, pry, 1.6f, 1.6f, rgb565(0xc4, 0x90, 0x2e));
    p.ell(cx + 4.5f, pry, 1.6f, 1.6f, rgb565(0xc4, 0x90, 0x2e));
  }
  // eyes
  if (!pupa) {
    uint16_t eye = st == SPR_DEAD ? rgb565(0x60, 0x60, 0x60) : rgb565(0xff, 0xe0, 0x66);
    p.dot(cx - (s.horn ? 3 : 4), hy, eye);
    p.dot(cx + (s.horn ? 3 : 4), hy, eye);
  }
  p.outline(st == SPR_DEAD ? rgb565(0x18, 0x18, 0x18) : rgb565(0x0d, 0x08, 0x06));
}

static uint16_t sideBuf[SIDE_W * SIDE_H];

void sideSprite(Px &p, uint8_t species, SpriteState st, int legPhase, float k) {
  p.clear();
  p.xform(30, 45, k);
  const Species &s = SPECIES[species];
  uint16_t body = s.body, ely = s.elytra, horn = s.hornCol;
  if (st == SPR_DEAD) {
    body = grey565(body);
    ely = grey565(ely);
    horn = grey565(horn);
  }
  uint16_t leg = shade(body, 1.2f);
  int w = legPhase & 1;
  // legs (far side darker, drawn first)
  uint16_t legFar = shade(body, 0.9f);
  p.stroke(22, 26 + 8, 14, 31 + w + 8, 0.7f, legFar);
  p.stroke(14, 31 + w + 8, 10, 36 + 8, 0.6f, legFar);
  p.stroke(36, 26 + 8, 42, 31 + 8, 0.7f, legFar);
  p.stroke(42, 31 + 8, 46, 36 - w + 8, 0.6f, legFar);
  // body
  bool horned = s.horn;
  float bx = 25, by = 22;
  p.ell(bx, by + 8, 15, horned ? 9.5f : 8.0f, ely);
  p.ell(bx - 3, by - 4 + 8, 8, 2.2f, shade(ely, 1.35f));            // shine
  for (int x = 12; x < 39; x++) p.dot(x, by + 8 + (horned ? 6 : 5), shade(ely, 0.6f));  // wing edge
  if (s.shape == SH_LONG) {  // Hercules: sparse black spots on olive-yellow
    static const float spots[][3] = {{14, 27, 1.0f}, {19, 24, 1.2f}, {24, 29, 1.3f}, {29, 25, 1.0f},
                                     {33, 30, 1.1f}, {20, 31, 0.9f}, {36, 25, 0.8f}, {28, 32, 0.8f},
                                     {16, 31, 0.7f}};
    uint16_t spot = st == SPR_DEAD ? rgb565(0x30, 0x30, 0x30) : rgb565(0x14, 0x10, 0x0c);
    for (auto &sp : spots) p.ell(sp[0], sp[1], sp[2], sp[2] * 0.9f, spot);
  }
  float px_ = 41, py = horned ? 19 : 21;
  p.ell(px_, py + 8, horned ? 6.5f : 5.5f, horned ? 6.5f : 5.0f, body);  // pronotum
  p.ell(px_ - 1, py - 3 + 8, 2.5f, 1.3f, shade(body, 1.4f));
  float hx = 48, hy = 23;
  p.ell(hx, hy + 8, horned ? 3.8f : 4.8f, horned ? 3.2f : 3.6f, body);  // head
  // near legs
  p.stroke(20, 27 + 8, 16, 32 - w + 8, 0.8f, leg);
  p.stroke(16, 32 - w + 8, 12, 37 + 8, 0.7f, leg);
  p.stroke(30, 28 + 8, 30, 33 + w + 8, 0.8f, leg);
  p.stroke(30, 33 + w + 8, 27, 37 + 8, 0.7f, leg);
  p.stroke(40, 25 + 8, 45, 31 + w + 8, 0.8f, leg);
  p.stroke(45, 31 + w + 8, 49, 37 + 8, 0.7f, leg);
  // horns / jaws, pointing right
  switch (s.shape) {
    case SH_FORK:
      p.stroke(50, 21 + 8, 55, 14 + 8, 1.4f, horn);
      p.stroke(55, 14 + 8, 57, 7 + 8, 1.1f, horn);
      p.stroke(57, 7 + 8, 55, 3 + 8, 0.8f, horn);
      p.stroke(57, 7 + 8, 61, 4 + 8, 0.8f, horn);
      p.stroke(44, 14 + 8, 47, 11 + 8, 0.8f, horn);
      break;
    case SH_TWIN:
      p.stroke(44, 14 + 8, 52, 9 + 8, 1.3f, horn);
      p.stroke(52, 9 + 8, 60, 7 + 8, 1.0f, horn);
      p.stroke(60, 7 + 8, 62, 10 + 8, 0.7f, horn);
      p.stroke(51, 22 + 8, 56, 17 + 8, 0.9f, horn);
      break;
    case SH_THREE:
      p.stroke(43, 13 + 8, 50, 7 + 8, 1.3f, horn);
      p.stroke(50, 7 + 8, 58, 5 + 8, 1.0f, horn);
      p.stroke(58, 5 + 8, 60, 8 + 8, 0.7f, horn);
      p.stroke(51, 21 + 8, 56, 14 + 8, 1.2f, horn);
      p.stroke(56, 14 + 8, 58, 9 + 8, 0.9f, horn);
      break;
    case SH_LONG:
      // the thoracic horn is about as long as the whole body
      p.stroke(44, 22, 60, 15, 1.6f, horn);
      p.stroke(60, 15, 80, 15, 1.3f, horn);
      p.stroke(80, 15, 92, 19, 1.0f, horn);
      p.stroke(92, 19, 93, 23, 0.7f, horn);
      p.stroke(51, 31, 64, 27, 1.2f, horn);
      p.stroke(64, 27, 74, 22, 0.9f, horn);
      for (int x = 52; x < 88; x += 3) p.dot(x, 18, rgb565(0xc8, 0xa0, 0x60));  // hairy underside
      break;
    case SH_TRIDENT:
      // lower (head) horn: longest, sweeping forward and up, longer than the body
      p.stroke(51, 31, 66, 26, 1.3f, horn);
      p.stroke(66, 26, 82, 18, 1.1f, horn);
      p.stroke(82, 18, 94, 8, 0.9f, horn);
      p.stroke(94, 8, 96, 4, 0.7f, horn);
      // upper (thoracic) horn: shorter, curving down over the lower one
      p.stroke(44, 21, 58, 15, 1.4f, horn);
      p.stroke(58, 15, 70, 15, 1.0f, horn);
      p.stroke(70, 15, 74, 19, 0.7f, horn);
      p.stroke(46, 20, 50, 13, 0.8f, horn);  // side spike
      break;
    case SH_GIRAFFE:
      p.stroke(52, 31, 72, 28, 1.1f, horn);  // jaws almost as long as the body
      p.stroke(72, 28, 74, 32, 0.8f, horn);
      p.dot(64, 30, horn);
      break;
    case SH_BULL:
      p.stroke(52, 22 + 8, 57, 19 + 8, 1.7f, horn);
      p.stroke(57, 19 + 8, 59, 23 + 8, 1.3f, horn);
      break;
    case SH_SAW:
      p.stroke(52, 30, 60, 25, 1.2f, horn);
      p.stroke(60, 25, 65, 30, 1.0f, horn);
      p.dot(55, 22 + 8, horn);
      p.dot(57, 21 + 8, horn);
      break;
    case SH_ANTLER:
      p.stroke(52, 22 + 8, 58, 17 + 8, 1.1f, horn);
      p.stroke(58, 17 + 8, 62, 20 + 8, 0.9f, horn);
      p.stroke(56, 19 + 8, 58, 23 + 8, 0.8f, horn);
      break;
  }
  if (species == 8) p.ell(40, 18 + 8, 1.6f, 1.6f, rgb565(0xc4, 0x90, 0x2e));
  p.dot((int)hx + 1, (int)hy - 1 + 8, st == SPR_DEAD ? rgb565(0x60, 0x60, 0x60) : rgb565(0xff, 0xe0, 0x66));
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

float topScale(uint8_t species, uint8_t mm) {
  if (!mm) mm = (SPECIES[species].mmMin + SPECIES[species].mmMax) / 2;
  return mm * (measured(3, false) / REF_MM) / measured(species, false);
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

// Top-down sprites are anchored at the body centre (grid 24, 40).
static void blitTop(Gfx &g, const Px &p, int cx, int cy, int scale, bool flipY) {
  int ay = flipY ? SPR_H - 1 - 40 : 40;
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
