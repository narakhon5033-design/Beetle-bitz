#include "models.h"
#include <math.h>

namespace bb {

#define BLOB(role, cx, cy, cz, rx, ry, rz) {K_BLOB, role, false, 2, 0, 0, {{cx, cy, cz}, {rx, ry, rz}}}
#define BLOB2(role, cx, cy, cz, rx, ry, rz) {K_BLOB, role, true, 2, 0, 0, {{cx, cy, cz}, {rx, ry, rz}}}
#define TUBE(role, mir, r0, r1, n, ...) {K_TUBE, role, mir, n, r0, r1, {__VA_ARGS__}}

// ---- shared body plans -------------------------------------------------
// Rhinoceros beetles: domed, rounded wing covers and a tall pronotum.
static const Shape3 RHINO_BODY[] = {
    BLOB(R_ELY, -15, 0, 6, 15, 10, 8.5f),
    TUBE(R_SEAM, false, 0.35f, 0.35f, 3, {-29, 0, 11}, {-15, 0, 14.6f}, {-2, 0, 12}),
    BLOB(R_BODY, 1, 0, 7, 7, 9, 7.5f),
    BLOB(R_BODY, 8, 0, 2, 3.5f, 3.5f, 3),
    BLOB2(R_EYE, 9.5f, 2.8f, 3, 0.8f, 0.8f, 0.8f),
};
static const Shape3 RHINO_LEGS[] = {
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {3, 5, 1}, {10, 11, 0}, {16, 13, -6}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {-6, 7, 1}, {-7, 14, 0}, {-9, 16, -6}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {-16, 7, 1}, {-22, 13, 0}, {-27, 15, -6}),
};
// Stag beetles: flatter, longer body, wide head, long slim legs.
static const Shape3 STAG_BODY[] = {
    BLOB(R_ELY, -15, 0, 4, 15, 8.5f, 5.5f),
    TUBE(R_SEAM, false, 0.3f, 0.3f, 3, {-29, 0, 6}, {-15, 0, 9.4f}, {-2, 0, 7.5f}),
    BLOB(R_BODY, 1, 0, 4.5f, 5.5f, 8, 4.5f),
    BLOB(R_BODY, 8, 0, 3.5f, 4.5f, 7, 3.2f),
    BLOB2(R_EYE, 9, 6.5f, 4, 0.8f, 0.8f, 0.8f),
};
static const Shape3 STAG_LEGS[] = {
    TUBE(R_LEG, true, 0.8f, 0.5f, 3, {3, 5, 0}, {11, 13, 1}, {18, 16, -6}),
    TUBE(R_LEG, true, 0.8f, 0.5f, 3, {-6, 7, 0}, {-6, 16, 1}, {-8, 19, -6}),
    TUBE(R_LEG, true, 0.8f, 0.5f, 3, {-16, 7, 0}, {-22, 15, 1}, {-28, 18, -6}),
};

