"""Sculpts the companion robot and writes robot.mesh.

Every part is a signed-distance solid, polygonised with marching cubes,
simplified, then snapped back onto the solid so normals stay perfectly smooth.
Proportions are measured from assets/character/2d/robot-six-poses.png, where
100 reference pixels equal one model unit.

    pip install numpy scipy scikit-image fast-simplification
    python assets/character/robot/build_mesh.py

Geometry is stored in bone-local space. Bone indices must match
src/character/RobotRig.h and material indices must match
src/character/shaders/robot.frag.
"""
import struct
from pathlib import Path

import fast_simplification
import numpy as np
from skimage.measure import marching_cubes

PELVIS, CHEST, HEAD, ANT1, ANT2, EAR_L, EAR_R = range(7)
ARM_L, ARM_R, LEG_L, LEG_R = 7, 20, 33, 36   # upper arm / thigh; children follow
PAD_L, PAD_R, HOLE_L, HOLE_R = 39, 40, 41, 42
CHAIR, BOOK_L, BOOK_R, LAPTOP, LID, BED, BLANKET, CHUTE, WATCH, PAGE, PAGE_TIP = range(43, 54)   # props
SHELL, LIGHT, DARK, HAND, M_HEAD, M_CHEST, M_PELVIS, M_SHIN, M_EAR, BULB, BLACK, BOOT = range(12)
FABRIC, CUSHION, COVER, PAPER, M_LAPTOP, MATTRESS, M_BLANKET, CANOPY, CORD, M_WATCH = range(12, 22)


# ---------------------------------------------------------------- solids
def sellipsoid(p, c, r, n=2.0):
    q = np.abs(p - np.array(c)) / np.array(r)
    return ((q ** n).sum(1) ** (1 / n) - 1) * min(r)

def capsule(p, a, b, ra, rb=None):
    a, b = np.array(a, float), np.array(b, float)
    h = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
    rb = ra if rb is None else rb
    return np.linalg.norm(p - a - h[:, None] * (b - a), axis=1) - (ra + (rb - ra) * h)

def cone_y(p, y0, y1, r0, r1, rnd, zs=1.0):
    """Rounded frustum along y, r0 at y0 and r1 at y1; zs stretches depth."""
    t = np.clip((p[:, 1] - y0) / (y1 - y0), 0, 1)
    rad = np.hypot(p[:, 0], p[:, 2] / zs) - (r0 + (r1 - r0) * t) + rnd
    ax = np.abs(p[:, 1] - (y0 + y1) / 2) - abs(y1 - y0) / 2 + rnd
    return np.minimum(np.maximum(rad, ax), 0) + np.hypot(np.maximum(rad, 0), np.maximum(ax, 0)) - rnd

def disc_x(p, x0, x1, r, rnd):
    return cone_y(p[:, [1, 0, 2]], x0, x1, r, r, rnd)

def rbox(p, c, half, rnd):
    q = np.abs(p - np.array(c)) - np.array(half) + rnd
    return np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(q.max(1), 0) - rnd

def smin(a, b, k):
    h = np.clip(.5 + .5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)

