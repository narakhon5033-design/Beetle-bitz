// Candidate species for the game: popular pet beetles, modelled with the same
// 3D shapes as the game's beetles so the owner can pick which ones to add.
//   make candidates -> out/cand/*.ppm (then cand_sheet.py makes the cards)
#include <math.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "models.h"

using namespace bb;

#define BLOB(role, cx, cy, cz, rx, ry, rz) {K_BLOB, role, false, 2, 0, 0, {{cx, cy, cz}, {rx, ry, rz}}}
#define BLOB2(role, cx, cy, cz, rx, ry, rz) {K_BLOB, role, true, 2, 0, 0, {{cx, cy, cz}, {rx, ry, rz}}}
#define TUBE(role, mir, r0, r1, n, ...) {K_TUBE, role, mir, n, r0, r1, {__VA_ARGS__}}
#define HEX(v) rgb565(((v) >> 16) & 255, ((v) >> 8) & 255, (v) & 255)

// ---- rhinoceros beetles ----
// Atlas (Chalcosoma atlas): like the Caucasus but smaller, with shorter,
// more curved chest horns and a short head horn; glossy green-black.
static const Shape3 ATLAS[] = {
    TUBE(R_HORN, true, 2.2f, 0.7f, 5, {0, 6, 13}, {6, 8, 16}, {11, 8, 18.5f}, {15, 7, 19.5f}, {18, 5.5f, 19}),
    TUBE(R_HORN, false, 2.2f, 0.8f, 6, {9, 0, 1}, {14, 0, 0.5f}, {18, 0, 3}, {20, 0, 8}, {20, 0, 12}, {18.5f, 0, 14.5f}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {3, 5, 1}, {14, 12, 0}, {25, 14, -6}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {-6, 7, 1}, {-7, 14, 0}, {-9, 16, -6}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {-16, 7, 1}, {-24, 13, 0}, {-31, 15, -6}),
};
// Five-horned rhino (Eupatorus gracilicornis): a long head horn curving up and
// back like a sickle, four horns on the pronotum (two long at the sides, two
// short in the middle); black front, tan-yellow wing covers.
static const Shape3 FIVE[] = {
    TUBE(R_HORN, false, 1.8f, 0.6f, 6, {9, 0, 2}, {13, 0, 7}, {15, 0, 14}, {14.5f, 0, 21}, {12, 0, 26}, {8.5f, 0, 28.5f}),
    TUBE(R_HORN, true, 1.4f, 0.4f, 4, {1, 7, 11}, {6, 9, 15}, {10, 9.5f, 18}, {13, 9, 20}),
    TUBE(R_HORN, true, 1.0f, 0.4f, 3, {2, 2.5f, 13.5f}, {5, 2.8f, 16}, {7, 2.8f, 17.5f}),
};
// Elephant beetle (Megasoma elephas): big, covered in fine golden-brown
// velvet hair; a long head horn rising to a forked tip, short spikes at the
// pronotum sides.
static const Shape3 ELEPH[] = {
    TUBE(R_HORN, false, 2.6f, 1.0f, 6, {9, 0, 2}, {15, 0, 3.5f}, {20, 0, 8}, {22.5f, 0, 15}, {22.5f, 0, 21}, {21, 0, 25}),
    TUBE(R_HORN, true, 0.9f, 0.5f, 2, {21, 0, 25}, {22, 1.8f, 27.5f}),
    TUBE(R_HORN, true, 1.6f, 0.5f, 3, {1, 7.5f, 11}, {4, 9.5f, 14}, {6, 10, 16.5f}),
    TUBE(R_HORN, false, 1.2f, 0.4f, 2, {4, 0, 13.5f}, {7, 0, 15}),
};
// Actaeon (Megasoma actaeon): the heaviest beetle; massive, matt black, a
// thick head horn bent up with a forked tip and two long pronotum spikes.
static const Shape3 ACTA[] = {
    BLOB(R_ELY, -15, 0, 6.5f, 16, 11.5f, 9.5f),
    BLOB(R_BODY, 1, 0, 7.5f, 7.5f, 10.5f, 8.5f),
    TUBE(R_HORN, false, 3.0f, 1.2f, 5, {9, 0, 2}, {14, 0, 4}, {18, 0, 9}, {19.5f, 0, 15}, {19, 0, 19}),
    TUBE(R_HORN, true, 1.0f, 0.5f, 2, {19, 0, 19}, {20, 1.8f, 21.5f}),
    TUBE(R_HORN, true, 2.2f, 0.7f, 4, {2, 6, 14}, {8, 6.5f, 17}, {13, 6, 18.5f}, {16, 5, 18}),
};
// Grant's Hercules (Dynastes granti): a small Hercules with a shorter chest
// horn, pale grey wing covers with dark spots.
static const Shape3 GRANT[] = {
    TUBE(R_HORN, false, 1.9f, 0.8f, 5, {2, 0, 13}, {10, 0, 16.5f}, {19, 0, 17}, {26, 0, 14}, {28, 0, 10}),
    TUBE(R_HAIR, false, 0.6f, 0.5f, 3, {10, -0.8f, 14.5f}, {19, -0.8f, 15}, {25, -0.8f, 12.5f}),
    TUBE(R_HORN, true, 0.7f, 0.4f, 2, {12, 1.5f, 16.5f}, {13, 3, 17.5f}),
    TUBE(R_HORN, false, 1.5f, 0.7f, 5, {10, 0, 1}, {16, 0, 0.5f}, {21, 0, 3}, {24, 0, 7.5f}, {24.5f, 0, 10}),
};
// Golofa (Golofa porteri): slim and long-legged; a very long thin head horn
// standing up and curving back, a thin chest horn reaching forward, hair on
// the inside of the horn; brown with tan wing covers.
static const Shape3 GOLOFA[] = {
    TUBE(R_HORN, false, 1.4f, 0.5f, 6, {9, 0, 2}, {12, 0, 10}, {13.5f, 0, 20}, {13, 0, 30}, {11, 0, 37}, {8, 0, 41}),
    TUBE(R_HAIR, false, 0.5f, 0.4f, 3, {11.5f, 0, 12}, {12.3f, 0, 22}, {11.8f, 0, 31}),
    TUBE(R_HORN, false, 1.6f, 0.5f, 5, {1, 0, 12}, {6, 0, 17}, {11, 0, 20}, {16, 0, 22}, {20, 0, 22.5f}),
    TUBE(R_LEG, true, 0.9f, 0.5f, 3, {3, 5, 1}, {18, 13, 2}, {31, 16, -6}),
    TUBE(R_LEG, true, 0.9f, 0.5f, 3, {-6, 7, 1}, {-7, 15, 0}, {-10, 18, -6}),
    TUBE(R_LEG, true, 0.9f, 0.5f, 3, {-16, 7, 1}, {-25, 14, 0}, {-34, 16, -6}),
};
// Goliath (Goliathus goliatus): a flower chafer; flat, broad, white pronotum
// with black stripes, brown wing covers with white patches, a small Y horn.
static const Shape3 GOLIATH[] = {
    BLOB(R_ELY, -15, 0, 4.5f, 16, 11, 6),
    BLOB(R_WHITE, 1, 0, 5, 8, 10, 5.5f),
    BLOB(R_BLACK, 9, 0, 2.5f, 3.5f, 4.5f, 2.5f),
    TUBE(R_BLACK, true, 0.9f, 0.9f, 3, {-6, 1.5f, 9.8f}, {1, 1.5f, 10.4f}, {7, 1.5f, 7.5f}),
    TUBE(R_BLACK, true, 0.9f, 0.9f, 3, {-6, 5.5f, 8.6f}, {1, 6, 9.2f}, {6.5f, 5, 6.8f}),
    BLOB2(R_WHITE, -22, 6, 7.5f, 4, 2.5f, 2),
    BLOB2(R_WHITE, -10, 7, 8.5f, 3, 2, 2),
    TUBE(R_HORN, false, 1.2f, 0.8f, 2, {10, 0, 3.5f}, {13, 0, 5}),
    TUBE(R_HORN, true, 0.8f, 0.4f, 2, {13, 0, 5}, {15, 2, 6}),
    TUBE(R_LEG, true, 1.3f, 0.7f, 3, {3, 6, 1}, {11, 13, 0}, {18, 16, -6}),
    TUBE(R_LEG, true, 1.2f, 0.7f, 3, {-6, 8, 1}, {-7, 15, 0}, {-9, 18, -6}),
    TUBE(R_LEG, true, 1.2f, 0.7f, 3, {-16, 8, 1}, {-23, 14, 0}, {-30, 16, -6}),
};
// ---- stag beetles ----
// Rainbow stag (Phalacrognathus muelleri): metallic green, red and gold;
// jaws sweep forward and up, with a tooth near the base.
static const Shape3 RAINBOW[] = {
    TUBE(R_HORN, true, 1.3f, 0.6f, 5, {11, 3, 3}, {16, 5, 5}, {21, 5, 9}, {24, 3.5f, 12.5f}, {25, 1.8f, 13}),
    TUBE(R_HORN, true, 0.6f, 0.3f, 2, {15, 4.6f, 4.6f}, {15.5f, 3, 5.5f}),
};
// Metallifer (Cyclommatus metallifer): jaws as long as the body, thin,
// gently curved with inturned tips; slim golden-green metallic body.
static const Shape3 METAL[] = {
    TUBE(R_HORN, true, 1.1f, 0.5f, 6, {11, 3, 4}, {19, 4.5f, 6}, {27, 5, 6.5f}, {34, 4.5f, 6}, {39, 3, 5}, {41, 1, 4.5f}),
    TUBE(R_HORN, true, 0.4f, 0.25f, 2, {30, 4.9f, 6.4f}, {30.5f, 3.6f, 7.2f}),
};
// Miyama stag (Lucanus maculifemoratus): ear-like crests at the back of the
// head, curved toothed jaws, fine golden hair on a brown body.
static const Shape3 MIYAMA[] = {
    BLOB2(R_BODY, 6.5f, 6.8f, 6, 2.5f, 1.8f, 2.4f),
    TUBE(R_HORN, true, 1.4f, 0.6f, 4, {11, 3, 3.5f}, {16, 5.5f, 4.5f}, {21, 5.5f, 5}, {24.5f, 3, 6}),
    TUBE(R_HORN, true, 0.5f, 0.3f, 2, {17, 5.5f, 4.5f}, {17.5f, 4, 5.2f}),
    TUBE(R_HORN, true, 0.5f, 0.3f, 2, {20, 5.5f, 4.8f}, {20.5f, 4, 5.6f}),
    TUBE(R_HORN, true, 0.6f, 0.3f, 2, {24.5f, 3, 6}, {24, 1.5f, 7.5f}),
};
// Mandibularis (Hexarthrius mandibularis): a huge stag; black head and long,
// slightly raised jaws with big teeth near the base, ochre wing covers.
static const Shape3 MANDI[] = {
    BLOB(R_BODY, 8, 0, 3.8f, 5, 9, 3.5f),
    TUBE(R_HORN, true, 1.8f, 0.7f, 5, {11, 3.5f, 3.5f}, {19, 5.5f, 5}, {27, 5.5f, 6}, {33, 4, 6}, {36, 1.5f, 5.5f}),
    TUBE(R_HORN, true, 0.9f, 0.4f, 2, {16, 5, 4.6f}, {17, 3, 5.5f}),
    TUBE(R_HORN, true, 0.7f, 0.3f, 2, {21, 5.6f, 5.3f}, {22, 3.8f, 6}),
};
// Golden stag (Allotopus rosenbergi): bright golden-yellow wing covers, black
// head and pronotum; long jaws curving in with a tooth near the tip.
static const Shape3 GOLDEN[] = {
    TUBE(R_HORN, true, 1.4f, 0.6f, 5, {11, 3, 3}, {17, 5, 3.5f}, {23, 5, 4}, {27, 3, 4.5f}, {28.5f, 1.2f, 5}),
    TUBE(R_HORN, true, 0.6f, 0.3f, 2, {25, 4.3f, 4.3f}, {25.5f, 3, 5.5f}),
};

