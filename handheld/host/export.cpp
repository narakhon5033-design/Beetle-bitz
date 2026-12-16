// Exports the 3D beetle models to JSON and renders front / top / side sheets.
//   make models
#include <stdio.h>
#include <string>
#include "creatures.h"
#include "models.h"
#include "sprites.h"

using namespace bb;

static const char *const ROLE[] = {"body", "elytra", "horn", "leg", "eye", "seam",
                                   "hair", "gold", "spot", "black", "white", "green"};
static const char *const KEY[] = {"jp", "sg", "cc", "hc", "nt", "gf", "kt", "fl", "sm", "rb",
                                  "ac", "fv", "at", "gs", "sv", "go", "rw", "dr", "gr", "mt"};
static_assert(sizeof(KEY) / sizeof(KEY[0]) == SPECIES_COUNT, "a file name for every species");

struct Sheet : Gfx {
  static constexpr int W = 1080, H = 300;
  uint16_t px[W * H];
  void fillRect(int x, int y, int w, int h, uint16_t c) override {
    for (int yy = y; yy < y + h; yy++)
      for (int xx = x; xx < x + w; xx++)
        if (xx >= 0 && yy >= 0 && xx < W && yy < H) px[yy * W + xx] = c;
  }
  void save(const std::string &f) {
    FILE *o = fopen(f.c_str(), "wb");
    fprintf(o, "P6 %d %d 255\n", W, H);
    for (int i = 0; i < W * H; i++) {
      uint16_t c = px[i];
      uint8_t r[3] = {(uint8_t)(((c >> 11) & 31) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63),
                      (uint8_t)((c & 31) * 255 / 31)};
      fwrite(r, 1, 3, o);
    }
    fclose(o);
  }
};

static void shapeJson(FILE *f, const Shape3 &s, bool last) {
  fprintf(f, "        {\"kind\": \"%s\", \"role\": \"%s\", \"mirror\": %s", s.kind == K_BLOB ? "blob" : "tube",
          ROLE[s.role], s.mirror ? "true" : "false");
  if (s.kind == K_BLOB) {
    fprintf(f, ", \"center\": [%g, %g, %g], \"radii\": [%g, %g, %g]}", s.pts[0].x, s.pts[0].y, s.pts[0].z,
            s.pts[1].x, s.pts[1].y, s.pts[1].z);
  } else {
    fprintf(f, ", \"radius\": [%g, %g], \"points\": [", s.r0, s.r1);
    for (int i = 0; i < s.n; i++)
      fprintf(f, "[%g, %g, %g]%s", s.pts[i].x, s.pts[i].y, s.pts[i].z, i + 1 < s.n ? ", " : "");
    fprintf(f, "]}");
  }
  fprintf(f, "%s\n", last ? "" : ",");
}

int main(int argc, char **argv) {
  std::string dir = argc > 1 ? argv[1] : "out/models";
  FILE *f = fopen((dir + "/beetle-models.json").c_str(), "w");
  fprintf(f, "{\n  \"units\": \"model units, about 1 sprite pixel at full size\",\n");
  fprintf(f, "  \"axes\": \"x forward to the head, y to the beetle's left, z up, feet at z = -6\",\n");
  fprintf(f, "  \"note\": \"each species adds these shapes to the shared rhino or stag body plan in models.cpp\",\n");
  fprintf(f, "  \"species\": {\n");
  for (int i = 0; i < SPECIES_COUNT; i++) {
    const Species &s = SPECIES[i];
    const SpeciesModel &m = MODELS[i];
    fprintf(f, "    \"%s\": {\n      \"name\": \"%s\",\n      \"record_mm\": %d,\n      \"body_plan\": \"%s\",\n",
            KEY[i], s.name, s.mmMax, m.stagBody ? "stag" : "rhino");
    fprintf(f, "      \"shapes\": [\n");
    for (int k = 0; k < m.count; k++) shapeJson(f, m.shapes[k], k + 1 == m.count);
    fprintf(f, "      ]\n    }%s\n", i + 1 < SPECIES_COUNT ? "," : "");
  }
  fprintf(f, "  }\n}\n");
  fclose(f);

  static uint16_t buf[120 * 90];
  static Sheet sh;
  for (int i = 0; i < SPECIES_COUNT; i++) {
    sh.fillRect(0, 0, Sheet::W, Sheet::H, C_LEAF);
    char t[48];
    snprintf(t, sizeof(t), "%s  %dMM", SPECIES[i].name, SPECIES[i].mmMax);
    sh.text(10, 8, t, C_INK, 2);
    View vs[3] = {VIEW_FRONT, VIEW_TOP, VIEW_SIDE};
    const char *vn[3] = {"FRONT", "TOP", "SIDE"};
    for (int v = 0; v < 3; v++) {
      Px p(120, 90, buf);
      Model3D md(p, vs[v], v == 2 ? 45 : 60, 58);
      buildModel(md, i, false, false, 0);
      md.render();
      p.outline(rgb565(13, 8, 6));
      int x0, y0, x1, y1;
      p.bbox(x0, y0, x1, y1);
      p.blit(sh, v * 360 + 180 - (x0 + x1 + 1) * 3 / 2, 160 - (y0 + y1 + 1) * 3 / 2, 3);
      sh.text(v * 360 + 180, 284, vn[v], C_INK, 1, MIDDLE);
    }
    sh.save(dir + "/" + KEY[i] + ".ppm");
  }
  // the dungeon bosses: front / top / side the same way
  static const char *const CKEY[CREATURES] = {"boss-centipede", "boss-scorpion", "boss-tarantula", "boss-assassin",
                                              "boss-bombardier", "boss-hornet"};
  static uint16_t cbuf[170 * 110];
  for (int i = 0; i < CREATURES; i++) {
    sh.fillRect(0, 0, Sheet::W, Sheet::H, rgb565(0x3a, 0x32, 0x44));
    char t[48];
    snprintf(t, sizeof(t), "BOSS: %s  %dMM", CREATURE_NAME[i], CREATURE_MM[i]);
    sh.text(10, 8, t, C_GOLD, 2);
    View vs[3] = {VIEW_FRONT, VIEW_TOP, VIEW_SIDE};
    const char *vn[3] = {"FRONT", "TOP", "SIDE"};
    for (int v = 0; v < 3; v++) {
      Px p(170, 110, cbuf);
      Model3D md(p, vs[v], 85, 62);
      buildCreature(md, i, 1);
      md.render();
      p.outline(rgb565(13, 8, 6));
      int x0, y0, x1, y1;
      if (!p.bbox(x0, y0, x1, y1)) continue;
      int sc = (x1 - x0) > 110 || (y1 - y0) > 80 ? 2 : 3;
      p.blit(sh, v * 360 + 180 - (x0 + x1 + 1) * sc / 2, 158 - (y0 + y1 + 1) * sc / 2, sc);
      sh.text(v * 360 + 180, 284, vn[v], C_WHITE, 1, MIDDLE);
    }
    sh.save(dir + "/" + CKEY[i] + ".ppm");
  }
  printf("exported %d models and %d bosses to %s\n", SPECIES_COUNT, CREATURES, dir.c_str());
  return 0;
}
