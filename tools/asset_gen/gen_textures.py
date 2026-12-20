#!/usr/bin/env python3
"""TheWarden - procedural texture + UI generator.  Everything here is original work
(generated from code, no third-party art).  Output: ETC2-compressed .wtex files.
Usage: python3 gen_textures.py <assets_dir>"""
import sys, os, struct
import numpy as np
from scipy.ndimage import zoom, gaussian_filter
from PIL import Image, ImageDraw, ImageFilter
import etcpak

OUT = sys.argv[1] if len(sys.argv) > 1 else "../../assets"
R = np.random.default_rng(1987)
N = 256

# ── .wtex container: 'WTX1' u16 w u16 h u8 fmt(0=ETC2_RGB8,1=ETC2_RGBA8) u8 mips, then per mip u32 size + blocks
def save_wtex(path, img, mips=True, alpha=False):
    img = np.clip(img, 0, 1)
    a8 = (img * 255 + .5).astype(np.uint8)
    if a8.shape[2] == 3:
        a8 = np.dstack([a8, np.full(a8.shape[:2], 255, np.uint8)])
    pil = Image.fromarray(a8, "RGBA")
    levels = []
    w, h = pil.size
    cur = pil
    while True:
        levels.append(cur)
        if not mips or w <= 4 or h <= 4: break
        w //= 2; h //= 2
        cur = cur.resize((w, h), Image.BOX)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(b"WTX1" + struct.pack("<HHBB", pil.size[0], pil.size[1], 1 if alpha else 0, len(levels)))
        for lv in levels:
            data = lv.tobytes()
            blk = (etcpak.compress_etc2_rgba if alpha else etcpak.compress_etc2_rgb)(data, lv.size[0], lv.size[1])
            f.write(struct.pack("<I", len(blk))); f.write(blk)
    return os.path.getsize(path)

# ── tileable noise
def tn(cells, seed=None, n=N):
    g = R.random((cells, cells))
    return zoom(g, n / cells, order=3, mode="grid-wrap")[:n, :n]
