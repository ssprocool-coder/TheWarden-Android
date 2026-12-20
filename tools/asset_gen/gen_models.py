#!/usr/bin/env python3
"""TheWarden - procedural low-poly model generator (original geometry, built from primitives).
.wmesh: 'WMS1' u32 vcount u32 icount | vcount*(3 pos,3 normal,2 uv) float32 | icount u16 indices.
Models are authored in metres, origin at floor centre (pickups: object centre), front = +Z."""
import sys, os, struct, math
import numpy as np
OUT = sys.argv[1] if len(sys.argv) > 1 else "../../assets"

# characters.wtex atlas cells (4x2 of 64px): 0 dress 1 skin 2 grey hair 3 wood 4 shirt 5 trousers 6 dark hair 7 metal
def mat_uv(m, u, v):
    cx, cy = (m % 4) * .25, (m // 4) * .5
    return (cx + .02 + u * .21, cy + .03 + v * .44)
DRESS, SKIN, GHAIR, WOOD, SHIRT, PANTS, DHAIR, METAL = range(8)

class M:
    def __init__(s): s.v = []; s.i = []
    def _tri(s, a, b, c, n):
        pa, pb, pc = (np.array(x[0], float) for x in (a, b, c))
        if np.dot(np.cross(pb - pa, pc - pa), n) < 0: b, c = c, b      # CCW seen from outside
        base = len(s.v)
        for p, uv in (a, b, c): s.v.append((*p, *n, *uv))
        s.i += [base, base + 1, base + 2]
    def quad(s, p0, p1, p2, p3, n, uv):
        s._tri((p0, uv[0]), (p1, uv[1]), (p2, uv[2]), n); s._tri((p0, uv[0]), (p2, uv[2]), (p3, uv[3]), n)
    def box(s, c, sz, tile=1.0, mat=None):
        cx, cy, cz = c; hx, hy, hz = sz[0] / 2, sz[1] / 2, sz[2] / 2
        faces = [((1, 0, 0), (hz, hy), lambda a, b: (cx + hx, cy + b, cz + a)),
                 ((-1, 0, 0), (hz, hy), lambda a, b: (cx - hx, cy + b, cz - a)),
                 ((0, 1, 0), (hx, hz), lambda a, b: (cx + a, cy + hy, cz + b)),
                 ((0, -1, 0), (hx, hz), lambda a, b: (cx + a, cy - hy, cz - b)),
                 ((0, 0, 1), (hx, hy), lambda a, b: (cx - a, cy + b, cz + hz)),
                 ((0, 0, -1), (hx, hy), lambda a, b: (cx + a, cy + b, cz - hz))]
        for n, (ha, hb), f in faces:
            pts = [f(-ha, -hb), f(ha, -hb), f(ha, hb), f(-ha, hb)]
            if mat is not None: uv = [mat_uv(mat, u, v) for u, v in ((0, 0), (1, 0), (1, 1), (0, 1))]
            else: uv = [(-ha * tile, -hb * tile), (ha * tile, -hb * tile), (ha * tile, hb * tile), (-ha * tile, hb * tile)]
            s.quad(*pts, np.array(n, float), uv)
    def lathe(s, prof, seg=10, c=(0, 0, 0), axis="y", mat=None, tile=1.0, rx=1.0, rz=1.0):
        rings = [[(r * math.cos(2 * math.pi * k / seg) * rx, h, r * math.sin(2 * math.pi * k / seg) * rz) for k in range(seg)] for r, h in prof]
        def tr(p):
            x, y, z = p
            if axis == "x": x, y, z = y, x, z
            elif axis == "z": x, y, z = x, z, y
            return (x + c[0], y + c[1], z + c[2])
        def sw(n):
            if axis == "x": return np.array([n[1], n[0], n[2]])
            if axis == "z": return np.array([n[0], n[2], n[1]])
            return n
        for ri in range(len(prof) - 1):
            for k in range(seg):
                k2 = (k + 1) % seg
                a, b, cc, d = rings[ri][k], rings[ri][k2], rings[ri + 1][k2], rings[ri + 1][k]
                mid = np.array([(a[0] + cc[0]) / 2, 0, (a[2] + cc[2]) / 2]); nrm = mid / (np.linalg.norm(mid) + 1e-9)
                dr = prof[ri + 1][0] - prof[ri][0]; dh = prof[ri + 1][1] - prof[ri][1]
                n = np.array([nrm[0] * dh, -dr, nrm[2] * dh]); n = n / (np.linalg.norm(n) + 1e-9)
                if mat is not None: uv = [mat_uv(mat, k / seg, 0), mat_uv(mat, (k + 1) / seg, 0), mat_uv(mat, (k + 1) / seg, 1), mat_uv(mat, k / seg, 1)]
                else: uv = [(k / seg * tile * 3, prof[ri][1] * tile), ((k + 1) / seg * tile * 3, prof[ri][1] * tile), ((k + 1) / seg * tile * 3, prof[ri + 1][1] * tile), (k / seg * tile * 3, prof[ri + 1][1] * tile)]
                s.quad(tr(a), tr(b), tr(cc), tr(d), sw(n), uv)
        for ring, h, sgn, ridx in ((rings[0], prof[0][1], -1, 0), (rings[-1], prof[-1][1], 1, -1)):
            if prof[ridx][0] < 1e-3: continue
            n = sw(np.array([0, sgn, 0], float)); uvm = mat_uv(mat, .5, .5) if mat is not None else (.5, .5)
            for k in range(seg):
                s._tri((tr((0, h, 0)), uvm), (tr(ring[k]), uvm), (tr(ring[(k + 1) % seg]), uvm), n)
    def cyl(s, c, r, h, seg=10, axis="y", mat=None, tile=1.0):
        s.lathe([(r, -h / 2), (r, h / 2)], seg, c, axis, mat, tile)
    def sph(s, c, r, seg=10, mat=None, sy=1.0, sx=1.0, sz=1.0):
        prof = [(max(r * math.cos(-math.pi / 2 + math.pi * k / 6), 0.0001), r * math.sin(-math.pi / 2 + math.pi * k / 6)) for k in range(7)]
        n0 = len(s.v); s.lathe(prof, seg, (0, 0, 0), "y", mat)
        for j in range(n0, len(s.v)):
            x, y, z, nx, ny, nz, u, v = s.v[j]; s.v[j] = (x * sx + c[0], y * sy + c[1], z * sz + c[2], nx, ny, nz, u, v)
    def torus(s, c, R, r, seg=14, side=6, mat=None):
        def P(ii, jj):
            u = 2 * math.pi * ii / seg; v = 2 * math.pi * jj / side
            return ((R + r * math.cos(v)) * math.cos(u) + c[0], r * math.sin(v) + c[1], (R + r * math.cos(v)) * math.sin(u) + c[2])
        for i in range(seg):
            for j in range(side):
                a, b, cc, d = P(i, j), P(i + 1, j), P(i + 1, j + 1), P(i, j + 1)
                ctr = np.array([R * math.cos(2 * math.pi * (i + .5) / seg), 0, R * math.sin(2 * math.pi * (i + .5) / seg)])
                n = (np.array(a) + np.array(cc)) / 2 - np.array(c) - ctr; n = n / (np.linalg.norm(n) + 1e-9)
                uvs = [mat_uv(mat, .5, .5)] * 4 if mat is not None else [(i / seg, j / side), ((i + 1) / seg, j / side), ((i + 1) / seg, (j + 1) / side), (i / seg, (j + 1) / side)]
                s.quad(a, b, cc, d, n, uvs)
    def save(s, name):
        assert len(s.v) < 65535
        p = os.path.join(OUT, "models", name + ".wmesh"); os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "wb") as f:
            f.write(b"WMS1" + struct.pack("<II", len(s.v), len(s.i)))
            f.write(np.array(s.v, "<f4").tobytes()); f.write(np.array(s.i, "<u2").tobytes())
        return len(s.v), len(s.i)

