// Minimal drawing layer. The device backs it with a LovyanGFX sprite; the
// desktop test build backs it with a plain pixel buffer so screenshots match.
#pragma once
#include <stdint.h>

namespace bb {

constexpr int SCREEN = 240;
constexpr int CENTER = SCREEN / 2;

enum Align : uint8_t { LEFT, MIDDLE, RIGHT };

class Gfx {
 public:
  virtual ~Gfx() {}
  virtual void fillRect(int x, int y, int w, int h, uint16_t c) = 0;

  void pixel(int x, int y, uint16_t c) { fillRect(x, y, 1, 1, c); }
  void fill(uint16_t c) { fillRect(0, 0, SCREEN, SCREEN, c); }
  void hline(int x, int y, int w, uint16_t c) { fillRect(x, y, w, 1, c); }
  void fillCircle(int cx, int cy, int r, uint16_t c);
  void ring(int cx, int cy, int r, int thick, uint16_t c);
  void fillEllipse(int cx, int cy, int rx, int ry, uint16_t c);
  // Arc from angle a0 to a1 in degrees (0 = top, clockwise).
  void arc(int cx, int cy, int r, int thick, float a0, float a1, uint16_t c);
  void line(int x0, int y0, int x1, int y1, int thick, uint16_t c);
  void roundRect(int x, int y, int w, int h, int r, uint16_t c);
  // 5x7 pixel font, scaled. Returns text width.
  int text(int x, int y, const char *s, uint16_t c, int scale = 2, Align a = LEFT);
  static int textWidth(const char *s, int scale) ;
  void bar(int x, int y, int w, int h, float v, uint16_t fg, uint16_t bg);
};

// Small off-screen pixel grid used to build sprites before scaling them up.
struct Px {
  static constexpr uint16_t CLEAR = 0xF81F;
  int w, h;
  uint16_t *d;
  // Optional scaling of everything drawn with ell/stroke/dot around (ox, oy),
  // used to draw each beetle at its real relative size.
  float ox = 0, oy = 0, k = 1;
  Px(int w_, int h_, uint16_t *buf) : w(w_), h(h_), d(buf) { clear(); }
  void xform(float x, float y, float kk) { ox = x; oy = y; k = kk; }
  float tx(float x) const { return ox + (x - ox) * k; }
  float ty(float y) const { return oy + (y - oy) * k; }
  void dot(float x, float y, uint16_t c) { set((int)(tx(x) + 0.5f), (int)(ty(y) + 0.5f), c); }
  // Bounding box of drawn pixels. Returns false if empty.
  bool bbox(int &x0, int &y0, int &x1, int &y1) const;
  void clear() { for (int i = 0; i < w * h; i++) d[i] = CLEAR; }
  void set(int x, int y, uint16_t c) { if (x >= 0 && y >= 0 && x < w && y < h) d[y * w + x] = c; }
  uint16_t get(int x, int y) const { return (x >= 0 && y >= 0 && x < w && y < h) ? d[y * w + x] : CLEAR; }
  void ell(float cx, float cy, float rx, float ry, uint16_t c);
  void stroke(float x0, float y0, float x1, float y1, float r, uint16_t c);
  void outline(uint16_t c);
  void blit(Gfx &g, int x, int y, int scale, bool flipY = false) const;
};

uint16_t shade(uint16_t c, float k);      // k<1 darker, k>1 lighter
uint16_t mix565(uint16_t a, uint16_t b, float t);
uint16_t grey565(uint16_t c);

// Common colours
constexpr uint16_t C_BLACK = 0x0000, C_WHITE = 0xFFFF;
constexpr uint16_t C_BG = 0x10A2;        // deep night blue-green
constexpr uint16_t C_SOIL = 0x6223;      // dark soil
constexpr uint16_t C_SOIL2 = 0x8B46;
constexpr uint16_t C_TEXT = 0xF79E;      // warm white
constexpr uint16_t C_DIM = 0x8C51;
constexpr uint16_t C_GOLD = 0xFDA4;
constexpr uint16_t C_RED = 0xEAC7;
constexpr uint16_t C_GREEN = 0x8E0A;
constexpr uint16_t C_BLUE = 0x4D9D;
constexpr uint16_t C_PANEL = 0x2945;
// Light leaf green behind beetles so dark species stay visible.
constexpr uint16_t C_LEAF = ((0xB8 & 0xF8) << 8) | ((0xE0 & 0xFC) << 3) | (0x9C >> 3);
constexpr uint16_t C_LEAF2 = ((0x9C & 0xF8) << 8) | ((0xCC & 0xFC) << 3) | (0x80 >> 3);
constexpr uint16_t C_INK = ((0x24 & 0xF8) << 8) | ((0x3A & 0xFC) << 3) | (0x1C >> 3);  // text on leaf

}  // namespace bb
