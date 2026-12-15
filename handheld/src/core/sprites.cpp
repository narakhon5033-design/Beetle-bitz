#include "sprites.h"
#include <math.h>

namespace bb {

static uint16_t sprBuf[SPR_W * SPR_H];

// Original pixel art drawn from shapes, so no image files are needed.
void beetleSprite(Px &p, uint8_t species, bool pupa, SpriteState st, int legPhase) {
  p.clear();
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
  const float cx = 24, by = 36;  // abdomen centre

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
  for (int y = (int)(by - ey + 2); y < (int)(by + ey - 1); y++) p.set((int)cx, y, shade(ely, 0.55f));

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
      p.stroke(cx, pry - 2, cx, 1, 1.5f, horn);
      p.stroke(cx - 1.5f, 6, cx + 1.5f, 6, 0.6f, rgb565(0xc8, 0xa0, 0x60));
      p.stroke(cx - 2, hy - 2, cx - 2, hy - 12, 1.0f, horn);
      break;
    case SH_TRIDENT:  // Neptune: long centre horn and two short side spikes
      p.stroke(cx, pry - 2, cx, 2, 1.4f, horn);
      p.stroke(cx - 4, pry - 2, cx - 7, hy - 8, 1.0f, horn);
      p.stroke(cx + 4, pry - 2, cx + 7, hy - 8, 1.0f, horn);
      break;
    case SH_GIRAFFE:  // very long, nearly straight jaws
      p.stroke(cx - 3, hy - 1, cx - 7, 4, 1.1f, horn);
      p.stroke(cx + 3, hy - 1, cx + 7, 4, 1.1f, horn);
      p.stroke(cx - 7, 4, cx - 4, 1, 0.8f, horn);
      p.stroke(cx + 7, 4, cx + 4, 1, 0.8f, horn);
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
        p.set((int)cx - 5 + i, (int)hy - 6 - i * 2, horn);
        p.set((int)cx + 5 - i, (int)hy - 6 - i * 2, horn);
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
    p.set((int)(cx - (s.horn ? 3 : 4)), (int)hy, eye);
    p.set((int)(cx + (s.horn ? 3 : 4)), (int)hy, eye);
  }
  p.outline(st == SPR_DEAD ? rgb565(0x18, 0x18, 0x18) : rgb565(0x0d, 0x08, 0x06));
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

void drawSpecies(Gfx &g, uint8_t species, int cx, int cy, int scale, int frame, bool dead, bool flipY) {
  Px p(SPR_W, SPR_H, sprBuf);
  beetleSprite(p, species, false, dead ? SPR_DEAD : SPR_OK, frame);
  p.blit(g, cx - SPR_W * scale / 2, cy - SPR_H * scale / 2, scale, flipY);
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
      beetleSprite(p, b.species, true, SPR_OK, 0);
      bob = 0;
      break;
    case ADULT:
      beetleSprite(p, b.species, false, SPR_OK, frame);
      break;
    case DEAD:
      if (b.hp == 0) larvaSprite(p, SPR_DEAD, false, 0);  // died before adulthood
      else beetleSprite(p, b.species, false, SPR_DEAD, 0);
      bob = 0;
      break;
    default:
      return;
  }
  p.blit(g, cx - SPR_W * scale / 2, cy - SPR_H * scale / 2 + bob, scale);
}

}  // namespace bb