models = {}
def model(f): models[f.__name__] = f; return f

@model
def desk_set():
    m = M(); m.box((0, .72, -.1), (.9, .05, .6)); m.box((0, .45, -.38), (.8, .5, .03))
    for x in (-.4, .4):
        for z in (-.35, .15): m.box((x, .35, z), (.05, .7, .05))
    m.box((0, .28, -.1), (.8, .03, .5))
    m.box((0, .42, .65), (.4, .04, .4)); m.box((0, .75, .83), (.4, .4, .04))
    for x in (-.17, .17):
        for z in (.47, .83): m.box((x, .2, z), (.04, .4, .04))
    return m
@model
def teacher_desk():
    m = M(); m.box((0, .76, 0), (1.6, .06, .8)); m.box((-.7, .38, 0), (.16, .76, .76)); m.box((.7, .38, 0), (.16, .76, .76)); m.box((0, .45, -.36), (1.3, .6, .05)); m.box((.55, .79, .1), (.3, .03, .4))
    return m
@model
def bed():
    m = M()
    for x in (-.45, .45):
        for z in (-.9, .9): m.box((x, .2, z), (.05, .4, .05))
    m.box((0, .42, 0), (.9, .06, 1.95)); m.box((0, .5, 0), (.84, .1, 1.8)); m.box((0, .6, -.75), (.5, .1, .3))
    return m
@model
def toilet():
    m = M(); m.lathe([(.18, 0), (.2, .25), (.22, .42)], 10, (0, 0, .1), rz=1.2); m.box((0, .65, -.2), (.4, .5, .18)); m.box((0, .44, .12), (.4, .05, .5))
    return m