// ---- flower beetles (chafers): flat, broad, bright ----
// Mecynorhina torquata: a big green flower beetle, the male with a flat
// forked horn and long, toothed front legs.
static const Shape3 MECY[] = {
    BLOB(R_ELY, -15, 0, 4.5f, 15, 10, 5.5f),
    BLOB(R_BODY, 1, 0, 5, 7.5f, 9, 5),
    BLOB(R_BODY, 9, 0, 2.5f, 3.2f, 4, 2.2f),
    TUBE(R_HORN, false, 1.4f, 1.0f, 2, {10, 0, 3.5f}, {14, 0, 5.5f}),
    TUBE(R_HORN, true, 0.9f, 0.5f, 2, {14, 0, 5.5f}, {16, 2.4f, 6.5f}),
    TUBE(R_WHITE, true, 0.7f, 0.7f, 2, {-3, 7.5f, 7.5f}, {6, 6.5f, 6}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 4, {3, 6, 1}, {13, 13, 1}, {23, 16, -1}, {27, 17, -6}),
    TUBE(R_LEG, true, 1.1f, 0.6f, 3, {-6, 8, 1}, {-7, 15, 0}, {-9, 17, -6}),
    TUBE(R_LEG, true, 1.1f, 0.6f, 3, {-16, 8, 1}, {-23, 14, 0}, {-29, 16, -6}),
};
// Dicronorhina derbyana: green with cream stripes on the pronotum and wing
// covers; the male has a short horn curving up.
static const Shape3 DICRO[] = {
    BLOB(R_ELY, -15, 0, 4.5f, 15, 10, 5.5f),
    BLOB(R_BODY, 1, 0, 5, 7.5f, 9, 5),
    BLOB(R_BODY, 9, 0, 2.5f, 3.2f, 4, 2.2f),
    TUBE(R_WHITE, true, 0.8f, 0.8f, 3, {-4, 3, 9.6f}, {2, 3, 10}, {7, 2.5f, 7.5f}),
    TUBE(R_WHITE, true, 0.8f, 0.8f, 3, {-28, 5, 6}, {-16, 6, 9.4f}, {-4, 6, 8.6f}),
    TUBE(R_HORN, false, 1.3f, 0.6f, 3, {10, 0, 3.5f}, {13, 0, 5}, {14, 0, 8}),
};
// Eudicella gralli: green-gold with yellow edges; the male's long T-shaped
// horn and long front legs.
static const Shape3 EUDI[] = {
    BLOB(R_ELY, -15, 0, 4.5f, 15, 10, 5.5f),
    BLOB(R_BODY, 1, 0, 5, 7.5f, 9, 5),
    BLOB(R_BODY, 9, 0, 2.5f, 3.2f, 4, 2.2f),
    TUBE(R_GOLD, true, 0.9f, 0.9f, 3, {-29, 6, 4.5f}, {-16, 9.5f, 6}, {-3, 9, 6}),
    TUBE(R_HORN, false, 1.2f, 0.8f, 3, {10, 0, 3.5f}, {14, 0, 6}, {17, 0, 7}),
    TUBE(R_HORN, true, 0.8f, 0.5f, 2, {17, 0, 7}, {18.5f, 3, 8.5f}),
    TUBE(R_LEG, true, 0.9f, 0.5f, 4, {3, 6, 1}, {14, 14, 1}, {25, 17, -1}, {30, 18, -6}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {-6, 8, 1}, {-7, 15, 0}, {-9, 17, -6}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {-16, 8, 1}, {-23, 14, 0}, {-29, 16, -6}),
};
// Pachnoda marginata, the sun beetle: a small, easy beginner's pet, yellow
// with black marks.
static const Shape3 PACH[] = {
    BLOB(R_ELY, -15, 0, 4.5f, 15, 10, 5.5f),
    BLOB(R_BODY, 1, 0, 5, 7.5f, 9, 5),
    BLOB(R_BLACK, 9, 0, 2.5f, 3.2f, 4, 2.2f),
    BLOB(R_BLACK, 2, 0, 8.6f, 3, 4, 1.5f),
    BLOB2(R_SPOT, -12, 5.5f, 8.4f, 3, 2, 1.6f),
    BLOB2(R_SPOT, -24, 4, 6.2f, 2.5f, 2, 1.6f),
    BLOB(R_SPOT, -15, 0, 10, 10, 1.2f, 0.8f),
};
// ---- protected in Thailand ----
// Cheirotonus parryi (long-armed chafer): no horns, but the male's front legs
// are longer than the body, with spines; green pronotum, black wing covers
// with yellow spots.
static const Shape3 CHEIRO[] = {
    BLOB(R_GREEN, 1, 0, 7, 7.5f, 9.5f, 7.5f),
    BLOB2(R_GOLD, -10, 5, 12.5f, 2.2f, 1.6f, 1.2f),
    BLOB2(R_GOLD, -20, 6, 10.5f, 2, 1.6f, 1.2f),
    BLOB2(R_GOLD, -26, 3, 8, 1.8f, 1.4f, 1.2f),
    BLOB2(R_GOLD, -15, 2, 13.6f, 1.6f, 1.2f, 1),
    TUBE(R_LEG, true, 1.3f, 0.6f, 5, {3, 6, 2}, {14, 14, 6}, {28, 20, 6}, {40, 23, 0}, {45, 24, -6}),
    TUBE(R_LEG, true, 0.6f, 0.3f, 2, {22, 17.5f, 6.2f}, {22.5f, 16, 8.5f}),
    TUBE(R_LEG, true, 0.6f, 0.3f, 2, {32, 21, 4.5f}, {32.5f, 19.5f, 7}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {-6, 7, 1}, {-7, 14, 0}, {-9, 16, -6}),
    TUBE(R_LEG, true, 1.0f, 0.6f, 3, {-16, 7, 1}, {-24, 13, 0}, {-30, 15, -6}),
};
// Mormolyce phyllodes (violin beetle): very flat, the wing covers spread into
// thin leaf-like wings in a violin shape; long narrow neck and head.
static const Shape3 VIOLIN[] = {
    BLOB(R_ELY, -16, 0, 3.2f, 19, 17, 1.4f),
    BLOB(R_ELY, -10, 0, 3.8f, 10, 9, 2),
    BLOB(R_BODY, 3, 0, 3.6f, 6, 3.2f, 2),
    BLOB(R_BODY, 11, 0, 3.2f, 4, 2.4f, 1.8f),
    TUBE(R_HORN, true, 0.5f, 0.3f, 2, {14.5f, 1, 3}, {16, 0.5f, 3}),
    TUBE(R_LEG, true, 0.7f, 0.4f, 3, {4, 3, 1}, {12, 12, 1}, {20, 16, -6}),
    TUBE(R_LEG, true, 0.7f, 0.4f, 3, {-4, 4, 1}, {-6, 16, 1}, {-9, 20, -6}),
    TUBE(R_LEG, true, 0.7f, 0.4f, 3, {-10, 4, 1}, {-22, 18, 1}, {-32, 22, -6}),
};
// Mouhotia batesi: a big black ground beetle with a round pronotum, a blue
// sheen at the edges, short strong jaws and long legs.
static const Shape3 MOUHO[] = {
    BLOB(R_GREEN, -15, 0, 3.6f, 15.6f, 9.6f, 4.8f),
    BLOB(R_ELY, -15, 0, 4.2f, 15, 9, 5.2f),
    BLOB(R_BODY, 2, 0, 4.5f, 6.5f, 9, 4.2f),
    TUBE(R_HORN, true, 1.2f, 0.5f, 3, {10.5f, 2.5f, 3}, {14, 3.5f, 3}, {15.5f, 1.5f, 3}),
    TUBE(R_LEG, true, 0.9f, 0.5f, 3, {3, 5, 0}, {11, 14, 1}, {18, 18, -6}),
    TUBE(R_LEG, true, 0.9f, 0.5f, 3, {-6, 7, 0}, {-6, 17, 1}, {-9, 21, -6}),
    TUBE(R_LEG, true, 0.9f, 0.5f, 3, {-16, 7, 0}, {-24, 17, 1}, {-32, 20, -6}),
};