// ---- species ------------------------------------------------------------
// Japanese rhino (Trypoxylus dichotomus): tall head horn rising straight up,
// forked twice at the top (a Y from the front); small forked chest horn.
static const Shape3 JP[] = {
    TUBE(R_HORN, true, 0.8f, 0.4f, 2, {4, 0, 13}, {7, 1.5f, 15.5f}),
    TUBE(R_HORN, false, 1.9f, 1.1f, 4, {9, 0, 2}, {14, 0, 4}, {17, 0, 10}, {18, 0, 16}),
    TUBE(R_HORN, true, 1.0f, 0.5f, 3, {18, 0, 16}, {20, 2, 20}, {21.5f, 3, 23}),
    TUBE(R_HORN, true, 1.0f, 0.5f, 3, {18, 0, 16}, {16, 2, 20}, {14, 3, 22}),
};
// Thai kwang (Xylotrupes gideon), corrected from the owner's drawing over the
// side view: a very thick chest horn grows from the whole front of the tall
// pronotum, runs forward high and hooks down to a forked tip; the head horn runs
// forward low with a tooth under the bend, then turns up to a forked tip, so
// the two make a wide round "C". Long legs; glossy black all over.
static const Shape3 SG[] = {
    TUBE(R_HORN, false, 4.5f, 1.0f, 7, {2, 0, 10}, {6, 0, 17}, {11, 0, 21}, {17, 0, 22.5f}, {22, 0, 22},
         {25, 0, 19.5f}, {26, 0, 17}),
    TUBE(R_HORN, false, 1.0f, 0.5f, 2, {26, 0, 17}, {27.5f, 0, 14.5f}),
    TUBE(R_HORN, false, 1.0f, 0.5f, 2, {26, 0, 17}, {24.8f, 0, 15}),
    TUBE(R_HORN, false, 2.6f, 1.0f, 6, {9, 0, 1}, {14, 0, -1}, {19, 0, -1}, {23, 0, 1}, {25.5f, 0, 5},
         {26, 0, 8.5f}),
    TUBE(R_HORN, false, 1.2f, 0.5f, 2, {21, 0, -0.5f}, {23, 0, -2.5f}),
    TUBE(R_HORN, false, 1.0f, 0.5f, 2, {26, 0, 8.5f}, {25, 0, 10.8f}),
    TUBE(R_HORN, false, 1.0f, 0.5f, 2, {26, 0, 8.5f}, {27.8f, 0, 10.2f}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {3, 5, 1}, {12, 11, 0}, {21, 13, -6}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {-6, 7, 1}, {-6, 14, -1}, {-8, 16, -6}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {-16, 7, 1}, {-24, 13, 0}, {-32, 15, -6}),
};
// Caucasus (Chalcosoma caucasus), corrected from the owner's drawing over the
// side view: two long, nearly straight chest horns from the top of the
// pronotum climb forward and up, bowing apart from above; a short spike points
// forward between them; the head horn runs forward low, then rises steeply with
// its tip turning back, and has a tooth at the bend. Orange-brown hair at the
// pronotum edge and under the head. Very long legs, the front pair longest;
// dark pronotum, olive-bronze wing covers.
static const Shape3 CC[] = {
    TUBE(R_HORN, true, 2.4f, 0.7f, 6, {0, 6, 13}, {6, 8, 16}, {12, 9, 18.5f}, {18, 9, 20.5f}, {23, 8, 22},
         {27, 6.5f, 23.5f}),
    TUBE(R_HORN, false, 1.5f, 0.4f, 2, {5, 0, 12}, {10, 0, 13}),
    TUBE(R_HORN, false, 2.4f, 0.8f, 7, {9, 0, 1}, {15, 0, 0}, {20, 0, 1}, {23, 0, 5}, {24.5f, 0, 11},
         {24.5f, 0, 15}, {23, 0, 18}),
    TUBE(R_HORN, false, 1.2f, 0.5f, 2, {17, 0, 1}, {19, 0, 3.5f}),
    TUBE(R_HAIR, true, 0.6f, 0.6f, 4, {-3, 0, 13.6f}, {-3, 4.5f, 12.2f}, {-3, 7, 9.7f}, {-3, 7.8f, 6}),
    BLOB2(R_HAIR, 9, 2.5f, 0, 1, 1, 1),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {3, 5, 1}, {15, 12, 0}, {29, 14, -6}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {-6, 7, 1}, {-7, 14, 0}, {-9, 16, -6}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {-16, 7, 1}, {-26, 13, 0}, {-35, 15, -6}),
};
// Hercules (Dynastes hercules): chest horn as long as the body, golden hair
// underneath; head horn below it curving up, toothed; olive wing covers with
// sparse black spots (spots are added in code).
static const Shape3 HC[] = {
    TUBE(R_HORN, false, 2.0f, 0.8f, 6, {2, 0, 13}, {12, 0, 17}, {25, 0, 18}, {38, 0, 16}, {46, 0, 11},
         {47, 0, 8}),
    TUBE(R_HAIR, false, 0.7f, 0.5f, 3, {12, -0.8f, 15.0f}, {25, -0.8f, 15.9f}, {38, -0.8f, 13.9f}),
    TUBE(R_HORN, false, 1.6f, 0.7f, 5, {10, 0, 1}, {18, 0, 0}, {26, 0, 3}, {31, 0, 8}, {32, 0, 11}),
    TUBE(R_HORN, false, 0.6f, 0.4f, 2, {16, 0, 1}, {17, 0, 3}),
    TUBE(R_HORN, false, 0.6f, 0.4f, 2, {22, 0, 1.5f}, {23, 0, 3.5f}),
};
// Neptune (Dynastes neptunus): the lower head horn is the longest, longer than
// the body, sweeping up; the chest horn is shorter and curves down over it,
// with a short spike on each side.
static const Shape3 NT[] = {
    TUBE(R_HORN, false, 1.7f, 0.7f, 5, {2, 0, 13}, {10, 0, 16}, {18, 0, 16}, {26, 0, 12}, {28, 0, 9}),
    TUBE(R_HORN, true, 1.0f, 0.4f, 3, {1, 6, 12}, {4, 8, 16}, {6, 8, 19}),
    TUBE(R_HORN, false, 1.6f, 0.5f, 6, {10, 0, 1}, {22, 0, 0}, {36, 0, 6}, {46, 0, 16}, {52, 0, 26},
         {53, 0, 30}),
};
// Giraffe stag (Prosopocoilus giraffa): very long, slender, nearly straight
// jaws with small teeth and inturned tips.
static const Shape3 GF[] = {
    TUBE(R_HORN, true, 1.2f, 0.6f, 5, {11, 3, 3}, {20, 4, 2}, {30, 4.5f, 1.5f}, {36, 3.5f, 2}, {38, 1.5f, 2.5f}),
    TUBE(R_HORN, true, 0.5f, 0.3f, 2, {24, 4.2f, 2}, {24.5f, 3, 3.5f}),
    TUBE(R_HORN, true, 0.5f, 0.3f, 2, {30, 4.4f, 1.6f}, {30.5f, 3.2f, 3}),
};
// Black bull (Dorcus titanus): broad flat body and head, short thick jaws
// curving inward with a strong inner tooth.
static const Shape3 KT[] = {
    BLOB(R_BODY, 8, 0, 3.5f, 4.5f, 8.5f, 3.2f),
    TUBE(R_HORN, true, 2.0f, 0.9f, 4, {11, 4, 3}, {15, 6, 3}, {19, 5, 3}, {21, 2, 3}),
    TUBE(R_HORN, true, 0.9f, 0.5f, 2, {15, 5, 3}, {15.5f, 3, 3.2f}),
};
// Saw stag (Prosopocoilus): long jaws arching down and inward with a row of
// saw teeth on the inner edge.
static const Shape3 FL[] = {
    TUBE(R_HORN, true, 1.3f, 0.6f, 4, {11, 3, 3.5f}, {17, 4.5f, 5}, {23, 4, 3}, {26, 2, 0}),
    TUBE(R_HORN, true, 0.5f, 0.3f, 2, {15, 4.2f, 4.6f}, {15.5f, 2.8f, 3.6f}),
    TUBE(R_HORN, true, 0.5f, 0.3f, 2, {18, 4.6f, 4.8f}, {18.5f, 3.2f, 3.8f}),
    TUBE(R_HORN, true, 0.5f, 0.3f, 2, {21, 4.4f, 3.8f}, {21.5f, 3.0f, 2.8f}),
};
// Sambar stag (Odontolabis): curved jaws with a branch, black body with gold
// wing covers edged in black.
static const Shape3 SM[] = {
    BLOB(R_GOLD, -15, 0, 4, 15, 8.6f, 5.5f),
    BLOB(R_BLACK, -15, 0, 5, 15.2f, 4.5f, 5.0f),
    TUBE(R_HORN, true, 1.3f, 0.7f, 4, {11, 3, 3.5f}, {16, 5, 4}, {21, 4.5f, 3.5f}, {24, 2.5f, 3}),
    TUBE(R_HORN, true, 0.8f, 0.4f, 2, {17, 4.8f, 4}, {18, 3, 5}),
};