def smax(a, b, k): return -smin(-a, -b, k)
def sstep(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


# ---------------------------------------------------------------- parts
HC = np.array([0, .99, 0])            # head centre in head space

def head(p):
    q = p - HC
    r = np.array([1.13, 1.0, 1.02])
    n = 2.22 + .40 * sstep(.1, -.7, q[:, 1])          # rounder dome, squarer jaw
    a = np.abs(q) / r
    # Visor, crown plate and seams are painted by robot.frag: carving steps
    # this small would only add shading noise at the size he is displayed.
    return (a ** n[:, None]).sum(1) ** (1 / n) - 1

def ear_pad(p): return disc_x(p, -.16, .10, .53, .07)
def ear_cup(p):
    return smax(sellipsoid(p, (.02, 0, 0), (.27, .455, .455), 2.3), -p[:, 0], .04)

def chest(p):
    y = p[:, 1]
    q = p.copy(); q[:, 0] = p[:, 0] / (.84 + .16 * sstep(.05, .45, y))
    d = sellipsoid(q, (0, .40, 0), (.52, .375, .42), 2.6)
    return d
def abdomen(p): return cone_y(p, -.16, .16, .34, .33, .06, .9)
def neck(p): return cone_y(p, .62, .96, .25, .22, .05)

def pelvis(p):
    q = p.copy(); q[:, 0] = p[:, 0] / (.80 + .20 * sstep(-.22, .10, p[:, 1]))
    d = sellipsoid(q, (0, -.02, 0), (.50, .195, .36), 3.2)
    return d

def shoulder(p):
    d = sellipsoid(p, (.02, -.02, 0), (.215, .245, .245), 2.3)
    return smax(d, -(p[:, 1] + .20 - .35 * p[:, 0]), .05)
def armhole(p): return disc_x(p, -.17, -.05, .245, .05)
def upper(p): return cone_y(p, -.46, -.05, .150, .135, .05)
def gauntlet(p): return cone_y(p, -.41, .035, .205, .160, .055)
def cuff(p): return cone_y(p, -.47, -.36, .150, .165, .03)
def palm(p):
    d = rbox(p, (0, -.17, 0), (.185, .155, .105), .09)
    return smin(d, sellipsoid(p, (.10, -.12, .05), (.10, .12, .085)), .06)
F_X = (.135, .047, -.043, -.130); F_LEN = (.125, .140, .130, .105); F_R = (.058, .060, .058, .053)

def thigh(p): return cone_y(p, -.46, .13, .205, .200, .09)
def shin(p): return cone_y(p, -.33, .035, .265, .195, .05, 1.0)
def boot(p):
    d = sellipsoid(p, (0, -.23, .10), (.355, .325, .47), 2.35)
    d = smax(d, -(p[:, 1] + .235), .07)
    return d

ANT = [(0, -.06, 0), (-.015, .07, 0), (-.06, .17, 0), (-.13, .25, 0), (-.20, .31, 0)]
ANT_MID = np.array([-.045, .145, 0])
def stalk(p):
    d = capsule(p, ANT[0], ANT[1], .085, .062)
    for i in range(1, len(ANT) - 1):
        d = smin(d, capsule(p, ANT[i], ANT[i + 1], .062 - .006 * i, .056 - .006 * i), .02)
    return smin(d, sellipsoid(p, (0, .005, 0), (.120, .055, .120), 2.4), .03)   # socket collar
def bulb(p): return np.linalg.norm(p - np.array([-.235, .345, 0]), axis=1) - .155


# ---------------------------------------------------------------- props
# Drawn only while their bone has a size, so they cost nothing when absent.
def chair_frame(p):
    q = p.copy(); q[:, 0] = np.abs(q[:, 0])
    back = rbox(q, (0, .84, -.60), (.80, .72, .19), .17)
    arm = rbox(q, (.80, .50, -.16), (.17, .36, .50), .15)
    base = rbox(q, (0, .22, -.20), (.78, .13, .42), .08)
    return smin(smin(back, arm, .08), base, .06)
def chair_seat(p): return rbox(p, (0, .40, -.14), (.60, .115, .42), .10)
def chair_feet(p):
    q = p.copy(); q[:, 0] = np.abs(q[:, 0]); q[:, 2] = np.abs(q[:, 2] + .22)
    return capsule(q, (.66, .12, .30), (.70, .04, .33), .065, .045)

# Local x runs from the spine to the page edge, z towards the reader's back.
def book_cover(p): return rbox(p, (.25, 0, .02), (.27, .34, .028), .02)
def book_pages(p): return rbox(p, (.235, 0, -.035), (.235, .305, .045), .02)
# One loose sheet, bent between its bound and its free edge while it turns.
def page(p): return rbox(p, (.228, 0, 0), (.228, .298, .009), .008)
def laptop_base(p): return rbox(p, (0, 0, 0), (.52, .035, .32), .03)
def laptop_lid(p): return rbox(p, (0, .33, 0), (.52, .33, .030), .028)

def mattress(p): return rbox(p, (0, .115, 0), (2.12, .125, .86), .11)
def pillow(p):
    return sellipsoid(p, (-1.32, .30, .02), (.74, .20, .70), 2.7)
def blanket(p):
    d = capsule(p, (.42, .56, -.08), (1.50, .46, .02), .70, .52)
    drape = rbox(p, (.98, .24, .0), (1.08, .20, .90), .16)
    return smax(smin(d, drape, .22), -(p[:, 1] - .02), .04)

def canopy(p):
    q = p - np.array([0, 3.05, 0])
    outer = sellipsoid(q, (0, 0, 0), (2.15, 1.50, 1.7))
    shell = np.maximum(outer, -(sellipsoid(q, (0, -.05, 0), (2.08, 1.42, 1.63))))
    scallop = .16 * np.abs(np.sin(4 * np.arctan2(q[:, 2] / 1.7, q[:, 0] / 2.15)))
    return smax(shell, scallop - q[:, 1], .03)
def cords(p):
    d = None
    for i in range(8):
        a = np.pi * i / 4
        c = capsule(p, (0, .05, 0), (2.08 * np.cos(a), 3.10, 1.64 * np.sin(a)), .024)
        d = c if d is None else np.minimum(d, c)
    return d

def watch_band(p):
    return np.maximum(cone_y(p, -.47, -.35, .200, .205, .03), -(np.hypot(p[:, 0], p[:, 2]) - .165))
def watch_face(p): return rbox(p, (0, -.41, .215), (.155, .150, .050), .045)


# ---------------------------------------------------------------- meshing
def mesh(fn, lo, hi, step, tris):
    lo, hi = np.array(lo, float), np.array(hi, float)
    axes = [np.arange(l, h + step, step) for l, h in zip(lo, hi)]
    grid = np.stack(np.meshgrid(*axes, indexing='ij'), -1)
    d = fn(grid.reshape(-1, 3)).reshape(grid.shape[:3])
    v, f, _, _ = marching_cubes(d, 0, spacing=(step,) * 3)
    v = v + lo
    if len(f) > tris:
        v, f = fast_simplification.simplify(v.astype(np.float32), f.astype(np.int32), 1 - tris / len(f))
        v = v.astype(float)
    def grad(x, e=2e-3):
        return np.stack([(fn(x + e * a) - fn(x - e * a)) / (2 * e) for a in np.eye(3)], 1)
    for _ in range(3):
        g = grad(v); v = v - (fn(v) / np.maximum((g * g).sum(1), 1e-6))[:, None] * g
    n = grad(v, 6e-3); n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
    # Wind triangles so that they agree with the outward normals.
    face = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    flip = (face * n[f].sum(1)).sum(1) < 0
    f = f.copy(); f[flip] = f[flip][:, ::-1]
    return v, n, f

def box(c, r, pad=.05): c, r = np.array(c), np.array(r); return c - r - pad, c + r + pad

jobs = []   # (fn, lo, hi, step, tris, [(boneA, boneB, blendFn, material, mirrorX, offset)])
def part(fn, bounds, step, tris, *uses): jobs.append((fn, *bounds, step, tris, uses))
def use(bone, mat, mirror=False, bone2=None, blend=None): return bone, bone2 if bone2 is not None else bone, blend, mat, mirror
def both(l, r, mat): return use(l, mat), use(r, mat, True)

part(head, box((0, .99, 0), (1.2, 1.08, 1.08)), .035, 5200, use(HEAD, M_HEAD))
part(ear_pad, box((0, 0, 0), (.2, .55, .55)), .025, 900, *both(EAR_L, EAR_R, BLACK))
part(ear_cup, box((.12, 0, 0), (.24, .48, .48)), .020, 1200, *both(EAR_L, EAR_R, M_EAR))
part(chest, box((0, .40, 0), (.52, .40, .44)), .022, 2200, use(CHEST, M_CHEST))
part(abdomen, box((0, .1, 0), (.40, .28, .40)), .025, 700, use(CHEST, DARK))
part(neck, box((0, .79, 0), (.27, .20, .27)), .022, 500, use(CHEST, BLACK))
part(pelvis, box((0, 0, 0), (.58, .29, .43)), .022, 2000, use(PELVIS, M_PELVIS))
part(stalk, box((-.1, .12, 0), (.24, .30, .12)), .014, 900,
     use(ANT1, BLACK, False, ANT2, lambda v: sstep(.06, .24, v[:, 1])))
part(bulb, box((-.235, .345, 0), (.16,) * 3), .020, 700, use(ANT2, BULB))
part(shoulder, box((0, 0, 0), (.26, .28, .28)), .018, 900, *both(PAD_L, PAD_R, LIGHT))
part(armhole, box((-.11, 0, 0), (.08, .26, .26)), .018, 500, *both(HOLE_L, HOLE_R, BLACK))
part(upper, box((0, -.25, 0), (.17, .24, .17)), .018, 500, *both(ARM_L, ARM_R, DARK))
part(gauntlet, box((0, -.18, 0), (.22, .24, .22)), .018, 900, *both(ARM_L + 1, ARM_R + 1, LIGHT))
part(cuff, box((0, -.42, 0), (.18, .08, .18)), .018, 300, *both(ARM_L + 1, ARM_R + 1, BLACK))
part(palm, box((0, -.15, 0), (.22, .20, .16)), .018, 900, *both(ARM_L + 2, ARM_R + 2, HAND))
for i in range(4):
    r, l = F_R[i], F_LEN[i]
    for seg, (bone, ln) in enumerate(((3 + 2 * i, l), (4 + 2 * i, l * .8))):
        fn = (lambda ln, r, s: lambda p: capsule(p, (0, 0, 0), (0, -ln, 0), r, r * (.98 if s == 0 else .92)))(ln, r, seg)
        part(fn, box((0, -ln / 2, 0), (r, r + ln / 2, r), .03), .014, 260, *both(ARM_L + bone, ARM_R + bone, HAND))
for bone, ln, r in ((11, .11, .066), (12, .09, .060)):
    fn = (lambda ln, r: lambda p: capsule(p, (0, 0, 0), (0, -ln, 0), r, r * .95))(ln, r)
    part(fn, box((0, -ln / 2, 0), (r, r + ln / 2, r), .03), .014, 260, *both(ARM_L + bone, ARM_R + bone, HAND))
part(thigh, box((0, -.16, 0), (.22, .32, .22)), .022, 700, *both(LEG_L, LEG_R, DARK))
part(shin, box((0, -.15, 0), (.28, .20, .28)), .020, 900, *both(LEG_L + 1, LEG_R + 1, M_SHIN))
part(boot, box((0, -.06, .10), (.37, .20, .49)), .022, 1300, *both(LEG_L + 2, LEG_R + 2, BOOT))

part(chair_frame, box((0, .80, -.28), (1.0, .80, .56)), .040, 2600, use(CHAIR, FABRIC))
part(chair_seat, box((0, .40, -.14), (.62, .13, .44)), .030, 700, use(CHAIR, CUSHION))
part(chair_feet, box((0, .08, -.22), (.78, .12, .42)), .022, 500, use(CHAIR, BLACK))
part(book_cover, box((.25, 0, .02), (.28, .35, .04)), .014, 500, *both(BOOK_L, BOOK_R, COVER))
part(book_pages, box((.235, 0, -.035), (.25, .32, .06)), .014, 400, *both(BOOK_L, BOOK_R, PAPER))
part(page, box((.228, 0, 0), (.23, .30, .01), .02), .009, 700,
     use(PAGE, PAPER, False, PAGE_TIP, lambda v: sstep(.02, .44, v[:, 0])))
part(laptop_base, box((0, 0, 0), (.54, .05, .34)), .016, 500, use(LAPTOP, M_LAPTOP))
part(laptop_lid, box((0, .33, 0), (.54, .35, .04)), .016, 500, use(LID, M_LAPTOP))
part(mattress, box((0, .12, 0), (2.15, .15, .90)), .045, 1100, use(BED, MATTRESS))
part(pillow, box((-1.32, .30, .02), (.78, .24, .74)), .035, 700, use(BED, PAPER))
part(blanket, box((.95, .60, 0), (1.45, .70, .95)), .045, 1500, use(BLANKET, M_BLANKET))
part(canopy, box((0, 3.75, 0), (2.2, .85, 1.75)), .042, 5200, use(CHUTE, CANOPY))
part(cords, box((0, 1.55, 0), (2.15, 1.60, 1.70)), .0245, 2600, use(CHUTE, CORD))
part(watch_band, box((0, -.41, 0), (.22, .08, .22)), .014, 500, use(WATCH, M_WATCH))
part(watch_face, box((0, -.41, .215), (.17, .17, .06)), .012, 500, use(WATCH, M_WATCH))


def main():
    # Deliberately sequential: the simplifier keeps global state.
    built = [mesh(*job[:5]) for job in jobs]
    vertices, indices, ranges, base, count = [], [], [], 0, 0     # ranges: [bone, first index, indices]
    for (v, n, f), job in zip(built, jobs):
        for a, b, blend, mat, mirror in job[5]:
            vv, nn, ff = v.copy(), n.copy(), f
            w = blend(v) if blend else np.zeros(len(v))
            if mirror: vv[:, 0] *= -1; nn[:, 0] *= -1; ff = f[:, ::-1]
            attr = np.zeros((len(v), 4), np.uint8)
            attr[:, 0], attr[:, 1], attr[:, 2], attr[:, 3] = a, b, np.round(w * 255), mat
            rec = np.zeros(len(v), dtype=[('p', '<f4', 3), ('n', '<f4', 3), ('a', 'u1', 4)])
            rec['p'], rec['n'], rec['a'] = vv, nn, attr
            vertices.append(rec); indices.append(ff.astype('<u4').ravel() + base); base += len(v)
            # Everything before the props is one range, then one per prop bone.
            owner = a if a >= CHAIR else 0
            if not ranges or ranges[-1][0] != owner: ranges.append([owner, count, 0])
            ranges[-1][2] += ff.size; count += ff.size
    vb = np.concatenate(vertices).tobytes(); ib = np.concatenate(indices)
    assert base < 65536; ib = ib.astype('<u2')
    out = Path(__file__).with_name('robot.mesh')
    out.write_bytes(struct.pack('<4sIII', b'RBM2', base, ib.size, len(ranges))
                    + np.array(ranges, '<u4').tobytes() + vb + ib.tobytes())
    print(f'{out.name}: {base} vertices, {ib.size // 3} triangles, {len(ranges)} ranges, {out.stat().st_size / 1024:.0f} KiB')

if __name__ == '__main__':
    main()