struct Cand {
  const char *id;
  Species s;
  SpeciesModel md;
  bool spots;
};
#define M(stag, arr) {stag, arr, (uint8_t)(sizeof(arr) / sizeof(arr[0]))}
#define SP(name, horn, mmMin, mmMax, body, ely, hornc) \
  {name, "", horn, EARTH, 100, 25, 25, 20, SOIL, 6, mmMin, mmMax, HEX(body), HEX(ely), HEX(hornc), SH_FORK, FX_HEAVY, ""}
static const Cand CANDS[] = {
    {"atlas", SP("ATLAS", true, 60, 120, 0x111511, 0x23301f, 0x111511), M(false, ATLAS), false},
    {"five_horn", SP("FIVE HORN", true, 50, 90, 0x17120e, 0xc49a4e, 0x17120e), M(false, FIVE), false},
    {"elephant", SP("ELEPHANT", true, 70, 137, 0x4a321c, 0x8c6a3c, 0x2a1a10), M(false, ELEPH), false},
    {"actaeon", SP("ACTAEON", true, 70, 135, 0x0e0d0c, 0x141210, 0x0e0d0c), M(false, ACTA), false},
    {"grant", SP("GRANT HERCULES", true, 50, 85, 0x15110f, 0xcdc7ac, 0x15110f), M(false, GRANT), true},
    {"golofa", SP("GOLOFA", true, 40, 110, 0x3a2414, 0xb48a52, 0x2a180c), M(false, GOLOFA), false},
    {"goliath", SP("GOLIATH", true, 60, 110, 0xebe6d8, 0x5c3a24, 0x1a1410), M(false, GOLIATH), false},
    {"rainbow", SP("RAINBOW STAG", false, 25, 70, 0x2a9a50, 0xb0442a, 0xc07a30), M(true, RAINBOW), false},
    {"metallifer", SP("METALLIFER", false, 40, 98, 0x6e6a26, 0x8c7c30, 0x6a5a22), M(true, METAL), false},
    {"miyama", SP("MIYAMA STAG", false, 35, 79, 0x3a2414, 0x5c3c22, 0x2e1c10), M(true, MIYAMA), false},
    {"mandibularis", SP("MANDIBULARIS", false, 50, 120, 0x141210, 0xb07a32, 0x141210), M(true, MANDI), false},
    {"golden", SP("GOLDEN STAG", false, 35, 80, 0x1a1410, 0xe2b232, 0x1a1410), M(true, GOLDEN), false},
    {"mecynorhina", SP("MECYNORHINA", true, 40, 85, 0x3aa848, 0x2f9040, 0x1a1a14), M(true, MECY), false},
    {"dicronorhina", SP("DICRONORHINA", true, 30, 60, 0x2a9640, 0x228a38, 0x2a2018), M(true, DICRO), false},
    {"eudicella", SP("EUDICELLA", true, 30, 55, 0x5aa040, 0x3a9a44, 0x3a3020), M(true, EUDI), false},
    {"pachnoda", SP("SUN BEETLE", true, 20, 30, 0xe8c030, 0xecc434, 0x1a1410), M(true, PACH), false},
    {"cheirotonus", SP("LONG ARM", true, 50, 80, 0x1a1410, 0x17120e, 0x1a1410), M(false, CHEIRO), false},
    {"violin", SP("VIOLIN", false, 60, 100, 0x2a1c12, 0x5a3c22, 0x2a1c12), M(true, VIOLIN), false},
    {"mouhotia", SP("MOUHOTIA", false, 50, 70, 0x101014, 0x15151c, 0x101014), M(true, MOUHO), false},
};

