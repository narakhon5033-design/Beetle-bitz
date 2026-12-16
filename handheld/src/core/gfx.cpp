#include "gfx.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace bb {

// Classic 5x7 font, columns LSB at top, characters 0x20..0x5A.
static const uint8_t FONT[][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x00, 0x07, 0x00, 0x07, 0x00},
    {0x14, 0x7F, 0x14, 0x7F, 0x14}, {0x24, 0x2A, 0x7F, 0x2A, 0x12}, {0x23, 0x13, 0x08, 0x64, 0x62},
    {0x36, 0x49, 0x56, 0x20, 0x50}, {0x00, 0x08, 0x07, 0x03, 0x00}, {0x00, 0x1C, 0x22, 0x41, 0x00},
    {0x00, 0x41, 0x22, 0x1C, 0x00}, {0x2A, 0x1C, 0x7F, 0x1C, 0x2A}, {0x08, 0x08, 0x3E, 0x08, 0x08},
    {0x00, 0x50, 0x30, 0x00, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x00, 0x60, 0x60, 0x00},
    {0x20, 0x10, 0x08, 0x04, 0x02}, {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00},
    {0x72, 0x49, 0x49, 0x49, 0x46}, {0x21, 0x41, 0x49, 0x4D, 0x33}, {0x18, 0x14, 0x12, 0x7F, 0x10},
    {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x31}, {0x41, 0x21, 0x11, 0x09, 0x07},
    {0x36, 0x49, 0x49, 0x49, 0x36}, {0x46, 0x49, 0x49, 0x29, 0x1E}, {0x00, 0x00, 0x14, 0x00, 0x00},
    {0x00, 0x40, 0x34, 0x00, 0x00}, {0x00, 0x08, 0x14, 0x22, 0x41}, {0x14, 0x14, 0x14, 0x14, 0x14},
    {0x00, 0x41, 0x22, 0x14, 0x08}, {0x02, 0x01, 0x59, 0x09, 0x06}, {0x3E, 0x41, 0x5D, 0x59, 0x4E},
    {0x7C, 0x12, 0x11, 0x12, 0x7C}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
    {0x7F, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01},
    {0x3E, 0x41, 0x41, 0x51, 0x73}, {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00},
    {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
    {0x7F, 0x02, 0x1C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
    {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46},
    {0x26, 0x49, 0x49, 0x49, 0x32}, {0x03, 0x01, 0x7F, 0x01, 0x03}, {0x3F, 0x40, 0x40, 0x40, 0x3F},
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 0x08, 0x14, 0x63},
    {0x03, 0x04, 0x78, 0x04, 0x03}, {0x61, 0x59, 0x49, 0x4D, 0x43},
};

void Gfx::fillCircle(int cx, int cy, int r, uint16_t c) { fillEllipse(cx, cy, r, r, c); }

void Gfx::fillEllipse(int cx, int cy, int rx, int ry, uint16_t c) {
  if (rx <= 0 || ry <= 0) return;
  for (int dy = -ry; dy <= ry; dy++) {
    float t = 1.0f - (float)(dy * dy) / (float)(ry * ry);
    int dx = (int)(rx * sqrtf(t < 0 ? 0 : t) + 0.5f);
    fillRect(cx - dx, cy + dy, dx * 2 + 1, 1, c);
  }
}

void Gfx::ring(int cx, int cy, int r, int thick, uint16_t c) { arc(cx, cy, r, thick, 0, 360, c); }

void Gfx::arc(int cx, int cy, int r, int thick, float a0, float a1, uint16_t c) {
  int ri = r - thick;
  for (int y = -r; y <= r; y++)
    for (int x = -r; x <= r; x++) {
      int d2 = x * x + y * y;
      if (d2 > r * r || d2 < ri * ri) continue;
      float a = atan2f((float)x, (float)-y) * 57.29578f;
      if (a < 0) a += 360;
      if (a >= a0 && a <= a1) pixel(cx + x, cy + y, c);
    }
}

void Gfx::line(int x0, int y0, int x1, int y1, int thick, uint16_t c) {
  int n = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0);
  if (n == 0) n = 1;
  for (int i = 0; i <= n; i++) {
    int x = x0 + (x1 - x0) * i / n, y = y0 + (y1 - y0) * i / n;
    fillRect(x - thick / 2, y - thick / 2, thick, thick, c);
  }
}

void Gfx::roundRect(int x, int y, int w, int h, int r, uint16_t c) {
  fillRect(x + r, y, w - 2 * r, h, c);
  fillRect(x, y + r, w, h - 2 * r, c);
  fillCircle(x + r, y + r, r, c);
  fillCircle(x + w - r - 1, y + r, r, c);
  fillCircle(x + r, y + h - r - 1, r, c);
  fillCircle(x + w - r - 1, y + h - r - 1, r, c);
}

int Gfx::textWidth(const char *s, int scale) {
  int n = (int)strlen(s);
  return n ? n * 6 * scale - scale : 0;
}

