import numpy as np, math, os, trimesh
from manifold3d import Manifold as M, CrossSection as CS, JoinType
S = 3.2
def P(x, y): return ((x - 150) / S, (210 - y) / S)
def bez(p0, p1, p2, p3, n=24):
    t = np.linspace(0, 1, n)[1:, None]; a = np.array
    return list(map(tuple, (1-t)**3*a(p0) + 3*(1-t)**2*t*a(p1) + 3*(1-t)*t**2*a(p2) + t**3*a(p3)))
def path(cmds):
    pts = [cmds[0]]
    for c in cmds[1:]:
        if len(c) == 3: pts += bez(pts[-1], *c)
        else: pts.append(c)
    return [P(*p) for p in pts]
def cs(pts):
    a = np.array(pts, dtype=float)
    if np.sum(a[:,0]*np.roll(a[:,1],-1) - np.roll(a[:,0],-1)*a[:,1]) < 0: a = a[::-1].copy()
    return CS([a])
BODY = cs(path([(150,70), ((172,96),(222,136),(236,196)), (252,206), (240,226), ((246,300),(206,350),(150,350)),
                ((94,350),(54,300),(60,226)), (48,206), (64,196), ((78,136),(128,96),(150,70))]))
WL = cs(path([(66,236), ((66,184),(94,146),(122,128)), ((106,172),(106,252),(122,326)), ((86,312),(66,280),(66,236))]))
WR = WL.mirror((1, 0))
SC = P(150, 212); RING_R = 66 / S
def circ(c, r, n=96): return CS.circle(r, n).translate(c)
def ext(c, z0, z1): return c.extrude(z1 - z0).translate((0, 0, z0))
def box(cx, cy, w, h, z0, z1, ang=0):
    return ext(CS.square((w, h), True).rotate(ang).translate((cx, cy)), z0, z1)
def pill(cx, cy, w, h, ang, z0, z1):
    r = h / 2; c = (CS.circle(r, 40).translate((-(w/2-r), 0)) + CS.circle(r, 40).translate((w/2-r, 0))).hull()
    return ext(c.rotate(ang).translate((cx, cy)), z0, z1)

WALL, BACK_Z, TOP = 2.0, 6.0, 18.0
INNER = BODY.offset(-WALL, JoinType.Round)
TIP = ext(CS.square((60, 40), True).translate((0, P(0, 112)[1] + 20)), -1, 20)  # solid head tip above y=112px
ring_cut = circ(SC, RING_R + 0.8)

# ---- front shell: z 6..18, plate 16..18 ----
front = ext(BODY, BACK_Z, TOP) - (ext(INNER, BACK_Z - 1, TOP - 2) - TIP)
front -= ext(circ(SC, 16.5), 0, 30)                         # screen window 33 mm
front -= ext(circ(SC, 19.4), TOP - 2 - 1, TOP - 0.8)       # seat for the 38 mm round module
front -= ext(circ(SC, RING_R + 0.2) - circ(SC, 16.5), TOP - 0.6, 30)   # ring recess
for W in (WL, WR):
    front -= ext((W - ring_cut).offset(0.15, JoinType.Round), TOP - 1.0, 30)   # wing pockets
BA, BC, BB = P(113, 302), P(187, 302), P(150, 320)
front -= pill(*BA, 11.8, 5.2, -18, 0, 30)
front -= pill(*BC, 11.8, 5.2, 18, 0, 30)
front -= ext(circ(BB, 4.0, 48), 0, 30)
SCREWS = [P(150, 124), P(76, 250), P(224, 250), P(150, 290)]
for s in SCREWS:
    front += ext(circ(s, 2.9, 40), BACK_Z, TOP - 1)
    front -= ext(circ(s, 0.85, 24), BACK_Z - 1, TOP - 3)    # M2 self-tap pilot
SLOT = P(150, 94)
front -= box(*SLOT, 7.0, 2.6, -1, 30)                      # cord slot through the head
USB = P(150, 350)
front -= box(USB[0], USB[1] + 1, 11, 6, 2.6, 8.1)         # USB-C opening, shared by both halves

# ---- back shell: z 0..6, floor 1.5, lip 6..7 ----
back = ext(BODY, 0, BACK_Z) - (ext(INNER, 1.5, BACK_Z + 1) - TIP)
LIP = INNER.offset(-0.2, JoinType.Round) - INNER.offset(-1.4, JoinType.Round)
LIPC = LIP
for s_ in [P(150, 124), P(76, 250), P(224, 250), P(150, 290)]: LIPC = LIPC - circ(s_, 3.2, 40)
back += ext(LIPC, BACK_Z - 0.5, BACK_Z + 1.2) - TIP
back -= ext(circ(SC, 21), BACK_Z - 0.6, 10) - ext(circ(SC, 1), 0, 0.1) if False else M()
for s in SCREWS:
    back += ext(circ(s, 2.9, 40), 0, BACK_Z)
    back -= ext(circ(s, 1.15, 24), -1, 10)
    back -= ext(circ(s, 2.1, 32), -1, 1.4)                 # counterbore for M2 head
