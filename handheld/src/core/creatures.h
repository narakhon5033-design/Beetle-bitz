// Dungeon bosses: venomous arthropods, built from the same 3D blobs and tubes
// as the beetles. 0 centipede, 1 scorpion, 2 tarantula, 3 assassin bug,
// 4 bombardier beetle, 5 giant hornet.
#pragma once
#include "gfx.h"
#include "model3d.h"

namespace bb {

constexpr int CREATURES = 6;
extern const char *const CREATURE_NAME[CREATURES];
extern const char *const CREATURE_NAME_TH[CREATURES];
extern const char *const CREATURE_SKILL[CREATURES];
// The beetle species whose stats and special effect the creature borrows.
extern const uint8_t CREATURE_BASE[CREATURES];
// Size of the dungeon giant, in mm (game scale).
extern const uint8_t CREATURE_MM[CREATURES];

void buildCreature(Model3D &m, uint8_t kind, int frame);
// Side-ish view; the front tip (head, claws) at tipX, the lowest point on
// footY, facing left or right.
void drawCreature(Gfx &g, uint8_t kind, uint8_t sizeMm, int tipX, int footY, float zoom, int frame, bool faceLeft,
                  int lift = 0);

}  // namespace bb