int Gfx::text(int x, int y, const char *s, uint16_t c, int scale, Align a) {
  int w = textWidth(s, scale);
  if (a == MIDDLE) x -= w / 2;
  else if (a == RIGHT) x -= w;
  for (; *s; s++) {
    char ch = *s;
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    if (ch < 0x20 || ch > 0x5A) ch = '?';
    const uint8_t *g = FONT[ch - 0x20];
    for (int col = 0; col < 5; col++)
      for (int row = 0; row < 7; row++)
        if (g[col] & (1 << row)) fillRect(x + col * scale, y + row * scale, scale, scale, c);
    x += 6 * scale;
  }
  return w;
}

void Gfx::bar(int x, int y, int w, int h, float v, uint16_t fg, uint16_t bg) {
  if (v < 0) v = 0;
  if (v > 1) v = 1;
  fillRect(x, y, w, h, bg);
  fillRect(x, y, (int)(w * v + 0.5f), h, fg);
}

// ---- Px ----
bool Px::bbox(int &x0, int &y0, int &x1, int &y1) const {
  x0 = w; y0 = h; x1 = -1; y1 = -1;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      if (d[y * w + x] != CLEAR) {
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
      }
  return x1 >= 0;
}

void Px::ell(float cx, float cy, float rx, float ry, uint16_t c) {
  cx = tx(cx);
  cy = ty(cy);
  rx *= k;
  ry *= k;
  if (rx < 0.5f) rx = 0.5f;
  if (ry < 0.5f) ry = 0.5f;
  for (int y = (int)(cy - ry - 1); y <= (int)(cy + ry + 1); y++)
    for (int x = (int)(cx - rx - 1); x <= (int)(cx + rx + 1); x++) {
      float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry;
      if (dx * dx + dy * dy <= 1.0f) set(x, y, c);
    }
}

void Px::stroke(float x0, float y0, float x1, float y1, float r, uint16_t c) {
  // transform once here, then draw the dots untransformed
  x0 = tx(x0); y0 = ty(y0); x1 = tx(x1); y1 = ty(y1);
  r *= k;
  if (r < 0.5f) r = 0.5f;
  float sk = k, sox = ox, soy = oy;
  k = 1;
  float len = sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
  int n = (int)(len * 2) + 1;
  for (int i = 0; i <= n; i++) {
    float t = (float)i / n;
    ell(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, r, r, c);
  }
  k = sk; ox = sox; oy = soy;
}

void Px::outline(uint16_t c) {
  static uint8_t mark[128 * 72];
  int n = w * h;
  if (n > (int)sizeof(mark)) return;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      mark[y * w + x] = 0;
      if (get(x, y) != CLEAR) continue;
      if (get(x - 1, y) != CLEAR || get(x + 1, y) != CLEAR || get(x, y - 1) != CLEAR || get(x, y + 1) != CLEAR)
        mark[y * w + x] = 1;
    }
  for (int i = 0; i < n; i++)
    if (mark[i]) d[i] = c;
}

void Px::blit(Gfx &g, int x0, int y0, int s, bool flipY) const {
  for (int y = 0; y < h; y++) {
    int sy = flipY ? h - 1 - y : y;
    int x = 0;
    while (x < w) {
      uint16_t c = d[sy * w + x];
      int run = 1;
      while (x + run < w && d[sy * w + x + run] == c) run++;
      if (c != CLEAR) g.fillRect(x0 + x * s, y0 + y * s, run * s, s, c);
      x += run;
    }
  }
}

uint16_t shade(uint16_t c, float k) {
  int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  if (k <= 1) {
    r = (int)(r * k);
    g = (int)(g * k);
    b = (int)(b * k);
  } else {
    float t = k - 1;
    r = (int)(r + (31 - r) * t);
    g = (int)(g + (63 - g) * t);
    b = (int)(b + (31 - b) * t);
  }
  r = r > 31 ? 31 : r;
  g = g > 63 ? 63 : g;
  b = b > 31 ? 31 : b;
  uint16_t o = (uint16_t)((r << 11) | (g << 5) | b);
  return o == Px::CLEAR ? o ^ 1 : o;
}

uint16_t mix565(uint16_t a, uint16_t b, float t) {
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb_ = b & 31;
  int r = (int)(ar + (br - ar) * t), g = (int)(ag + (bg - ag) * t), bl = (int)(ab + (bb_ - ab) * t);
  uint16_t o = (uint16_t)((r << 11) | (g << 5) | bl);
  return o == Px::CLEAR ? o ^ 1 : o;
}

uint16_t grey565(uint16_t c) {
  int r = ((c >> 11) & 31) * 2, g = (c >> 5) & 63, b = (c & 31) * 2;
  int v = (r * 3 + g * 6 + b) / 10;
  return (uint16_t)(((v / 2) << 11) | (v << 5) | (v / 2));
}

}  // namespace bb
