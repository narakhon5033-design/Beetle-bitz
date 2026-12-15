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

// Quadratic curve with a radius that tapers from r0 to r1: horns and jaws.
static void curve(Px &p, float x0, float y0, float cx, float cy, float x1, float y1, float r0, float r1,
                  uint16_t c) {
  const int N = 24;
  float px = x0, py = y0;
  for (int i = 1; i <= N; i++) {
    float t = (float)i / N, u = 1 - t;
    float x = u * u * x0 + 2 * u * t * cx + t * t * x1;
    float y = u * u * y0 + 2 * u * t * cy + t * t * y1;
    p.stroke(px, py, x, y, r0 + (r1 - r0) * t, c);
    px = x;
    py = y;
  }
}

// Side views, facing right, feet at y ~ 45. Each species is drawn from its
// real profile: the shape of the horns or jaws is what makes it recognisable.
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
  const bool rhino = s.horn;
  const int w = legPhase & 1;
  uint16_t leg = shade(body, 1.25f), legFar = shade(body, 0.85f);
  uint16_t hornFar = shade(horn, 0.7f), hornHi = shade(horn, 1.5f);

  // --- far-side legs
  if (rhino) {
    curve(p, 22, 34, 16, 36, 13, 39 + w, 0.8f, 0.6f, legFar);
    p.stroke(13, 39 + w, 9, 45, 0.6f, legFar);
    curve(p, 37, 34, 42, 36, 45, 40, 0.8f, 0.6f, legFar);
    p.stroke(45, 40, 49, 45 - w, 0.6f, legFar);
  } else {
    curve(p, 22, 34, 15, 35, 11, 39 + w, 0.6f, 0.5f, legFar);
    p.stroke(11, 39 + w, 6, 45, 0.5f, legFar);
    curve(p, 37, 34, 44, 35, 48, 39, 0.6f, 0.5f, legFar);
    p.stroke(48, 39, 53, 45 - w, 0.5f, legFar);
  }

  // --- body
  float hx, hy;  // head centre
  if (rhino) {
    p.ell(25, 30, 15, 9.5f, ely);                         // domed wing covers
    p.ell(21, 25, 8, 2.2f, shade(ely, 1.35f));            // shine
    for (int x = 11; x < 39; x++) p.dot(x, 36 + (x - 25) * (x - 25) / 120.0f, shade(ely, 0.6f));
    p.ell(41, 27, 6.8f, 7, body);                          // pronotum
    p.ell(40, 23.5f, 2.6f, 1.4f, shade(body, 1.5f));
    hx = 48; hy = 31;
    p.ell(hx, hy, 3.8f, 3.2f, body);
  } else {
    p.ell(24, 31, 15.5f, 7, ely);                          // flatter stag body
    p.ell(20, 27, 8, 1.6f, shade(ely, 1.35f));
    for (int x = 10; x < 39; x++) p.dot(x, 36, shade(ely, 0.6f));
    p.ell(40, 30, 5.6f, 4.8f, body);
    p.ell(39, 27.5f, 2.2f, 1.1f, shade(body, 1.5f));
    hx = 47; hy = 31;
    p.ell(hx, hy, s.shape == SH_BULL ? 5.6f : 5.0f, s.shape == SH_BULL ? 4.0f : 3.6f, body);  // big stag head
  }

  // --- horns / jaws
  switch (s.shape) {
    case SH_FORK:  // Japanese rhino: tall head horn, forked twice at the tip; small forked chest horn
      curve(p, 49, 29, 56, 27, 57, 15, 1.9f, 1.1f, horn);
      curve(p, 57, 15, 57, 11, 53, 8, 1.0f, 0.6f, horn);
      curve(p, 57, 15, 59, 11, 63, 10, 1.0f, 0.6f, horn);
      p.stroke(53, 8, 51, 7, 0.5f, horn);
      p.stroke(63, 10, 65, 8, 0.5f, horn);
      curve(p, 44, 22, 47, 20, 49, 21, 0.9f, 0.5f, horn);
      p.stroke(49, 21, 50, 19, 0.5f, horn);
      p.stroke(53, 26, 55, 18, 0.5f, hornHi);
      break;
    case SH_TWIN:  // Thai kwang: upper and lower horns meet like a pincer, both forked
      curve(p, 43, 22, 55, 16, 61, 23, 1.5f, 0.8f, horn);   // chest horn, arcing forward and down
      p.stroke(61, 23, 63, 22, 0.5f, horn);
      p.stroke(61, 23, 61, 25, 0.5f, horn);
      curve(p, 50, 30, 58, 30, 60, 25, 1.4f, 0.7f, horn);   // head horn, curving up
      p.stroke(60, 25, 62, 25, 0.5f, horn);
      p.stroke(47, 19, 53, 17, 0.5f, hornHi);
      break;
    case SH_THREE:  // Caucasus: two long chest horns sweeping forward and down, head horn with a tooth
      curve(p, 43, 22, 60, 10, 71, 28, 1.6f, 0.6f, hornFar);  // far chest horn
      curve(p, 42, 22, 58, 12, 68, 29, 1.7f, 0.6f, horn);     // near chest horn
      curve(p, 50, 29, 61, 29, 62, 16, 1.6f, 0.7f, horn);     // head horn
      curve(p, 57, 27, 58, 24, 60, 23, 0.8f, 0.5f, horn);     // tooth on the head horn
      p.stroke(46, 18, 56, 14, 0.5f, hornHi);
      break;
    case SH_LONG:  // Hercules: chest horn as long as the body, head horn curving up beneath it
      curve(p, 43, 22, 64, 12, 92, 18, 1.8f, 0.9f, horn);
      curve(p, 92, 18, 95, 20, 94, 24, 0.9f, 0.6f, horn);
      for (int x = 54; x < 88; x += 2) p.dot(x, 18 + (x - 70) * (x - 70) / 300.0f, rgb565(0xc8, 0x8a, 0x4a));
      curve(p, 50, 30, 66, 30, 76, 21, 1.4f, 0.8f, horn);
      for (int x = 58; x < 72; x += 4) p.stroke(x, 28 - (x - 58) / 3.0f, x + 1, 26 - (x - 58) / 3.0f, 0.5f, horn);
      p.stroke(48, 18, 62, 14, 0.5f, hornHi);
      break;
    case SH_TRIDENT:  // Neptune: lower head horn longest and longer than the body
      curve(p, 50, 30, 76, 28, 96, 5, 1.6f, 0.6f, horn);
      curve(p, 43, 22, 60, 13, 74, 19, 1.5f, 0.7f, horn);
      curve(p, 45, 21, 47, 15, 51, 13, 0.9f, 0.5f, horn);  // short side spike
      p.stroke(48, 18, 60, 15, 0.5f, hornHi);
      break;
    case SH_GIRAFFE:  // Giraffe stag: very long, slender, nearly straight jaws with small teeth
      curve(p, 51, 30, 64, 29, 77, 32, 1.0f, 0.7f, hornFar);
      curve(p, 51, 31, 65, 31, 79, 34, 1.2f, 0.8f, horn);
      curve(p, 79, 34, 81, 33, 80, 30, 0.8f, 0.5f, horn);
      for (int x = 58; x < 75; x += 5) p.stroke(x, 31, x + 1, 29.5f, 0.5f, horn);
      p.stroke(55, 30, 70, 30.5f, 0.4f, hornHi);
      break;
    case SH_BULL:  // Black bull (Dorcus): broad head, short thick curved jaws with an inner tooth
      curve(p, 51, 31, 57, 26, 61, 30, 2.0f, 1.0f, horn);
      curve(p, 61, 30, 62, 32, 60, 33, 1.0f, 0.6f, horn);
      curve(p, 55, 29, 56, 31, 55, 34, 0.9f, 0.5f, horn);  // inner tooth
      break;
    case SH_SAW:  // Saw stag: long jaws curving down with a saw-tooth inner edge
      curve(p, 51, 30, 61, 22, 68, 33, 1.3f, 0.7f, horn);
      for (int i = 0; i < 4; i++) {
        float t = 0.35f + i * 0.15f, u = 1 - t;
        float x = u * u * 51 + 2 * u * t * 61 + t * t * 68, y = u * u * 30 + 2 * u * t * 22 + t * t * 33;
        p.stroke(x, y + 1, x - 0.5f, y + 2.5f, 0.5f, horn);
      }
      p.stroke(54, 27, 60, 25, 0.4f, hornHi);
      break;
    case SH_ANTLER:  // Sambar (Odontolabis): curved jaws with a branch, gold-edged wing covers
      curve(p, 51, 30, 60, 23, 66, 29, 1.3f, 0.7f, horn);
      curve(p, 58, 26, 60, 29, 59, 32, 0.8f, 0.5f, horn);
      p.stroke(66, 29, 66, 31, 0.5f, horn);
      break;
  }
  if (s.shape == SH_ANTLER) {  // golden band along the wing covers
    uint16_t gold = st == SPR_DEAD ? grey565(rgb565(0xc4, 0x90, 0x2e)) : rgb565(0xc4, 0x90, 0x2e);
    for (int x = 12; x < 38; x++) p.stroke(x, 33.5f, x + 1, 33.5f, 1.0f, gold);
  }
  if (s.shape == SH_LONG) {  // Hercules: sparse black spots on olive-yellow
    static const float spots[][3] = {{14, 27, 1.0f}, {19, 24, 1.2f}, {24, 29, 1.3f}, {29, 25, 1.0f},
                                     {33, 30, 1.1f}, {20, 31, 0.9f}, {36, 25, 0.8f}, {28, 32, 0.8f},
                                     {16, 31, 0.7f}};
    uint16_t spot = st == SPR_DEAD ? rgb565(0x30, 0x30, 0x30) : rgb565(0x14, 0x10, 0x0c);
    for (auto &sp : spots) p.ell(sp[0], sp[1], sp[2], sp[2] * 0.9f, spot);
  }

  // --- near-side legs (rhinos: stout, spiny front legs; stags: long and slim)
  float lr = rhino ? 0.9f : 0.7f;
  curve(p, 20, 35, 16, 37, 14, 40 - w, lr, lr * 0.8f, leg);
  p.stroke(14, 40 - w, 11, 45, lr * 0.7f, leg);
  curve(p, 30, 36, 31, 38, 31, 41 + w, lr, lr * 0.8f, leg);
  p.stroke(31, 41 + w, 28, 45, lr * 0.7f, leg);
  curve(p, 40, 32, 45, 35, 47, 39 + w, lr, lr * 0.8f, leg);
  p.stroke(47, 39 + w, rhino ? 51.0f : 54.0f, 45, lr * 0.7f, leg);
  if (rhino) {
    p.dot(46, 37, leg);  // tibia spines
    p.dot(48, 41, leg);
  }
  if (s.shape == SH_ANTLER) p.ell(40, 26, 1.6f, 1.4f, rgb565(0xc4, 0x90, 0x2e));
  p.dot(hx + 1.5f, hy - 1, st == SPR_DEAD ? rgb565(0x60, 0x60, 0x60) : rgb565(0xff, 0xe0, 0x66));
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
