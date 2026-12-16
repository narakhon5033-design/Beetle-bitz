// Tiny 3D beetle model: ellipsoids and tapered tubes, projected
// orthographically to the side, top or front view with simple depth sorting.
// One model feeds every view, so the horns line up from every angle.
#pragma once
#include "gfx.h"

namespace bb {

enum View : uint8_t { VIEW_SIDE, VIEW_TOP, VIEW_FRONT, VIEW_ANGLE };

struct V3 {
  float x, y, z;  // x forward (to the head), y to the beetle's left, z up
};

class Model3D {
 public:
  Model3D(Px &p, View v, float ax, float ay) : p(p), v(v), ax(ax), ay(ay) {}
  // Queue shapes, then call render().
  void blob(V3 c, V3 r, uint16_t col, bool shine = true);
  void tube(const V3 *pts, int n, float r0, float r1, uint16_t col, bool mirror = false);
  void render();
  // VIEW_ANGLE: the beetle turned by yaw (0 = head to screen right, -pi/2 =
  // facing the viewer) and seen from pitch radians above, turning about the
  // middle of its body (model x = -8).
  static void setAngle(float yaw, float pitch);

 private:
  public:
  struct Item {
    float depth;
    int16_t sx, sy, rx, ry;  // 1/16 pixel steps (saves RAM on the device)
    uint16_t col;
    bool shine;
  };
 private:
  Px &p;
  View v;
  float ax, ay;
  static Item items[1500];  // shared scratch, one model at a time
  int n = 0;
  void project(V3 a, float &sx, float &sy, float &depth) const;
  void add(V3 c, float rx3, float ry3, float rz3, uint16_t col, bool shine);
};

}  // namespace bb
