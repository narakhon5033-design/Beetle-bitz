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

// One big scratch buffer serves the side views and the any-angle 3D view
// (never in use at the same time).
static constexpr int A3_W = 144, A3_H = 112;
static uint16_t a3Buf[A3_W * A3_H];
static uint16_t *const sideBuf = a3Buf;
uint16_t *spriteScratch() { return a3Buf; }
static_assert(SIDE_W * SIDE_H <= A3_W * A3_H, "side view fits the shared buffer");


// Side views, facing right, feet at y ~ 66. Each species is drawn from its
// real profile: the shape of the horns or jaws is what makes it recognisable.
void sideSprite(Px &p, uint8_t species, SpriteState st, int legPhase, float k) {
  p.clear();
  p.xform(28, 66, k);
  Model3D m(p, VIEW_SIDE, 40, 60);
  buildModel(m, species, st == SPR_PUPA, st == SPR_DEAD, legPhase);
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
                  float tilt, int lift, SpriteState st) {
  Px p(SIDE_W, SIDE_H, sideBuf);
  sideSprite(p, species, st, frame, sideScale(species, mm) * zoom);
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

// ---------------------------------------------------------------- grubs
int larvaInstar(float g) { return g < 15 ? 1 : g < 35 ? 2 : 3; }

void larvaSize(uint8_t species, float g, float &len, float &wt, float &rad, float &head) {
  const LarvaInfo &L = GRUB[species];
  // Each instar: length and weight from start to end (fractions of the L3
  // record). Weight climbs faster than length, so a grub fattens through an
  // instar and looks slimmer again right after moulting.
  static const float SEG[3][2] = {{0, 15}, {15, 35}, {35, 100}};
  static const float LEN[3][2] = {{0.18f, 0.28f}, {0.33f, 0.52f}, {0.58f, 1.0f}};
  static const float WT[3][2] = {{0.004f, 0.02f}, {0.03f, 0.14f}, {0.18f, 1.0f}};
  static const float HEAD[3] = {0.32f, 0.56f, 1.0f};
  int i = larvaInstar(g) - 1;
  float u = (g - SEG[i][0]) / (SEG[i][1] - SEG[i][0]);
  u = u < 0 ? 0 : u > 1 ? 1 : u;
  float lf = LEN[i][0] + (LEN[i][1] - LEN[i][0]) * u;
  float wf = WT[i][0] + (WT[i][1] - WT[i][0]) * u;
  len = L.lenMm * lf;
  wt = L.weightG * wf;
  // a grub is about a cylinder: volume = weight / density (1.05 g/cm3)
  float rad3 = sqrtf(L.weightG * 1000.0f / 1.05f / (3.14159f * L.lenMm));
  rad = rad3 * sqrtf(wf / lf);
  head = L.headMm * HEAD[i];
}

static uint16_t larvaBuf[LARVA_W * LARVA_H];
constexpr float LARVA_ARC = 4.6f;  // how far the C curls (radians)

int larvaRadius(uint8_t species, float growth, int scale) {
  float len, wt, rad, head;
  larvaSize(species, growth, len, wt, rad, head);
  float k = LARVA_PX_PER_MM;
  return (int)((len * k / LARVA_ARC + rad * k + 1) * scale);
}

void larvaModel(Px &p, uint8_t species, float growth, SpriteState st, bool mold, int wiggle) {
  p.clear();
  const LarvaInfo &L = GRUB[species];
  float len, wt, radMm, headMm;
  larvaSize(species, growth, len, wt, radMm, headMm);
  const float k = LARVA_PX_PER_MM;
  float arc = LARVA_ARC - (wiggle ? 0.18f : 0);
  float Rc = len * k / LARVA_ARC;           // radius of the C's centre line
  float r = radMm * k, hr = headMm * k / 2;
  if (r < 1.2f) r = 1.2f;
  if (hr < 1.1f) hr = 1.1f;
  const float cx = LARVA_W / 2.0f, cy = LARVA_H / 2.0f + 1;
  uint16_t body = L.body, head = L.head, gut = L.gut;
  if (growth > 92 && st == SPR_OK) body = mix565(body, rgb565(0xf0, 0xd4, 0x8a), (growth - 92) / 16);  // pre-pupa turns yellow
  if (st == SPR_SICK) body = mix565(body, rgb565(0xc8, 0xbe, 0x8c), 0.6f);
  if (st == SPR_DEAD) {
    body = rgb565(0x6a, 0x5a, 0x4a);
    head = rgb565(0x44, 0x37, 0x2f);
    gut = rgb565(0x3a, 0x30, 0x28);
  }
  bool stag = !L.hairy;
  // centre line: tail at the top, curling clockwise down the right side to
  // the head at the lower left, which faces back up into the C
  const float aTail = 1.66f;  // ~95 deg
  const int N = 13;           // 3 thorax + 10 abdomen segments
  float px[N], py[N], pr[N];
  for (int i = 0; i < N; i++) {
    float t = (float)i / (N - 1);  // 0 = tail, 1 = next to the head
    float a = aTail - arc * t;
    px[i] = cx + cosf(a) * Rc;
    py[i] = cy - sinf(a) * Rc;
    // thick rear abdomen, thinner thorax behind the head
    float th = t < 0.55f ? 1.0f : 1.0f - (t - 0.55f) / 0.45f * 0.38f;
    if (t < 0.12f) th *= 0.9f + t / 0.12f * 0.1f;  // rounded tail end
    if (!stag && t > 0.1f && t < 0.45f) th *= 1.05f;
    pr[i] = r * th;
  }
  // body, tail first so the thorax sits in front
  for (int i = 0; i < N; i++) {
    float t = (float)i / (N - 1);
    uint16_t c = body;
    if (t < 0.17f) c = mix565(body, gut, (0.17f - t) / 0.17f * (stag ? 0.45f : 0.7f));  // food in the gut shows through
    p.ell(px[i], py[i], pr[i], pr[i], shade(c, 0.8f));
    p.ell(px[i] - pr[i] * 0.08f, py[i] - pr[i] * 0.1f, pr[i] * 0.86f, pr[i] * 0.86f, c);
    if (pr[i] > 2.5f) p.ell(px[i] - pr[i] * 0.34f, py[i] - pr[i] * 0.36f, pr[i] * 0.28f, pr[i] * 0.22f, shade(c, 1.12f));
  }
  // spiracles (breathing holes) along the side, and bristles on rhino grubs
  const uint16_t spir = stag ? rgb565(0xc8, 0x8a, 0x40) : rgb565(0xa8, 0x5a, 0x20);
  const uint16_t hair = rgb565(0xc0, 0xa4, 0x7c);
  for (int i = 1; i < N - 1; i++) {
    float dx = px[i] - cx, dy = py[i] - cy, d = sqrtf(dx * dx + dy * dy) + 0.01f;
    float ox = dx / d, oy = dy / d;  // outward
    if (i >= 2 && i <= 10 && pr[i] > 2.2f) {
      float sr = pr[i] * 0.13f < 0.6f ? 0.6f : pr[i] * 0.13f;
      p.ell(px[i] + ox * pr[i] * 0.2f, py[i] + oy * pr[i] * 0.2f, sr, sr * 1.3f, spir);
    }
    if (!stag && pr[i] > 3.0f && st != SPR_DEAD) {
      for (int h = 0; h < 1; h++) {
        float a = 0.9f + i * 0.7f;
        p.dot(px[i] + cosf(a) * pr[i] * 0.65f, py[i] - sinf(a) * pr[i] * 0.65f, hair);
      }
    }
  }
  // three pairs of legs on the thorax, pointing into the C
  const uint16_t leg = stag ? rgb565(0xd8, 0xa0, 0x58) : rgb565(0xc0, 0x80, 0x40);
  float legLen = hr * (stag ? 1.7f : 1.4f) + 0.6f;
  for (int j = 0; j < 3; j++) {
    int i = N - 1 - j;
    float dx = cx - px[i], dy = cy - py[i], d = sqrtf(dx * dx + dy * dy) + 0.01f;
    float ix = dx / d, iy = dy / d;  // inward
    float x0 = px[i] + ix * pr[i] * 0.55f, y0 = py[i] + iy * pr[i] * 0.55f;
    float x1 = x0 + ix * legLen * 0.6f, y1 = y0 + iy * legLen * 0.6f;
    float x2 = x1 + ix * legLen * 0.4f + 0.4f * legLen * (j - 1) * 0.3f, y2 = y1 + iy * legLen * 0.4f + legLen * 0.3f;
    float lw = hr * 0.18f < 0.5f ? 0.5f : hr * 0.18f;
    p.stroke(x0, y0, x1, y1, lw, leg);
    p.stroke(x1, y1, x2, y2, lw * 0.8f, shade(leg, 0.8f));
  }
  // head capsule beyond the last segment, facing on round the C
  float aHead = aTail - arc - (hr + pr[N - 1] * 0.4f) / (Rc + 0.01f);
  float hx = cx + cosf(aHead) * Rc, hy = cy - sinf(aHead) * Rc;
  p.ell(hx, hy, hr * 1.02f, hr * 1.1f, shade(head, 0.78f));
  p.ell(hx - hr * 0.12f, hy - hr * 0.14f, hr * 0.85f, hr * 0.92f, head);
  if (hr > 2) p.ell(hx - hr * 0.35f, hy - hr * 0.4f, hr * 0.25f, hr * 0.2f, shade(head, 1.25f));
  // jaws: dark tips pointing ahead along the curl
  float fa = aHead - 1.5708f;  // direction of travel round the C
  float fx = cosf(fa), fy = -sinf(fa);
  p.stroke(hx + fx * hr * 0.7f, hy + fy * hr * 0.7f, hx + fx * hr * 1.35f, hy + fy * hr * 1.35f,
           hr * 0.22f < 0.5f ? 0.5f : hr * 0.22f, rgb565(0x22, 0x14, 0x0c));
  if (mold) {
    uint32_t s = 12345;
    for (int i = 0; i < 60; i++) {
      s = s * 1103515245 + 12345;
      int x = (s >> 8) % LARVA_W, y = (s >> 16) % LARVA_H;
      if (p.get(x, y) != Px::CLEAR) p.set(x, y, (s & 1) ? rgb565(0xa9, 0xd8, 0x6e) : rgb565(0xee, 0xf8, 0xd8));
    }
  }
  p.outline(st == SPR_DEAD ? rgb565(0x22, 0x1a, 0x14) : rgb565(0x5a, 0x3a, 0x22));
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
    {
      Px lp(LARVA_W, LARVA_H, larvaBuf);
      larvaModel(lp, b.species, b.growth, (b.mold || b.mites || b.heat > 70) ? SPR_SICK : SPR_OK, b.mold, frame & 1);
      lp.blit(g, cx - LARVA_W * scale / 2, cy - LARVA_H * scale / 2, scale);
      return;
    }
    case PUPA:
      beetleSprite(p, b.species, true, SPR_OK, 0, topScale(b.species, 0));
      bob = 0;
      break;
    case ADULT:
      beetleSprite(p, b.species, false, SPR_OK, frame, topScale(b.species, b.sizeMm));
      break;
    case DEAD:
      if (b.hp == 0) {  // died before adulthood
        Px lp(LARVA_W, LARVA_H, larvaBuf);
        larvaModel(lp, b.species, b.growth, SPR_DEAD, false, 0);
        lp.blit(g, cx - LARVA_W * scale / 2, cy - LARVA_H * scale / 2, scale);
        return;
      }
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

namespace bb {

void drawBeetle3D(Gfx &g, uint8_t species, uint8_t mm, int cx, int footY, float zoom, float yaw, float pitch,
                  int frame, float flap, int lift, SpriteState st) {
  float k = sideScale(species, mm) * zoom;  // first: measuring uses the same buffer
  Px p(A3_W, A3_H, a3Buf);
  const float OX = A3_W / 2, OY = 72;
  p.xform(OX, OY, k);
  Model3D::setAngle(yaw, pitch);
  Model3D m(p, VIEW_ANGLE, OX, OY);
  setFlight(flap >= 0, flap < 0 ? 0 : flap);
  buildModel(m, species, st == SPR_PUPA, st == SPR_DEAD, frame);
  setFlight(false, 0);
  m.render();
  p.outline(st == SPR_DEAD ? rgb565(0x18, 0x18, 0x18) : rgb565(0x0d, 0x08, 0x06));
  // the ground point under the body middle: model (-8, 0, -6)
  float fy = OY + 6 * cosf(pitch) * k;
  p.blit(g, cx - (int)OX, footY - (int)(fy + 0.5f) - lift, 1);
}
}  // namespace bb