@model
def sink():
    m = M(); m.box((0, .8, 0), (.6, .12, .45)); m.box((0, .38, -.12), (.12, .76, .12)); m.cyl((0, .98, -.15), .025, .2, 6); m.box((0, 1.2, -.22), (.5, .55, .03))
    return m
@model
def shelf():
    m = M()
    for x in (-.6, .6):
        for z in (-.18, .18): m.box((x, 1.0, z), (.05, 2.0, .05))
    for y in (.1, .6, 1.1, 1.6, 1.95): m.box((0, y, 0), (1.25, .04, .42))
    m.box((-.25, .75, 0), (.3, .25, .3)); m.box((.3, 1.28, 0), (.4, .3, .3)); m.box((-.3, 1.75, 0), (.35, .22, .3)); m.box((.35, .25, 0), (.3, .25, .3))
    return m
@model
def crate():
    m = M(); m.box((0, .3, 0), (.6, .6, .6))
    for y in (.02, .58): m.box((0, y, 0), (.64, .06, .64))
    for x in (-.29, .29):
        for z in (-.29, .29): m.box((x, .3, z), (.06, .62, .06))
    return m
@model
def barrel():
    m = M(); m.lathe([(.26, 0), (.3, .2), (.3, .7), (.26, .9)], 12)
    for y in (.15, .75): m.lathe([(.305, y - .02), (.305, y + .02)], 12)
    return m
@model
def locker():
    m = M(); m.box((0, .95, 0), (.8, 1.9, .7)); m.box((0, 1.52, .355), (.5, .3, .02)); m.box((.3, 1.0, .36), (.04, .16, .03)); m.box((0, 1.98, 0), (.82, .04, .72)); m.box((0, .5, .355), (.7, .02, .02))
    for k in range(5): m.box((0, 1.42 + k * .04, .36), (.46, .015, .02))
    return m
@model
def terminal():
    m = M(); m.box((0, .5, 0), (.8, 1.0, .4)); m.box((0, 1.1, .05), (.7, .5, .3)); m.box((0, .78, .22), (.6, .05, .08))
    for k in range(4): m.box((-.24 + k * .16, .62, .205), (.08, .06, .02))
    return m
@model
def terminal_screen():
    m = M(); m.box((0, 1.12, .206), (.55, .34, .01)); return m
@model
def lamp():
    m = M(); m.box((0, .0, 0), (.9, .08, .22)); m.box((0, -.05, 0), (.8, .02, .16)); m.cyl((.3, .1, 0), .015, .2, 4); m.cyl((-.3, .1, 0), .015, .2, 4)
    return m
@model
def door_leaf():
    m = M(); m.box((0, 1.1, 0), (1.4, 2.2, .1)); m.box((.5, 1.05, .08), (.08, .08, .08)); m.box((.5, 1.05, -.08), (.08, .08, .08)); m.box((.5, 1.05, .0), (.04, .04, .22))
    return m
@model
def door_frame():
    m = M(); m.box((-.76, 1.1, 0), (.12, 2.2, .34)); m.box((.76, 1.1, 0), (.12, 2.2, .34)); m.box((0, 2.26, 0), (1.64, .12, .34)); m.box((0, 3.15, 0), (1.64, 1.7, .3))
    return m
@model
def cell_bars():
    m = M(); m.box((0, 2.15, 0), (1.4, .08, .08)); m.box((0, .1, 0), (1.4, .08, .08)); m.box((0, 1.1, 0), (1.4, .06, .06))
    for k in range(10): m.cyl((-.63 + k * .14, 1.1, 0), .02, 2.2, 6)
    m.box((.55, 1.0, .05), (.12, .2, .08))
    return m
@model
def window_pane():
    m = M(); m.box((0, 0, 0), (1.5, 1.3, .06), tile=.66)
    return m
@model
def blackboard():
    m = M(); m.box((0, 0, 0), (3.2, 1.2, .05), tile=.31)
    return m
@model
def bench():
    m = M(); m.box((0, .45, 0), (1.6, .06, .4))
    for x in (-.7, .7): m.box((x, .22, 0), (.06, .44, .36))
    return m
@model
def tree():
    m = M(); m.lathe([(.28, 0), (.2, 2.0), (.1, 3.2)], 8)
    for r, h in ((1.6, 2.4), (1.2, 3.4), (.7, 4.3)): m.sph((0, h, 0), r, 8, sy=.8)
    return m
@model
def pk_key():
    m = M(); m.torus((-.09, 0, 0), .05, .016, 10, 5); m.box((.05, 0, 0), (.22, .026, .026)); m.box((.12, -.03, 0), (.025, .04, .026)); m.box((.07, -.03, 0), (.025, .04, .026))
    return m