#define M(stag, arr) {stag, arr, (uint8_t)(sizeof(arr) / sizeof(arr[0]))}
const SpeciesModel MODELS[SPECIES_COUNT] = {
    M(false, JP), M(false, SG), M(false, CC), M(false, HC), M(false, NT),
    M(true, GF),  M(true, KT),  M(true, FL),  M(true, SM),
};

static uint8_t g_skin = 0;
void setSkin(uint8_t skin) { g_skin = skin; }
static bool g_fly = false;
static float g_flap = 0;
void setFlight(bool on, float flap) {
  g_fly = on;
  g_flap = flap;
}

static uint16_t roleColor(Role r, const Species &s, bool pupa, bool dead) {
  uint16_t c;
  switch (r) {
    case R_BODY: c = s.body; break;
    case R_ELY: c = s.elytra; break;
    case R_HORN: c = s.hornCol; break;
    case R_LEG: c = shade(s.body, 1.25f); break;
    case R_EYE: c = rgb565(0xff, 0xe0, 0x66); break;
    case R_SEAM: c = shade(s.elytra, 0.45f); break;
    case R_HAIR: c = rgb565(0xc8, 0x8a, 0x4a); break;
    case R_GOLD: c = rgb565(0xc4, 0x90, 0x2e); break;
    case R_SPOT: c = rgb565(0x14, 0x10, 0x0c); break;
    case R_WHITE: c = rgb565(0xf0, 0xec, 0xdc); break;
    case R_GREEN: c = rgb565(0x2e, 0x9a, 0x4a); break;
    default: c = rgb565(0x1a, 0x14, 0x10); break;
  }
  if (g_skin && !pupa && !dead && (r == R_BODY || r == R_ELY || r == R_HORN || r == R_LEG || r == R_SEAM)) {
    static const uint16_t SKIN[4] = {0, rgb565(0xe0, 0xae, 0x2c), rgb565(0x2c, 0x64, 0xd8), rgb565(0xee, 0xea, 0xde)};
    float k = r == R_ELY ? 1.0f : r == R_HORN ? 0.75f : r == R_SEAM ? 0.45f : 0.85f;
    c = mix565(c, shade(SKIN[g_skin & 3], k), 0.8f);
  }
  if (pupa) {
    c = r == R_EYE ? rgb565(0xb0, 0x70, 0x38)
                   : mix565(rgb565(0xd9, 0xa0, 0x5c), c, 0.15f);
    if (r == R_HORN) c = rgb565(0xc4, 0x86, 0x48);
  }
  if (dead) c = grey565(c);
  return c;
}

