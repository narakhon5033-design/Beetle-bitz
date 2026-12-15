#include "model3d.h"
#include <math.h>
#include <stdlib.h>

namespace bb {

Model3D::Item Model3D::items[1500];
static float cy_ = 1, sy_ = 0, cp_ = 1, sp_ = 0;
void Model3D::setAngle(float yaw, float pitch) {
  cy_ = cosf(yaw);
  sy_ = sinf(yaw);
  cp_ = cosf(pitch);
  sp_ = sinf(pitch);
}

void Model3D::project(V3 a, float &sx, float &sy, float &depth) const {
  switch (v) {
    case VIEW_SIDE:  // seen from the beetle's right side, head to the right
      sx = ax + a.x;
      sy = ay - a.z;
      depth = a.y;  // larger y = further away
      break;
    case VIEW_TOP:  // seen from above, head up
      sx = ax - a.y;
      sy = ay - a.x;
      depth = -a.z;
      break;
    case VIEW_ANGLE: {
      float x = a.x + 8;
      float sxr = x * cy_ - a.y * sy_;  // to the screen's right
      float d = x * sy_ + a.y * cy_;    // into the screen
      sx = ax + sxr;
      sy = ay - a.z * cp_ - d * sp_;
      depth = d * cp_ - a.z * sp_;
      break;
    }
    default:  // front, looking at the face
      sx = ax - a.y;
      sy = ay - a.z;
      depth = -a.x;
      break;
  }
}

void Model3D::add(V3 c, float rx3, float ry3, float rz3, uint16_t col, bool shine) {
  if (n >= (int)(sizeof(items) / sizeof(items[0]))) return;
  Item &it = items[n++];
  float sx, sy, rx, ry;
  project(c, sx, sy, it.depth);
  switch (v) {
    case VIEW_SIDE: rx = rx3; ry = rz3; break;
    case VIEW_TOP: rx = ry3; ry = rx3; break;
    case VIEW_ANGLE: {
      float a = rx3 * cy_, b = ry3 * sy_, c = rx3 * sy_, e = ry3 * cy_;
      rx = sqrtf(a * a + b * b);
      float rd = sqrtf(c * c + e * e);
      ry = sqrtf(rz3 * cp_ * rz3 * cp_ + rd * sp_ * rd * sp_);
      break;
    }
    default: rx = ry3; ry = rz3; break;
  }
  it.sx = (int16_t)lroundf(sx * 16);
  it.sy = (int16_t)lroundf(sy * 16);
  it.rx = (int16_t)lroundf(rx * 16);
  it.ry = (int16_t)lroundf(ry * 16);
  it.col = col;
  it.shine = shine;
}

void Model3D::blob(V3 c, V3 r, uint16_t col, bool shine) { add(c, r.x, r.y, r.z, col, shine); }

void Model3D::tube(const V3 *pts, int cnt, float r0, float r1, uint16_t col, bool mirror) {
  for (int m = 0; m < (mirror ? 2 : 1); m++) {
    float total = 0;
    for (int i = 1; i < cnt; i++) {
      float dx = pts[i].x - pts[i - 1].x, dy = pts[i].y - pts[i - 1].y, dz = pts[i].z - pts[i - 1].z;
      total += sqrtf(dx * dx + dy * dy + dz * dz);
    }
    float run = 0;
    for (int i = 1; i < cnt; i++) {
      V3 a = pts[i - 1], b = pts[i];
      if (m) { a.y = -a.y; b.y = -b.y; }
      float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
      float len = sqrtf(dx * dx + dy * dy + dz * dz);
      int steps = (int)(len * 1.5f) + 1;
      for (int s = 0; s < steps; s++) {
        float t = (float)s / steps;
        float r = r0 + (r1 - r0) * ((run + len * t) / total);
        V3 c = {a.x + dx * t, a.y + dy * t, a.z + dz * t};
        add(c, r, r, r, col, false);
      }
      run += len;
    }
  }
}

void Model3D::render() {
  // painter's algorithm: far things first
  for (int i = 1; i < n; i++) {
    Item it = items[i];
    int j = i - 1;
    while (j >= 0 && items[j].depth < it.depth) {
      items[j + 1] = items[j];
      j--;
    }
    items[j + 1] = it;
  }
  for (int i = 0; i < n; i++) {
    const Item &it = items[i];
    float sx = it.sx / 16.0f, sy = it.sy / 16.0f, rx = it.rx / 16.0f, ry = it.ry / 16.0f;
    p.ell(sx, sy, rx, ry, it.col);
    if (it.shine && rx > 3 && ry > 2) {  // light from the upper left
      p.ell(sx - rx * 0.3f, sy - ry * 0.45f, rx * 0.45f, ry * 0.22f, shade(it.col, 1.45f));
    }
  }
}

}  // namespace bb
