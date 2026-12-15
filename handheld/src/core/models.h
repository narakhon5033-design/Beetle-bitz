// 3D body plans for all twenty species. Shapes are in model units (about one
// sprite pixel each at full size): x forward to the head, y to the beetle's
// left, z up, feet on z = -6. See docs/ANATOMY.th.md for the notes behind them.
#pragma once
#include "data.h"
#include "model3d.h"

namespace bb {

enum Role : uint8_t { R_BODY, R_ELY, R_HORN, R_LEG, R_EYE, R_SEAM, R_HAIR, R_GOLD, R_SPOT, R_BLACK, R_WHITE, R_GREEN };
enum ShapeKind : uint8_t { K_BLOB, K_TUBE };

struct Shape3 {
  ShapeKind kind;
  Role role;
  bool mirror;   // also draw the left/right twin (y -> -y)
  uint8_t n;     // tube points
  float r0, r1;  // tube radius at start and tip
  V3 pts[7];     // blob: pts[0] = centre, pts[1] = radii
};

struct SpeciesModel {
  bool stagBody;
  const Shape3 *shapes;
  uint8_t count;
};

extern const SpeciesModel MODELS[SPECIES_COUNT];

// Draws a species model into p. pupa = pupal colours and no legs.
// Colour skin for the models drawn next (0 = natural). Set it before drawing a
// beetle and set it back to 0 afterwards.
void setSkin(uint8_t skin);
// Flight for the models drawn next: 0 = wing covers shut, otherwise the
// covers lift and the wings beat (flap 0..1 is the wing beat). Set back to 0.
void setFlight(bool on, float flap);
// Rare red eyes for the models drawn next. Set back to false afterwards.
void setRedEye(bool on);
void buildModel(Model3D &m, uint8_t species, bool pupa, bool dead, int legPhase);
// Same for any body plan and colours (used for species not in the game yet).
// spots: sparse black spots on the wing covers, like a Hercules.
void buildModelFor(Model3D &m, const Species &s, const SpeciesModel &md, bool pupa, bool dead, int legPhase,
                   bool spots);

}  // namespace bb