static float widthOf(const std::vector<uint16_t> &im, int w, int h) {
  int x0 = w, x1 = -1;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      if (im[y * w + x] != Px::CLEAR) {
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
      }
  return x1 >= x0 ? (float)(x1 - x0 + 1) : 1;
}

static void savePPM(const std::string &path, const std::vector<uint16_t> &im, int w, int h, uint16_t bg) {
  FILE *f = fopen(path.c_str(), "wb");
  fprintf(f, "P6 %d %d 255\n", w, h);
  for (int i = 0; i < w * h; i++) {
    uint16_t c = im[i] == Px::CLEAR ? bg : im[i];
    uint8_t rgb[3] = {(uint8_t)(((c >> 11) & 31) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63),
                      (uint8_t)((c & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

// Renders one view into an image of its own (w x h), body middle at (w/2, h*0.62).
static void view(const Cand &c, std::vector<uint16_t> &im, int w, int h, float k, float yaw, float pitch) {
  im.assign(w * h, Px::CLEAR);
  Px p(w, h, im.data());
  p.xform(w / 2.0f, h * 0.62f, k);
  Model3D::setAngle(yaw, pitch);
  Model3D m(p, VIEW_ANGLE, w / 2.0f, h * 0.62f);
  buildModelFor(m, c.s, c.md, false, false, 0, c.spots);
  m.render();
  p.outline(rgb565(0x0d, 0x08, 0x06));
}

int main(int argc, char **argv) {
  std::string out = argc > 1 ? argv[1] : "out/cand";
  std::vector<uint16_t> im;
  const uint16_t BG = rgb565(0xd8, 0xec, 0xc8);
  // model length in units (side view, k = 1) so every species is drawn at
  // the same pixels per mm, record size
  FILE *idx = fopen((out + "/list.txt").c_str(), "w");
  for (const Cand &c : CANDS) {
    view(c, im, 400, 300, 1, 0, 0);
    float units = widthOf(im, 400, 300);
    // cards: every beetle drawn big (the line-up shows the true sizes)
    float k = 240.0f / units;
    view(c, im, 340, 260, k, 0, 0.12f);
    savePPM(out + "/" + c.id + "_side.ppm", im, 340, 260, BG);
    static const float YAW[4] = {-1.5708f, -0.75f, 2.4f, 0};
    static const float PIT[4] = {0.25f, 0.45f, 0.45f, 1.45f};
    static const char *NM[4] = {"front", "angle", "back", "top"};
    for (int v = 0; v < 4; v++) {
      view(c, im, 170, 150, k * 0.5f, YAW[v], PIT[v]);
      savePPM(out + "/" + c.id + "_" + NM[v] + ".ppm", im, 170, 150, BG);
    }
    // line-up size: 0.6 px per mm
    view(c, im, 180, 120, c.s.mmMax * 0.6f / units, 0, 0.12f);
    savePPM(out + "/" + c.id + "_lineup.ppm", im, 180, 120, BG);
    fprintf(idx, "%s %d %d\n", c.id, c.s.mmMin, c.s.mmMax);
  }
  // the game's own nine, at the line-up size, for comparison
  for (int i = 0; i < SPECIES_COUNT; i++) {
    Cand c = {"", SPECIES[i], MODELS[i], i == 3};
    view(c, im, 400, 300, 1, 0, 0);
    float units = widthOf(im, 400, 300);
    view(c, im, 180, 120, c.s.mmMax * 0.6f / units, 0, 0.12f);
    char nm[64];
    snprintf(nm, sizeof(nm), "/game_%d_lineup.ppm", i);
    savePPM(out + nm, im, 180, 120, BG);
  }
  fclose(idx);
  return 0;
}