back -= box(*SLOT, 7.0, 2.6, -1, 30)
back -= box(USB[0], USB[1] + 1, 11, 6, 2.6, 8.1)
back -= ext(LIP.offset(0, JoinType.Round) * 0 if False else CS(), 0, 0) if False else M()
SPK = P(150, 150)
for dx in (-2.5, 0, 2.5):
    for dy in (-1.5, 1.5):
        back -= ext(circ((SPK[0] + dx, SPK[1] + dy), 0.75, 16), -1, 3)
# keep lip clear of the USB opening
back -= box(USB[0], USB[1] + 2, 13, 8, BACK_Z - 1, BACK_Z + 2)

# ---- wings, ring, buttons ----
wingL = ext((WL - ring_cut), 0, 2.0)
wingR = ext((WR - ring_cut), 0, 2.0)
ring = ext(circ(SC, RING_R) - circ(SC, 17.2), 0, 1.6).translate((-SC[0], -SC[1], 0))
def btn_pill():
    cap = pill(0, 0, 11.2, 4.6, 0, 1.0, 1.0 + 3.5); fl = pill(0, 0, 13.4, 6.8, 0, 0, 1.0)
    return cap + fl + ext(circ((0, 0), 1.2, 24), -1.5, 0)
def btn_round():
    return ext(circ((0, 0), 3.7, 48), 1.0, 4.5) + ext(circ((0, 0), 4.9, 48), 0, 1.0) + ext(circ((0, 0), 1.2, 24), -1.5, 0)

out = "/tmp/stl/out"; os.makedirs(out, exist_ok=True)
def save(m, name, flip=False):
    if flip: m = m.rotate((180, 0, 0))
    bb = m.bounding_box(); m = m.translate((0, 0, -bb[2]))
    mesh = m.to_mesh(); t = trimesh.Trimesh(mesh.vert_properties[:, :3], mesh.tri_verts)
    t.export(f"{out}/{name}.stl")
    b = t.bounds; print(f"{name:14s} {b[1][0]-b[0][0]:5.1f} x {b[1][1]-b[0][1]:5.1f} x {b[1][2]-b[0][2]:5.1f} mm  watertight={t.is_watertight}  vol={t.volume/1000:.1f}cm3")
    return t
parts = {}
parts['front_shell'] = save(front, "1_front_shell", flip=True)
parts['back_shell'] = save(back, "2_back_shell")
save(wingL, "3_wing_left"); save(wingR, "4_wing_right")
save(ring, "5_screen_ring")
bp = btn_pill(); save(bp + bp.translate((16, 0, 0)) + btn_round().translate((32, 0, 0)), "6_buttons_ACB")
# assembly for preview
asm = {'front': front, 'back': back, 'wl': wingL.translate((0, 0, TOP - 1.0)), 'wr': wingR.translate((0, 0, TOP - 1.0)),
       'ring': ring.translate((SC[0], SC[1], TOP - 0.6)),
       'ba': btn_pill().rotate((0, 0, -18)).translate((BA[0], BA[1], TOP - 3.0)),
       'bc': btn_pill().rotate((0, 0, 18)).translate((BC[0], BC[1], TOP - 3.0)),
       'bb': btn_round().translate((BB[0], BB[1], TOP - 3.0))}
import pickle
pickle.dump({k: (v.to_mesh().vert_properties[:, :3].copy(), v.to_mesh().tri_verts.copy()) for k, v in asm.items()}, open("/tmp/stl/asm.pkl", "wb"))
# clash checks

print("front vol", front.volume(), "front-back", (front - back).volume())
for k in ('wl','wr','ring','ba','bc','bb'):
    print(k, "overlap with front", round((asm[k] - (asm[k] - front)).volume(), 3))
print("screen module (38.6 x 4 mm disc) clash", round((ext(circ(SC,19.3),TOP-2-1-4,TOP-2-0.9)-(ext(circ(SC,19.3),TOP-2-1-4,TOP-2-0.9)-front)).volume(),3))
mod = ext(circ(SC,19.3),TOP-7,TOP-1)
for s in SCREWS: print("boss-screen", round(math.dist(s, SC) - 19.3 - 2.9, 2))