def fbm(base=4, octs=5, n=N, gain=.5):
    t = np.zeros((n, n)); a = 1; tot = 0
    for o in range(octs):
        t += a * tn(min(base * 2**o, n // 2), n=n); tot += a; a *= gain
    t /= tot
    return (t - t.min()) / (t.max() - t.min() + 1e-9)
def tint(g, lo, hi):
    lo = np.array(lo, float); hi = np.array(hi, float)
    return lo + (hi - lo) * g[..., None]
def blur_wrap(a, s): return gaussian_filter(a, s, mode="wrap")
def grain(n=N, s=0.04): return (R.random((n, n)) - .5) * s
def crack(n=N, count=3):
    im = Image.new("L", (n, n), 0); d = ImageDraw.Draw(im)
    for _ in range(count):
        x, y = R.integers(0, n, 2); ang = R.random() * 6.28
        for _ in range(R.integers(30, 70)):
            ang += (R.random() - .5) * .9; nx = x + np.cos(ang) * 4; ny = y + np.sin(ang) * 4
            d.line([(x, y), (nx, ny)], fill=255, width=1); x, y = nx, ny
    return np.array(im.filter(ImageFilter.GaussianBlur(.7))) / 255.0

def plaster():
    b = fbm(3, 6); fine = fbm(32, 2)
    img = tint(b, (.46, .43, .36), (.66, .62, .52))
    stain = np.clip(fbm(2, 3) - .55, 0, 1) * 2.2
    img *= (1 - .45 * stain[..., None] * np.array([.7, .8, 1.0]))
    img *= (.94 + .12 * fine[..., None]) 
    c = crack(count=2); img *= (1 - .6 * c[..., None])
    return img + grain()[..., None]
def plaster_dark():
    return plaster() * np.array([.82, .72, .62])
def concrete_wall():
    b = fbm(4, 6); img = tint(b, (.30, .31, .32), (.52, .53, .53))
    bl = np.ones((N, N)); 
    for k in range(0, N, 64): bl[k:k+2, :] = .45
    for r, k0 in enumerate(range(0, N, 64)):
        off = 0 if r % 2 == 0 else 64
        for x in range(off, N + off, 128): bl[k0:k0+64, x % N:(x % N)+2] = .45
    img *= bl[..., None]
    img *= (1 - .5 * (np.clip(fbm(3, 4) - .5, 0, 1) * 2)[..., None] * np.array([.5, .7, 1]))
    return img + grain(s=.06)[..., None]
def concrete_floor():
    b = fbm(4, 6); img = tint(b, (.26, .26, .27), (.46, .46, .46))
    img *= (1 - .55 * crack(count=4)[..., None])
    oil = np.clip(blur_wrap(fbm(2, 3), 6) - .55, 0, 1) * 3
    img *= (1 - .5 * oil[..., None])
    return img + grain(s=.07)[..., None]
def wood_floor():
    img = np.zeros((N, N, 3)); pw = 32
    for i in range(N // pw):
        tone = .8 + .35 * R.random(); sh = R.integers(0, N)
        yy = np.arange(N)[:, None]; xx = np.arange(pw)[None, :]
        g = .5 + .5 * np.sin((yy + sh) * .045 + 3 * np.sin(xx * .08 + i)) + (R.random((N, pw)) - .5) * .25
        plank = tint(np.clip(g, 0, 1), (.20, .12, .07), (.40, .26, .14)) * tone
        plank[:, :2] *= .35; img[:, i*pw:(i+1)*pw] = plank
    for _ in range(6):                        # butt joints
        x = R.integers(0, N // pw) * pw; y = R.integers(0, N); img[y:y+2, x:x+pw] *= .3
    img *= (.85 + .3 * fbm(8, 3)[..., None])
    return img
def wood_dark():
    yy = np.arange(N)[:, None]; xx = np.arange(N)[None, :]
    g = .5 + .5 * np.sin(xx * .09 + 5 * fbm(3, 3) + .6 * np.sin(yy * .02)); g = g * .6 + fbm(24, 2) * .4
    img = tint(np.clip(g, 0, 1), (.12, .07, .04), (.30, .19, .10))
    return img + grain(s=.05)[..., None]
def door_wood():
    img = wood_dark() * 1.15
    # panels
    for (x0, y0, x1, y1) in [(40, 30, 216, 120), (40, 136, 216, 226)]:
        img[y0:y1, x0:x0+4] *= .45; img[y0:y1, x1-4:x1] *= 1.3
        img[y0:y0+4, x0:x1] *= .45; img[y1-4:y1, x0:x1] *= 1.3
    img[0:4] *= .5; img[:, :4] *= .5; img[:, -4:] *= .5
    return img
def tile_floor():
    img = np.zeros((N, N, 3)); s = 64
    for i in range(4):
        for j in range(4):
            c = (.58, .56, .48) if (i + j) % 2 == 0 else (.18, .20, .19)
            img[i*s:(i+1)*s, j*s:(j+1)*s] = np.array(c) * (.85 + .3 * R.random())
    img[::s, :] *= .3; img[:, ::s] *= .3
    img *= (.7 + .5 * fbm(4, 5)[..., None]) * np.array([1, 1, .95])
    img *= (1 - .6 * (np.clip(fbm(3, 4) - .6, 0, 1) * 2.5)[..., None])
    return img * .75
def tile_wall():
    img = np.zeros((N, N, 3)); s = 32
    for i in range(N // s):
        for j in range(N // s):
            img[i*s:(i+1)*s, j*s:(j+1)*s] = np.array((.62, .68, .66)) * (.88 + .18 * R.random())
    img[::s, :] *= .35; img[:, ::s] *= .35
    drip = np.clip(fbm(6, 4) - .5, 0, 1) * 2
    img *= (1 - .6 * drip[..., None] * np.array([.6, .5, 1]))
    return img * .8
def ceiling():
    img = np.ones((N, N, 3)) * np.array((.55, .54, .50)); s = 128
    img *= (.8 + .4 * fbm(24, 3)[..., None])
    img[::s, :] *= .3; img[:, ::s] *= .3; img[1::s, :] *= .6; img[:, 1::s] *= .6
    img *= (1 - .55 * (np.clip(fbm(2, 3) - .5, 0, 1) * 2.4)[..., None] * np.array([.6, .7, 1]))
    return img * .7
def metal_panel():
    b = fbm(24, 3); img = tint(b, (.22, .24, .26), (.40, .42, .44))
    img += (np.clip(np.sin(np.arange(N)[None, :] * .8), 0, 1) * .03 * R.random((N, 1)))[..., None]
    for s in (0, 128):
        img[s:s+3, :] *= .35; img[:, s:s+3] *= .35
    for y in (14, 114, 142, 242):
        for x in (14, 114, 142, 242):
            yy, xx = np.ogrid[:N, :N]; m = (yy - y)**2 + (xx - x)**2 < 16
            img[m] = np.array((.55, .55, .56))
    rust = np.clip(fbm(5, 5) - .52, 0, 1) * 2.4
    img = img * (1 - rust[..., None]) + rust[..., None] * np.array((.45, .2, .08)) * (.6 + .6 * fbm(32, 2)[..., None])
    return img
def rust_metal():
    b = fbm(6, 6); rust = np.clip(fbm(4, 5) * 1.3 - .25, 0, 1)
    img = tint(b, (.2, .2, .22), (.35, .35, .38)) * (1 - rust[..., None]) + rust[..., None] * tint(b, (.30, .13, .05), (.55, .26, .09))
    return img + grain(s=.06)[..., None]
def grass():
    b = fbm(8, 6); img = tint(b, (.05, .09, .03), (.16, .24, .08))
    d = fbm(3, 3); img = img * (1 - .5 * np.clip(d - .55, 0, 1)[..., None] * 2) + (np.clip(d - .55, 0, 1)[..., None] * 1.2) * np.array((.18, .13, .08)) * .5
    return img * (.85 + .3 * fbm(64, 2)[..., None])
def bark():
    yy = np.arange(N)[:, None]; xx = np.arange(N)[None, :]
    g = .5 + .5 * np.sin(xx * .35 + 6 * fbm(4, 3)) ; g = g * .5 + fbm(12, 4) * .5
    return tint(g, (.07, .05, .04), (.22, .16, .11))
def window():
    img = np.zeros((N, N, 3)); sky = np.linspace(0, 1, N)[:, None] * np.ones((1, N))
    img[:] = tint(sky, (.02, .03, .07), (.06, .08, .16))
    yy, xx = np.ogrid[:N, :N]
    m = (yy - 60)**2 + (xx - 170)**2 < 18**2; img[m] = np.array((.9, .92, 1.0)) * .8   # moon
    h = blur_wrap(m.astype(float), 14)[..., None] * np.array((.2, .22, .3)); img += h
    for k in range(3, N, 22): img[k:k+4, :] *= .25                                      # blinds
    for (a, b_) in [(0, 10), (N - 10, N)]: img[:, a:b_] = np.array((.25, .2, .15)); img[a:b_, :] = np.array((.25, .2, .15))
    img[N//2-4:N//2+4, :] = np.array((.22, .17, .12)); img[:, N//2-4:N//2+4] = np.array((.22, .17, .12))
    return img * np.array((1, 1, 1)) + grain(s=.03)[..., None]
def blackboard():
    img = tint(fbm(6, 4), (.04, .07, .06), (.10, .14, .12))
    img += blur_wrap(np.clip(fbm(3, 3) - .5, 0, 1), 3)[..., None] * .25   # chalk dust
    for y in (60, 110, 160):
        for x in range(30, 220, 9):
            if R.random() > .35: img[y:y+2, x:x+R.integers(3, 8)] += .5
    img[:8, :] = (.25, .15, .08); img[-8:, :] = (.25, .15, .08); img[:, :8] = (.25, .15, .08); img[:, -8:] = (.25, .15, .08)
    return img

# ── character atlas 256x128: 4x2 cells of 64px.  cells: 0 dress 1 skin 2 grey-hair 3 wood/leather
#                                                    4 shirt 5 trousers 6 dark-hair 7 metal
def characters():
    W, H = 256, 128
    img = np.zeros((H, W, 3))
    def cell(i, base, var, pat=None):
        cx, cy = (i % 4) * 64, (i // 4) * 64
        t = zoom(R.random((8, 8)), 8, order=3, mode="grid-wrap")[:64, :64]
        c = np.array(base) * (1 - var + 2 * var * t[..., None])
        if pat is not None: c = pat(c)
        img[cy:cy+64, cx:cx+64] = c
    def floral(c):
        for _ in range(26):
            y, x = R.integers(0, 64, 2); yy, xx = np.ogrid[:64, :64]
            m = (yy - y)**2 + (xx - x)**2 < 6; c[m] = c[m] * .5 + np.array((.28, .08, .1)) * .5
        return c
    def knit(c): c[::3, :] *= .85; c[:, ::3] *= .9; return c
    def wrinkle(c):
        for y in (14, 30, 46): c[y:y+1, :] *= .7
        return c
    cell(0, (.10, .09, .11), .25, lambda c: floral(c))
    cell(1, (.62, .46, .38), .08, wrinkle)
    cell(2, (.60, .60, .62), .22)
    cell(3, (.34, .20, .09), .18, lambda c: (c.__setitem__((slice(None), slice(None, None, 6)), c[:, ::6] * .6) or c))
    cell(4, (.22, .28, .42), .10, knit)
    cell(5, (.14, .15, .20), .10, knit)
    cell(6, (.07, .05, .04), .20)
    cell(7, (.45, .46, .48), .12)
    return img

# ═════════ UI ═════════
def menu_bg():
    W, H = 512, 1024
    y = np.linspace(0, 1, H)[:, None]; x = np.linspace(-1, 1, W)[None, :]
    img = np.zeros((H, W, 3))
    # one-point-perspective corridor: vanishing point near (0, .46)
    vx, vy = 0, .46
    depth = 1 / (np.abs(y - vy) * 2.2 + np.abs(x - vx) * .9 + .12)
    depth = depth / depth.max()
    wallv = np.clip(np.abs(x) * 1.0, 0, 1)
    base = .05 + .30 * depth ** 1.3
    img[:] = base[..., None] * np.array((1.0, .72, .55))
    # floor planks / ceiling lines converging
    ang = (x - vx) / (np.abs(y - vy) + .02)
    lines = (np.abs(np.sin(ang * 5)) < .06).astype(float)
    img *= (1 - .5 * lines[..., None] * ((np.abs(y - vy) > .08)[..., None]))
    # far door with red glow
    dx, dy = 0, vy
    g = np.exp(-(((x - dx) / .18)**2 + ((y - dy) / .09)**2))
    img += g[..., None] * np.array((.55, .05, .04))
    door = (np.abs(x) < .09) & (y > vy - .06) & (y < vy + .08)
    img[door] = np.array((.02, .0, .0))
    # hanging lamp cone
    cone = np.clip(1 - np.abs(x) / (.05 + y * .6), 0, 1) * (y < .3) * np.clip(.3 - y, 0, 1)
    img += cone[..., None] * np.array((.35, .28, .15)) * .8
    # fog + noise + vignette
    n = zoom(R.random((16, 8)), (H / 16, W / 8), order=3)[:H, :W]
    img += (n[..., None] - .5) * .05 * np.array((1, .9, .9))
    v = 1 - .85 * (x**2 * .7 + (y - .5)**2 * 1.4)
    img *= np.clip(v, 0, 1)[..., None]
    # film grain
    img += (R.random((H, W, 1)) - .5) * .03
    return np.clip(img, 0, 1)

def metal_ui(w, h, seed_off=0, edge=(.55, .12, .10)):
    ys, xs = np.mgrid[0:h, 0:w]
    n = zoom(R.random((h // 8 + 1, w // 8 + 1)), 8, order=3)[:h, :w]
    img = np.zeros((h, w, 4)); base = .14 + .14 * n
    img[..., 0] = base * 1.0; img[..., 1] = base * .95; img[..., 2] = base * 1.05; img[..., 3] = 1
    # brushed horizontal streaks
    img[..., :3] *= (.92 + .16 * R.random((h, 1, 1)))
    # bevel
    b = 3
    img[:b, :, :3] += .22; img[:, :b, :3] += .15; img[-b:, :, :3] *= .35; img[:, -b:, :3] *= .45
    # worn red edge line
    e = np.array(edge)
    for k in (b + 2, b + 3): 
        img[k, b+2:-b-2, :3] = e; img[h-1-k, b+2:-b-2, :3] = e * .6
        img[b+2:-b-2, k, :3] = e * .8; img[b+2:-b-2, w-1-k, :3] = e * .6
    # rivets
    for (x, y) in [(12, h // 2), (w - 13, h // 2)]:
        yy, xx = np.ogrid[:h, :w]; m = (yy - y)**2 + (xx - x)**2 < 9
        img[m, :3] = .5
    # rust blotches
    r = zoom(R.random((h // 16 + 2, w // 16 + 2)), 16, order=3)[:h, :w]; r = np.clip(r - .6, 0, 1) * 2
    img[..., :3] = img[..., :3] * (1 - r[..., None] * .6) + r[..., None] * np.array((.3, .12, .05)) * .6
    # rounded corner alpha
    rad = 6
    for (cx, cy) in [(rad, rad), (w - 1 - rad, rad), (rad, h - 1 - rad), (w - 1 - rad, h - 1 - rad)]:
        yy, xx = np.ogrid[:h, :w]
        qx = (xx < rad) if cx == rad else (xx > w - 1 - rad); qy = (yy < rad) if cy == rad else (yy > h - 1 - rad)
        out = qx & qy & (((xx - cx)**2 + (yy - cy)**2) > rad * rad)
        img[out, 3] = 0
    return np.clip(img, 0, 1)

def panel_ui():
    img = metal_ui(256, 256, edge=(.45, .35, .15)); img[..., :3] *= .6
    # paper-ish darker inside + stains
    return img

# icon atlas 512x256: 8 cols x 4 rows of 64px, drawn at 4x then reduced
S = 4
def icon_atlas():
    W, H = 512, 256
    big = Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    def C(c): return tuple(int(v * 255) for v in c) + (255,)
    def ci(i):
        return (i % 8) * 64 * S, (i // 8) * 64 * S
    def circle(cx, cy, r, f): d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=f)
    def key(i, col):
        ox, oy = ci(i); u = S
        circle(ox + 20*u, oy + 22*u, 11*u, C(col)); circle(ox + 20*u, oy + 22*u, 5*u, (0, 0, 0, 0))
        d.rectangle([ox + 28*u, oy + 20*u, ox + 56*u, oy + 25*u], fill=C(col))
        d.rectangle([ox + 46*u, oy + 25*u, ox + 50*u, oy + 36*u], fill=C(col)); d.rectangle([ox + 54*u, oy + 25*u, ox + 58*u, oy + 32*u], fill=C(col))
        d.rectangle([ox + 12*u, oy + 38*u, ox + 52*u, oy + 52*u], fill=(20, 18, 16, 200))
        d.rectangle([ox + 14*u, oy + 41*u, ox + 14*u + int(38*u*.9), oy + 49*u], fill=C(col))     # colour tag
    cols = [(.9, .2, .2), (.9, .6, .15), (.3, .7, .3), (.3, .6, .95), (.8, .3, .9), (.95, .9, .35)]
    for i, c in enumerate(cols): key(i, c)
    # 6 fuse
    ox, oy = ci(6); u = S
    d.rounded_rectangle([ox + 22*u, oy + 14*u, ox + 42*u, oy + 50*u], 4*u, fill=C((.75, .85, .9)), outline=(30, 40, 50, 255), width=2*u)
    d.rectangle([ox + 18*u, oy + 8*u, ox + 46*u, oy + 14*u], fill=C((.7, .7, .72))); d.rectangle([ox + 18*u, oy + 50*u, ox + 46*u, oy + 56*u], fill=C((.7, .7, .72)))
    d.line([ox + 32*u, oy + 18*u, ox + 32*u, oy + 46*u], fill=C((.9, .5, .2)), width=2*u)
    # 7 battery
    ox, oy = ci(7)
    d.rounded_rectangle([ox + 14*u, oy + 20*u, ox + 50*u, oy + 46*u], 4*u, fill=C((.25, .6, .3)), outline=(10, 30, 15, 255), width=2*u)
    d.rectangle([ox + 50*u, oy + 28*u, ox + 56*u, oy + 38*u], fill=C((.8, .8, .8)))
    d.polygon([(ox + 30*u, oy + 24*u), (ox + 38*u, oy + 24*u), (ox + 33*u, oy + 33*u), (ox + 38*u, oy + 33*u), (ox + 28*u, oy + 44*u), (ox + 31*u, oy + 35*u), (ox + 26*u, oy + 35*u)], fill=C((1, .95, .4)))
    # 8 valve handle
    ox, oy = ci(8)
    circle(ox + 32*u, oy + 32*u, 22*u, C((.75, .15, .12))); circle(ox + 32*u, oy + 32*u, 16*u, (0, 0, 0, 0))
    for a in range(0, 360, 90):
        import math; ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
        d.line([ox + 32*u, oy + 32*u, ox + (32 + 20*ca)*u, oy + (32 + 20*sa)*u], fill=C((.75, .15, .12)), width=4*u)
    circle(ox + 32*u, oy + 32*u, 5*u, C((.5, .1, .08)))
    # 9 keycard
    ox, oy = ci(9)
    d.rounded_rectangle([ox + 8*u, oy + 14*u, ox + 56*u, oy + 50*u], 4*u, fill=C((.2, .35, .6)), outline=(8, 14, 30, 255), width=2*u)
    d.rectangle([ox + 8*u, oy + 22*u, ox + 56*u, oy + 29*u], fill=(15, 15, 18, 255))
    d.rectangle([ox + 14*u, oy + 36*u, ox + 26*u, oy + 44*u], fill=C((.9, .8, .3)))
    # 10 flashlight
    ox, oy = ci(10)
    d.polygon([(ox + 12*u, oy + 22*u), (ox + 28*u, oy + 26*u), (ox + 28*u, oy + 38*u), (ox + 12*u, oy + 42*u)], fill=C((.8, .75, .35)))
    d.rounded_rectangle([ox + 28*u, oy + 26*u, ox + 54*u, oy + 38*u], 3*u, fill=C((.2, .2, .22)), outline=(5, 5, 5, 255), width=u)
    d.polygon([(ox + 4*u, oy + 14*u), (ox + 4*u, oy + 50*u), (ox + 12*u, oy + 42*u), (ox + 12*u, oy + 22*u)], fill=(255, 240, 160, 150))
    # 11-13 notes
    for k in range(3):
        ox, oy = ci(11 + k)
        d.polygon([(ox + 12*u, oy + 8*u), (ox + 46*u, oy + 8*u), (ox + 54*u, oy + 16*u), (ox + 54*u, oy + 56*u), (ox + 12*u, oy + 56*u)], fill=C((.85, .8, .6)))
        d.polygon([(ox + 46*u, oy + 8*u), (ox + 54*u, oy + 16*u), (ox + 46*u, oy + 16*u)], fill=C((.6, .55, .4)))
        for ly in range(20, 50, 6): d.line([ox + 18*u, oy + ly*u, ox + (48 - 5*((ly + k) % 3))*u, oy + ly*u], fill=(50, 35, 20, 255), width=u)
        d.text((ox + 40*u, oy + 44*u), "ABC"[k], fill=(120, 20, 20, 255))
    # 14 wire coil
    ox, oy = ci(14)
    for r_ in (20, 15, 10):
        d.ellipse([ox + (32 - r_)*u, oy + (32 - r_*.6)*u, ox + (32 + r_)*u, oy + (32 + r_*.6)*u], outline=C((.85, .45, .15)), width=3*u)
    d.line([ox + 52*u, oy + 32*u, ox + 60*u, oy + 14*u], fill=C((.85, .45, .15)), width=3*u)
    # 15 padlock (generic locked)
    ox, oy = ci(15)
    d.arc([ox + 20*u, oy + 8*u, ox + 44*u, oy + 34*u], 180, 360, fill=C((.7, .7, .72)), width=4*u)
    d.rounded_rectangle([ox + 14*u, oy + 26*u, ox + 50*u, oy + 56*u], 4*u, fill=C((.7, .55, .15)))
    circle(ox + 32*u, oy + 38*u, 4*u, (20, 15, 5, 255)); d.rectangle([ox + 30*u, oy + 38*u, ox + 34*u, oy + 48*u], fill=(20, 15, 5, 255))
    # row 2: objective / status icons (16..23)
    ox, oy = ci(16)   # objective target
    for r_, c in ((24, (.95, .8, .2)), (16, (0, 0, 0)), (9, (.95, .8, .2))): circle(ox + 32*u, oy + 32*u, r_*u, C(c) if c != (0, 0, 0) else (0, 0, 0, 0))
    d.polygon([(ox + 32*u, oy + 2*u), (ox + 38*u, oy + 14*u), (ox + 26*u, oy + 14*u)], fill=C((.95, .8, .2)))
    ox, oy = ci(17)   # puzzle gear
    import math
    pts = []
    for a in range(0, 360, 15):
        r_ = 26 if (a // 15) % 2 == 0 else 20
        pts.append((ox + (32 + r_ * math.cos(math.radians(a)))*u, oy + (32 + r_ * math.sin(math.radians(a)))*u))
    d.polygon(pts, fill=C((.6, .7, .8))); circle(ox + 32*u, oy + 32*u, 9*u, (0, 0, 0, 0))
    ox, oy = ci(18)   # student
    circle(ox + 32*u, oy + 18*u, 9*u, C((.9, .75, .62))); d.rounded_rectangle([ox + 16*u, oy + 30*u, ox + 48*u, oy + 58*u], 10*u, fill=C((.3, .5, .85)))
    ox, oy = ci(19)   # heart
    d.polygon([(ox + 32*u, oy + 56*u), (ox + 6*u, oy + 28*u), (ox + 6*u, oy + 18*u), (ox + 16*u, oy + 8*u), (ox + 26*u, oy + 10*u), (ox + 32*u, oy + 18*u),
               (ox + 38*u, oy + 10*u), (ox + 48*u, oy + 8*u), (ox + 58*u, oy + 18*u), (ox + 58*u, oy + 28*u)], fill=C((.85, .1, .12)))
    ox, oy = ci(20)   # door
    d.rounded_rectangle([ox + 14*u, oy + 6*u, ox + 50*u, oy + 58*u], 3*u, fill=C((.5, .32, .15)), outline=(20, 10, 5, 255), width=2*u); circle(ox + 42*u, oy + 34*u, 3*u, C((.9, .8, .3)))
    ox, oy = ci(21)   # hint eye
    d.ellipse([ox + 6*u, oy + 20*u, ox + 58*u, oy + 44*u], fill=C((.85, .95, .85))); circle(ox + 32*u, oy + 32*u, 8*u, C((.1, .3, .15))); circle(ox + 32*u, oy + 32*u, 3*u, (0, 0, 0, 255))
    ox, oy = ci(22)   # warning
    d.polygon([(ox + 32*u, oy + 6*u), (ox + 60*u, oy + 56*u), (ox + 4*u, oy + 56*u)], fill=C((.9, .2, .15))); d.rectangle([ox + 29*u, oy + 22*u, ox + 35*u, oy + 40*u], fill=(255, 255, 255, 255)); circle(ox + 32*u, oy + 48*u, 3*u, (255, 255, 255, 255))
    ox, oy = ci(23)   # granny eye / danger
    d.ellipse([ox + 6*u, oy + 18*u, ox + 58*u, oy + 46*u], fill=C((.9, .85, .7))); circle(ox + 32*u, oy + 32*u, 10*u, C((.7, .05, .05))); d.rectangle([ox + 30*u, oy + 22*u, ox + 34*u, oy + 42*u], fill=(0, 0, 0, 255))
    # row 3: touch controls (24..)
    def btn(i, f):
        ox, oy = ci(i); f(ox, oy)
    ox, oy = ci(24)   # use (hand/pointer)
    d.polygon([(ox + 22*u, oy + 8*u), (ox + 22*u, oy + 44*u), (ox + 31*u, oy + 36*u), (ox + 38*u, oy + 54*u), (ox + 45*u, oy + 51*u), (ox + 38*u, oy + 34*u), (ox + 50*u, oy + 34*u)], fill=(255, 255, 255, 255), outline=(0, 0, 0, 255))
    ox, oy = ci(25)   # duck (down chevrons)
    for k in (0, 14): d.line([ox + 14*u, oy + (18 + k)*u, ox + 32*u, oy + (34 + k)*u, ox + 50*u, oy + (18 + k)*u], fill=(255, 255, 255, 255), width=5*u)
    ox, oy = ci(26)   # run (bolt/arrows)
    for k in (0, 16): d.line([ox + (12 + k)*u, oy + 14*u, ox + (30 + k)*u, oy + 32*u, ox + (12 + k)*u, oy + 50*u], fill=(255, 255, 255, 255), width=5*u)
    ox, oy = ci(27)   # bag
    d.rounded_rectangle([ox + 12*u, oy + 22*u, ox + 52*u, oy + 56*u], 6*u, fill=(255, 255, 255, 255)); d.arc([ox + 20*u, oy + 6*u, ox + 44*u, oy + 36*u], 180, 360, fill=(255, 255, 255, 255), width=4*u)
    ox, oy = ci(28)   # pause
    d.rectangle([ox + 18*u, oy + 14*u, ox + 28*u, oy + 50*u], fill=(255, 255, 255, 255)); d.rectangle([ox + 36*u, oy + 14*u, ox + 46*u, oy + 50*u], fill=(255, 255, 255, 255))
    ox, oy = ci(29)   # joystick ring
    d.ellipse([ox + 2*u, oy + 2*u, ox + 62*u, oy + 62*u], outline=(255, 255, 255, 255), width=3*u)
    ox, oy = ci(30)   # joystick knob
    circle(ox + 32*u, oy + 32*u, 28*u, (255, 255, 255, 255)); circle(ox + 32*u, oy + 32*u, 20*u, (200, 200, 200, 255))
    ox, oy = ci(31)   # crosshair dot
    circle(ox + 32*u, oy + 32*u, 5*u, (255, 255, 255, 255))
    big = big.filter(ImageFilter.GaussianBlur(S * .35)) if False else big
    small = big.resize((W, H), Image.LANCZOS)
    a = np.array(small).astype(float) / 255.0
    return a

def main():
    T = os.path.join(OUT, "textures"); U = os.path.join(OUT, "ui")
    tex = {"plaster": plaster, "plaster_dark": plaster_dark, "concrete_wall": concrete_wall, "concrete_floor": concrete_floor,
           "wood_floor": wood_floor, "wood_dark": wood_dark, "door_wood": door_wood, "tile_floor": tile_floor, "tile_wall": tile_wall,
           "ceiling": ceiling, "metal_panel": metal_panel, "rust_metal": rust_metal, "grass": grass, "bark": bark, "window": window,
           "blackboard": blackboard}
    total = 0
    for k, f in tex.items():
        total += save_wtex(os.path.join(T, k + ".wtex"), f()); 
    total += save_wtex(os.path.join(T, "characters.wtex"), characters())
    total += save_wtex(os.path.join(U, "menu_bg.wtex"), menu_bg(), mips=False)
    total += save_wtex(os.path.join(U, "button.wtex"), metal_ui(256, 64), mips=False, alpha=True)
    total += save_wtex(os.path.join(U, "panel.wtex"), panel_ui(), mips=False, alpha=True)
    total += save_wtex(os.path.join(U, "icons.wtex"), icon_atlas(), mips=False, alpha=True)
    print("textures+ui bytes:", total)
if __name__ == "__main__": main()