static void addShape(Model3D &m, const Shape3 &sh, const Species &s, bool pupa, bool dead, int legPhase) {
  if (pupa && sh.role == R_LEG) return;
  uint16_t c = roleColor(sh.role, s, pupa, dead);
  if (sh.kind == K_BLOB) {
    bool shine = sh.role == R_BODY || sh.role == R_ELY || sh.role == R_GOLD;
    m.blob(sh.pts[0], sh.pts[1], c, shine);
    if (sh.mirror) m.blob({sh.pts[0].x, -sh.pts[0].y, sh.pts[0].z}, sh.pts[1], c, shine);
    return;
  }
  V3 pts[7];
  for (int i = 0; i < sh.n; i++) pts[i] = sh.pts[i];
  if (sh.role == R_LEG && legPhase) pts[sh.n - 1].x += 1;  // walking wiggle
  m.tube(pts, sh.n, sh.r0, sh.r1, c, sh.mirror);
}

void buildModel(Model3D &m, uint8_t species, bool pupa, bool dead, int legPhase) {
  buildModelFor(m, SPECIES[species], MODELS[species], pupa, dead, legPhase, species == 3);
}

void buildModelFor(Model3D &m, const Species &s, const SpeciesModel &md, bool pupa, bool dead, int legPhase,
                   bool spots) {
  const Shape3 *body = md.stagBody ? STAG_BODY : RHINO_BODY;
  const Shape3 *legs = md.stagBody ? STAG_LEGS : RHINO_LEGS;
  int nb = md.stagBody ? sizeof(STAG_BODY) / sizeof(Shape3) : sizeof(RHINO_BODY) / sizeof(Shape3);
  int nl = 3;
  bool ownLegs = false;  // a species that brings its own legs replaces the shared ones
  for (int i = 0; i < md.count; i++)
    if (md.shapes[i].role == R_LEG) ownLegs = true;
  if (!ownLegs)
    for (int i = 0; i < nl; i++) addShape(m, legs[i], s, pupa, dead, legPhase);
  bool fly = g_fly && !pupa && !dead;
  for (int i = 0; i < nb; i++) {
    if (fly && (body[i].role == R_ELY || body[i].role == R_SEAM)) continue;
    addShape(m, body[i], s, pupa, dead, legPhase);
  }
  if (fly) {
    // flying: the hind body, the two wing covers lifted up and out, and the
    // thin see-through flight wings beating under them
    float zb = md.stagBody ? 4 : 6;
    m.blob({-15, 0, zb - 1}, {14, 7, md.stagBody ? 4.0f : 6.0f}, shade(s.body, 0.8f), true);
    uint16_t wing = rgb565(0xe4, 0xe8, 0xee), vein = rgb565(0x9a, 0x86, 0x6c);
    float up = -4 + g_flap * 16, out = 20 + (1 - g_flap) * 4;
    for (int side = -1; side <= 1; side += 2) {
      for (int k = 0; k < 6; k++) {  // a long wing as a fan of flat blobs
        float u = k / 5.0f;
        V3 c = {-12 - u * 10, side * (6 + u * out), zb + 4 + u * up};
        m.blob(c, {8 - u * 3, 4.5f, 0.6f}, k == 5 ? vein : wing, false);
      }
      V3 e = {-10, side * 9.0f, zb + 9};  // a raised wing cover
      m.blob(e, {13, 5, 3.5f}, roleColor(R_ELY, s, pupa, dead), true);
    }
  }
  for (int i = 0; i < md.count; i++) addShape(m, md.shapes[i], s, pupa, dead, legPhase);
  if (spots && !pupa && !fly) {
    // Hercules: sparse black spots on the wing covers (placed on the surface)
    static const float sp[][3] = {{-24, 0.9f, 1.1f}, {-20, -0.6f, 1.3f}, {-16, 0.2f, 1.0f}, {-12, 1.1f, 1.2f},
                                  {-8, -0.9f, 1.0f}, {-6, 0.5f, 0.8f},   {-22, -1.2f, 0.9f}, {-10, -0.2f, 1.1f},
                                  {-18, 1.3f, 0.8f}, {-14, -1.3f, 0.9f}, {-26, -0.4f, 0.7f}, {-4, -0.3f, 0.7f}};
    for (auto &q : sp) {
      float u = (q[0] + 15) / 15.0f;
      float ring = sqrtf(1 - u * u);
      for (int side = -1; side <= 1; side += 2) {
        float a = q[1] * side;
        V3 c = {q[0], sinf(a) * 10 * ring, 6 + cosf(a) * 8.5f * ring};
        // nudge outward so the spot sits on top of the shell
        m.blob(c, {q[2], q[2], q[2]}, roleColor(R_SPOT, s, pupa, dead), false);
      }
    }
  }
}

}  // namespace bb
