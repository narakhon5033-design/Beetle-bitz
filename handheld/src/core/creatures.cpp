#include "creatures.h"
#include <math.h>
#include <string.h>
#include "sprites.h"

namespace bb {

const char *const CREATURE_NAME[CREATURES] = {"CENTIPEDE", "SCORPION", "TARANTULA", "ASSASSIN BUG", "BOMBARDIER",
                                                  "GIANT HORNET"};
const char *const CREATURE_NAME_TH[CREATURES] = {"ตะขาบยักษ์", "แมงป่องช้าง", "บึ้งสีน้ำเงิน", "มวนเพชฌฆาต", "ด้วงตด", "ต่อหัวเสือ"};
const char *const CREATURE_SKILL[CREATURES] = {"VENOM CLAW", "TAIL STING", "FANG BITE", "STAB BEAK", "HOT BLAST", "TWIN STING"};
// bleed (saw stag), stun (black bull), drain (Neptune), pierce (giraffe), hit all (Caucasus),
// hits twice (twin-horned rhino)
const uint8_t CREATURE_BASE[CREATURES] = {7, 6, 4, 5, 2, 1};
const uint8_t CREATURE_MM[CREATURES] = {235, 190, 175, 170, 165, 180};

static uint16_t hx(uint32_t v) { return rgb565((v >> 16) & 255, (v >> 8) & 255, v & 255); }

static void tube2(Model3D &m, V3 a, V3 b, float r0, float r1, uint16_t c, bool mirror) {
  V3 p[2] = {a, b};
  m.tube(p, 2, r0, r1, c, mirror);
}
static void tube3(Model3D &m, V3 a, V3 b, V3 d, float r0, float r1, uint16_t c, bool mirror) {
  V3 p[3] = {a, b, d};
  m.tube(p, 3, r0, r1, c, mirror);
}

void buildCreature(Model3D &m, uint8_t kind, int frame) {
  float w = frame ? 1 : 0;
  switch (kind % CREATURES) {
    case 0: {  // giant centipede (Scolopendra): red-brown plates, orange legs
      const uint16_t plate = hx(0x7a2a14), plate2 = hx(0x5a1e0e), leg = hx(0xe8962c), head = hx(0xb83a1a);
      for (int i = 0; i < 18; i++) {
        float x = 14 - i * 3.1f, y = sinf(i * 0.7f + w * 1.2f) * 1.6f;
        m.blob({x, y, 0}, {2.0f, 3.4f, 1.6f}, i & 1 ? plate2 : plate, true);
        float s = (i + frame) & 1 ? 0.8f : -0.8f;
        tube3(m, {x, y + 2.6f, -0.3f}, {x + s, y + 7, -1}, {x + s * 0.5f, y + 8.5f, -4}, 0.55f, 0.35f, leg, false);
        tube3(m, {x, y - 2.6f, -0.3f}, {x - s, y - 7, -1}, {x - s * 0.5f, y - 8.5f, -4}, 0.55f, 0.35f, leg, false);
      }
      tube3(m, {-41, 2, 0}, {-47, 5, 0}, {-52, 6, -1}, 0.8f, 0.4f, leg, true);  // the long last legs
      m.blob({17.5f, 0, 0.3f}, {3, 3.3f, 1.7f}, head, true);
      tube3(m, {19, 1.2f, 1}, {25, 3.5f, 3}, {30, 6, 2}, 0.5f, 0.25f, head, true);  // antennae
      tube3(m, {17, 2, -1}, {20, 2.6f, -1.6f}, {21.5f, 0.8f, -1.8f}, 0.9f, 0.35f, hx(0x1a1010), true);  // venom claws
      break;
    }
    case 1: {  // giant forest scorpion (Heterometrus): blue-black, big claws, raised tail
      const uint16_t body = hx(0x1c1e28), claw = hx(0x2a2c3a), sting = hx(0x9a3018);
      m.blob({2, 0, 3}, {6, 5, 2.6f}, body, true);
      for (int i = 0; i < 5; i++) m.blob({-4 - i * 3.2f, 0, 3}, {2.6f, 5.4f - i * 0.2f, 2.3f}, body, true);
      float sw = w * 1.5f;
      V3 t[7] = {{-19, 0, 3}, {-23, 0, 7}, {-24, 0, 12}, {-22, 0, 16.5f}, {-17 + sw, 0, 19}, {-12 + sw, 0, 19.5f},
                 {-9 + sw, 0, 18}};
      m.tube(t, 7, 2.2f, 1.7f, body, false);
      m.blob({-8 + sw, 0, 17.5f}, {2.2f, 1.8f, 1.8f}, claw, true);
      tube2(m, {-7 + sw, 0, 17}, {-5 + sw, 0, 14.5f}, 0.8f, 0.2f, sting, false);
      tube3(m, {6, 4, 2.5f}, {11, 9, 3.5f}, {15, 9.5f, 3.5f}, 1.4f, 1.6f, claw, true);  // arms
      m.blob({19.5f, 9, 3.5f}, {4.8f, 3, 2.4f}, claw, true);
      m.blob({19.5f, -9, 3.5f}, {4.8f, 3, 2.4f}, claw, true);
      for (int s = -1; s <= 1; s += 2) {
        float open = w * 0.8f;
        tube2(m, {23, s * 8.2f, 3.8f}, {27.5f, s * (6.2f - open), 3.8f}, 1.1f, 0.4f, claw, false);
        tube2(m, {23, s * 9.6f, 3}, {27, s * (8.2f + open), 2.6f}, 1.0f, 0.4f, claw, false);
      }
      for (int i = 0; i < 4; i++) {
        float x = 3 - i * 3.2f, f = (i + frame) & 1 ? 1 : -1;
        tube3(m, {x, 4, 1.5f}, {x + 1 - i, 10, 4}, {x + 2 - i * 1.5f + f, 13, -4}, 0.8f, 0.45f, claw, true);
      }
      break;
    }
    case 2: {  // cobalt blue tarantula (Thai earth tiger): hairy, blue legs, big fangs
      const uint16_t body = hx(0x22222c), abd = hx(0x2e2a26), leg = hx(0x2c3c86), fang = hx(0x0e0e10);
      m.blob({3, 0, 4}, {6.5f, 5.8f, 3}, body, true);
      m.blob({-9, 0, 5.5f}, {8.5f, 7.5f, 6.5f}, abd, true);
      m.blob({9.5f, 1.6f, 3.2f}, {2.2f, 1.6f, 2}, body, true);
      m.blob({9.5f, -1.6f, 3.2f}, {2.2f, 1.6f, 2}, body, true);
      tube2(m, {11, 1.6f, 2.5f}, {12, 1.2f, 0}, 0.7f, 0.2f, fang, true);
      m.blob({6, 0, 7}, {1.2f, 1.8f, 0.8f}, hx(0x0a0a0a), false);  // eye mound
      for (int i = 0; i < 4; i++) {
        float bx = 6 - i * 2.4f, dir = 1.6f - i * 1.1f, f = (i + frame) & 1 ? 1 : -1;
        tube3(m, {bx, 4.5f, 3.5f}, {bx + dir * 5, 11, 9}, {bx + dir * 9 + f, 15.5f, -5}, 1.4f, 0.9f, leg, true);
      }
      tube3(m, {8, 3, 3}, {13, 5, 4}, {16, 4.5f, 0}, 1.0f, 0.8f, body, true);  // pedipalps
      break;
    }
    case 3: {  // assassin bug (Sycanus): slim, black and red, curved beak, long legs
      const uint16_t blk = hx(0x161212), red = hx(0xc8301c);
      m.blob({-8, 0, 3.5f}, {12, 7.5f, 1.4f}, red, false);  // the red edge of the belly
      m.blob({-8, 0, 4.5f}, {12, 6, 2.4f}, blk, true);
      m.blob({4, 0, 5}, {4.5f, 4.5f, 3}, red, true);
      m.blob({9, 0, 5}, {2.5f, 1.6f, 1.6f}, blk, true);
      m.blob({13, 0, 4.5f}, {3.5f, 1.8f, 1.8f}, blk, true);
      m.blob({14, 1.6f, 5}, {1, 1, 1}, red, false);
      m.blob({14, -1.6f, 5}, {1, 1, 1}, red, false);
      tube3(m, {16, 0, 3.5f}, {17, 0, 1}, {15, 0, -1.2f}, 0.7f, 0.3f, blk, false);  // the stabbing beak
      tube3(m, {16, 1, 5.5f}, {22, 3, 10}, {29, 5, 9}, 0.35f, 0.25f, blk, true);  // antennae
      for (int i = 0; i < 3; i++) {
        float bx = 4 - i * 5, f = (i + frame) & 1 ? 1 : -1;
        tube3(m, {bx, 3, 3}, {bx + 3 - i * 4, 11, 7}, {bx + 5 - i * 7 + f, 15, -5}, 0.6f, 0.4f, blk, true);
      }
      break;
    }
    case 5: {  // giant hornet (Vespa mandarinia): orange head, dark thorax, banded abdomen, wings beating
      const uint16_t head = hx(0xe8962a), thx = hx(0x2a1a10), yel = hx(0xf2b41e), band = hx(0x3a2412),
                     wing = hx(0xc8d6de), leg = hx(0xb47a24), blk = hx(0x120c08);
      m.blob({15, 0, 6}, {3.4f, 4.2f, 3.4f}, head, true);
      m.blob({16, 3, 7}, {1.8f, 1.3f, 2.4f}, blk, false);  // big dark eyes
      m.blob({16, -3, 7}, {1.8f, 1.3f, 2.4f}, blk, false);
      tube3(m, {18, 1.5f, 4.5f}, {20.5f, 2, 4}, {21, 0.6f, 3.6f}, 0.8f, 0.4f, blk, true);  // jaws
      tube3(m, {17, 1.4f, 9}, {21, 3.5f, 13}, {26, 5, 12}, 0.45f, 0.3f, blk, true);         // antennae
      m.blob({8, 0, 6.5f}, {5, 4, 4}, thx, true);
      m.blob({3.2f, 0, 6}, {1.3f, 1.1f, 1.1f}, thx, false);  // the thin waist
      for (int i = 0; i < 6; i++) {  // abdomen: yellow and brown bands, tapering to the sting
        float x = -1.5f - i * 3.1f, r = 5.2f - i * 0.55f - (i == 0 ? 1.2f : 0);
        m.blob({x, 0, 5.6f - i * 0.25f}, {2.4f, r, r * 0.9f}, i & 1 ? band : yel, true);
      }
      tube2(m, {-18.5f, 0, 4.4f}, {-22.5f, 0, 3.6f}, 0.7f, 0.15f, blk, false);  // the sting
      float up = frame ? 4.5f : -1.0f;  // wing beat
      tube3(m, {8, 3, 9}, {0, 9, 10 + up}, {-12, 11, 9.5f + up}, 1.0f, 2.6f, wing, true);
      tube3(m, {6, 3, 9}, {-2, 7, 9.5f + up * 0.6f}, {-10, 8, 9 + up * 0.6f}, 0.8f, 1.8f, wing, true);
      for (int i = 0; i < 3; i++) {
        float bx = 10 - i * 2.6f, f = (i + frame) & 1 ? 1 : -1;
        tube3(m, {bx, 3, 4}, {bx + 2 - i * 3, 8, 2}, {bx + 3 - i * 5 + f, 10, -4}, 0.7f, 0.45f, leg, true);
      }
      break;
    }
    default: {  // bombardier beetle (Pheropsophus): orange front, black wing covers with yellow bands
      const uint16_t org = hx(0xe08a2a), blk = hx(0x141414), yel = hx(0xf0c840);
      m.blob({-9, 0, 4}, {12, 7, 3.6f}, blk, true);
      m.blob({-4, 0, 6.2f}, {2.2f, 6.2f, 1.6f}, yel, false);
      m.blob({-14, 0, 5.8f}, {2.2f, 6.6f, 1.6f}, yel, false);
      m.blob({5, 0, 3.6f}, {3.8f, 4.2f, 2.6f}, org, true);
      m.blob({11, 0, 3.2f}, {3.2f, 3.2f, 2.2f}, org, true);
      tube3(m, {14, 1.5f, 3}, {16, 2.5f, 3}, {17, 0.8f, 3}, 0.7f, 0.3f, blk, true);  // jaws
      tube3(m, {13, 2, 4}, {19, 5, 7}, {25, 7, 6}, 0.4f, 0.3f, org, true);  // antennae
      if (frame) m.blob({-23, 0, 5}, {3, 3, 3}, hx(0xf4f0e0), false);  // a puff of hot spray
      for (int i = 0; i < 3; i++) {
        float bx = 5 - i * 5, f = (i + frame) & 1 ? 1 : -1;
        tube3(m, {bx, 3.5f, 2}, {bx + 2 - i * 3, 10, 3}, {bx + 3 - i * 5 + f, 13, -5}, 0.8f, 0.5f, org, true);
      }
      break;
    }
  }
}

static constexpr int CW = 144, CH = 112;  // drawn in the sprites' shared buffer
static float cUnits[CREATURES];

static void renderC(Px &p, uint8_t kind, float k, bool left, int frame) {
  p.clear();
  p.xform(CW / 2.0f, CH * 0.6f, k);
  Model3D::setAngle(left ? 3.14159f : 0, 0.14f);
  Model3D m(p, VIEW_ANGLE, CW / 2.0f, CH * 0.6f);
  buildCreature(m, kind, frame);
  m.render();
  p.outline(rgb565(0x0d, 0x08, 0x06));
}

void drawCreature(Gfx &g, uint8_t kind, uint8_t mm, int tipX, int footY, float zoom, int frame, bool faceLeft,
                  int lift) {
  kind %= CREATURES;
  Px p(CW, CH, spriteScratch());
  int x0, y0, x1, y1;
  if (cUnits[kind] <= 0) {  // model length at scale 1, measured once
    renderC(p, kind, 0.5f, false, 0);
    cUnits[kind] = p.bbox(x0, y0, x1, y1) ? (x1 - x0 + 1) * 2.0f : 60;
  }
  // same pixels per mm as the beetles: a record Hercules is 62 px
  float k = mm * (62.0f / 172.0f) * zoom / cUnits[kind];
  renderC(p, kind, k, faceLeft, frame);
  if (!p.bbox(x0, y0, x1, y1)) return;
  int ox = faceLeft ? tipX - x0 : tipX - x1;
  p.blit(g, ox, footY - y1 - lift, 1);
}

}  // namespace bb