@model
def pk_fuse():
    m = M(); m.cyl((0, 0, 0), .035, .16, 8, "x"); m.cyl((.09, 0, 0), .04, .02, 8, "x"); m.cyl((-.09, 0, 0), .04, .02, 8, "x")
    return m
@model
def pk_battery():
    m = M(); m.cyl((0, 0, 0), .05, .14, 8, "x"); m.cyl((.08, 0, 0), .02, .03, 8, "x")
    return m
@model
def pk_valve():
    m = M(); m.torus((0, 0, 0), .11, .014, 14, 5); m.cyl((0, 0, 0), .02, .05, 6, "z")
    for k in range(4):
        a = k * math.pi / 2; m.box((.055 * math.cos(a), .055 * math.sin(a), 0), (.11 if k % 2 == 0 else .02, .02 if k % 2 == 0 else .11, .018))
    return m
@model
def pk_card():
    m = M(); m.box((0, 0, 0), (.17, .105, .008)); m.box((0, .02, .005), (.17, .02, .002))
    return m
@model
def pk_flashlight():
    m = M(); m.cyl((-.03, 0, 0), .022, .2, 8, "x"); m.lathe([(.022, 0), (.04, .07)], 8, (.07, 0, 0), "x")
    return m
@model
def pk_note():
    m = M(); m.box((0, 0, 0), (.15, .004, .21))
    return m
@model
def pk_wire():
    m = M(); m.torus((0, 0, 0), .07, .015, 12, 5); m.torus((0, .03, 0), .06, .015, 12, 5)
    return m
@model
def granny_body():
    m = M()
    m.lathe([(.30, 0.34), (.27, .55), (.2, .8), (.17, 1.0)], 12, mat=DRESS)
    m.lathe([(.17, 1.0), (.2, 1.18), (.12, 1.3)], 10, (0, 0, .06), mat=DRESS)
    m.box((0, 1.12, -.1), (.46, .3, .06), mat=GHAIR)
    m.sph((0, 1.5, .14), .12, 10, mat=SKIN, sy=1.15); m.sph((0, 1.57, .1), .125, 10, mat=GHAIR, sy=.8); m.sph((0, 1.62, .0), .07, 8, mat=GHAIR)
    m.box((0, 1.47, .255), (.03, .06, .04), mat=SKIN)
    m.box((-.045, 1.52, .245), (.035, .02, .02), mat=DHAIR); m.box((.045, 1.52, .245), (.035, .02, .02), mat=DHAIR)
    m.cyl((0, 1.33, .1), .05, .1, 8, mat=SKIN)
    return m
@model
def granny_arm():
    m = M(); m.box((0, -.2, 0), (.1, .4, .1), mat=DRESS); m.box((0, -.46, 0), (.08, .12, .08), mat=SKIN); m.sph((0, -.54, 0), .05, 8, mat=SKIN)
    return m
@model
def granny_leg():
    m = M(); m.box((0, -.2, 0), (.11, .4, .11), mat=SKIN); m.box((0, -.45, .04), (.12, .08, .2), mat=WOOD)
    return m
@model
def bat():
    m = M(); m.lathe([(.022, 0), (.025, .2), (.045, .55), (.05, .75)], 8, mat=WOOD)
    for k in range(3): m.box((0, .6 + k * .05, .05), (.012, .012, .012), mat=METAL)
    return m
@model
def student():
    m = M()
    m.box((0, .55, 0), (.34, .5, .2), mat=SHIRT); m.box((-.08, .15, 0), (.12, .3, .13), mat=PANTS); m.box((.08, .15, 0), (.12, .3, .13), mat=PANTS)
    m.box((-.22, .58, 0), (.09, .42, .09), mat=SHIRT); m.box((.22, .58, 0), (.09, .42, .09), mat=SHIRT)
    m.sph((0, 1.05, 0), .14, 10, mat=SKIN, sy=1.1); m.sph((0, 1.12, -.02), .15, 10, mat=DHAIR, sy=.75)
    m.box((-.08, .03, .04), (.11, .06, .18), mat=WOOD); m.box((.08, .03, .04), (.11, .06, .18), mat=WOOD)
    return m
@model
def player_arm():     # first-person view model, +Z forward
    m = M()
    m.box((0, 0, -.18), (.09, .09, .34), mat=SHIRT); m.sph((0, 0, .02), .055, 8, mat=SKIN, sx=1.0, sy=.8, sz=1.2)
    m.cyl((0, .0, .13), .032, .2, 10, "z", mat=METAL); m.lathe([(.032, 0), (.05, .07)], 10, (0, 0, .23), "z", mat=METAL); m.cyl((0, 0, .31), .042, .005, 10, "z", mat=SKIN)
    return m

def main():
    tot = 0
    for name, f in models.items():
        nv, ni = f().save(name); tot += nv * 32 + ni * 2
    print(len(models), "models,", tot, "bytes")
if __name__ == "__main__": main()
