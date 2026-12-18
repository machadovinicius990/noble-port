# G9.6d step 3a: the 4 new textures for the PC CONTROLS window (new art, an adaptation, not pieces of the original),
# drawn procedurally in pure Python (no PIL, no external service). Colours from the Kroma Studio "Brass & Parchment"
# light theme. Writes straight-alpha PNGs at 2x and 4x, a contact sheet and an approximate 1280x720 mockup that uses
# the real 9-slice / tiling the game would apply. Usage: py -I MakeTextures.py <outdir>
import math, os, random, struct, sys, zlib

OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
os.makedirs(OUT, exist_ok=True)

def hexc(h): return tuple(int(h[i:i+2], 16) for i in (1, 3, 5))
LEATHER, LEATHER_HI, STITCH = hexc('#1B1714'), hexc('#27211C'), hexc('#614D3A')
PARCH, PARCH_EDGE = hexc('#F4EDE0'), hexc('#DFD3BD')
INK, INK2, RULE = hexc('#1E1813'), hexc('#4A3D31'), hexc('#C9B99E')
BR_L, BR_M, BR_D, BR_B = hexc('#CBB482'), hexc('#9B824E'), hexc('#5A4726'), hexc('#3A2D16')
KEY_T, KEY_B = hexc('#E7DAC2'), hexc('#D5C4A6')
WAX = hexc('#9B2820')

def mix(a, b, t): return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))
def clamp(x, lo=0.0, hi=1.0): return lo if x < lo else hi if x > hi else x
def smooth(t): return t * t * (3 - 2 * t)

class Noise:  # periodic value noise (tileable)
    def __init__(self, period, seed):
        r = random.Random(seed); self.p = period
        self.g = [[r.random() for _ in range(period)] for _ in range(period)]
    def at(self, x, y):
        p = self.p; x %= p; y %= p
        x0, y0 = int(x), int(y); fx, fy = smooth(x - x0), smooth(y - y0)
        x1, y1 = (x0 + 1) % p, (y0 + 1) % p; g = self.g
        a = g[y0][x0] + (g[y0][x1] - g[y0][x0]) * fx
        b = g[y1][x0] + (g[y1][x1] - g[y1][x0]) * fx
        return a + (b - a) * fy

def fbm(ns, u, v):  # u,v in [0,1) tile space
    s, amp, tot = 0.0, 1.0, 0.0
    for n in ns:
        s += n.at(u * n.p, v * n.p) * amp; tot += amp; amp *= 0.5
    return s / tot

def render(w, h, f, ss=3):  # f(x, y) in pixel units -> (r,g,b,a 0..1)
    img = []
    for j in range(h):
        row = []
        for i in range(w):
            r = g = b = a = 0.0
            for sj in range(ss):
                for si in range(ss):
                    c = f(i + (si + .5) / ss, j + (sj + .5) / ss)
                    r += c[0] * c[3]; g += c[1] * c[3]; b += c[2] * c[3]; a += c[3]
            n = ss * ss
            row.append((r / a, g / a, b / a, a / n) if a > 0 else (0, 0, 0, 0))
        img.append(row)
    return img

def write_png(path, img):
    h, w = len(img), len(img[0]); raw = bytearray()
    for row in img:
        raw.append(0)
        for c in row:
            raw += bytes(int(round(clamp(c[k] / 255.0 if k < 3 else c[3]) * 255)) for k in range(4))
    def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    with open(path, 'wb') as fp:
        fp.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
                 + chunk(b'IDAT', zlib.compress(bytes(raw), 9)) + chunk(b'IEND', b''))

# ---------------------------------------------------------------- pieces (sizes in UI units, s = px per unit)
LEA_N = [Noise(8, 11), Noise(16, 12), Noise(32, 13), Noise(64, 14)]
PAR_N = [Noise(4, 21), Noise(8, 22), Noise(16, 23), Noise(32, 24)]
PAR_F = Noise(64, 25)

def leather_frame(s):  # 64x64 u, 9-slice corners 24 u
    W = 64 * s
    def f(x, y):
        u, v = x / s, y / s
        n = fbm(LEA_N, x / W, y / W)
        c = mix(LEATHER, LEATHER_HI, clamp(n * 1.6 - 0.3))
        e = min(u, v, 64 - u, 64 - v)              # distance to outer edge (units)
        if e < 2.0: c = mix(c, (8, 6, 5), 0.6)      # dark outer lip
        elif e < 3.0: c = mix(c, (70, 56, 44), 0.5) # bevel highlight
        if 8.5 <= e <= 9.6: c = mix(c, STITCH, 0.9) # stitch line (continuous so 9-slice stretch keeps it whole)
        if 9.6 < e <= 10.3: c = mix(c, (5, 4, 3), 0.5)
        return (*c, 1.0)
    return render(W, W, f)

def brass_corner(s):  # 40x40 u, top-left orientation
    W = 40 * s
    def f(x, y):
        u, v = x / s, y / s
        arm = (u <= 11 and v <= 40) or (v <= 11 and u <= 40)
        diag = u + v <= 22
        if not (arm or diag): return (0, 0, 0, 0)
        # end caps rounded
        if (u > 11 and v <= 11 and u > 34 and (u - 34) ** 2 + (v - 5.5) ** 2 > 6.5 ** 2 and v > -1):
            if not ((u - 34) ** 2 + (v - 5.5) ** 2 <= 6.5 ** 2): return (0, 0, 0, 0)
        if (v > 11 and u <= 11 and v > 34 and (v - 34) ** 2 + (u - 5.5) ** 2 > 6.5 ** 2):
            return (0, 0, 0, 0)
        t = clamp((u + v) / 60)
        c = mix(BR_L, BR_D, t)
        edge_in = min(abs(u - 11) if v > 11 else 99, abs(v - 11) if u > 11 else 99, abs(u + v - 22) if (u > 11 or v > 11) else 99)
        edge = min(u, v, edge_in)
        if edge < 0.9: c = BR_B
        elif edge < 2.0: c = mix(c, (238, 222, 180), 0.35)
        for (rx, ry) in ((6, 6), (34, 5.5), (5.5, 34)):  # rivets
            d = math.hypot(u - rx, v - ry)
            if d <= 2.8:
                k = clamp(1 - math.hypot(u - rx + 0.9, v - ry + 0.9) / 2.8)
                c = mix(BR_D, (250, 236, 196), k)
                if d > 2.3: c = BR_B
        return (*c, 1.0)
    return render(W, W, f)

def parchment(s):  # 128x128 u, seamless tile
    W = 128 * s
    def f(x, y):
        n = fbm(PAR_N, x / W, y / W)
        fib = PAR_F.at(x / W * 8, y / W * 64)          # horizontal fibres (fast variation along y)
        c = mix(PARCH, PARCH_EDGE, clamp((n - 0.35) * 1.4))
        c = mix(c, PARCH_EDGE, clamp(fib - 0.7) * 0.6)
        return (*c, 1.0)
    return render(W, W, f, ss=1)

def key_cap(s):  # 24x24 u, 9-slice corners 8 u
    W = 24 * s
    def f(x, y):
        u, v = x / s, y / s
        r = 5.0
        cx, cy = clamp(u, r + 0.5, 23.5 - r), clamp(v, r + 0.5, 23.5 - r)
        d = math.hypot(u - cx, v - cy)
        if d > r: return (0, 0, 0, 0)
        c = mix(KEY_T, KEY_B, clamp(v / 24))
        inner = r - d
        if inner < 1.2: c = BR_M                       # brass rim
        elif inner < 1.9: c = mix(c, (255, 250, 238), 0.5) if v < 12 else mix(c, (150, 130, 100), 0.45)
        if v > 21.2 and inner >= 1.2: c = mix(c, (120, 100, 70), 0.5)  # lower lip
        return (*c, 1.0)
    return render(W, W, f)

PIECES = [('leather_frame', leather_frame, 64, '9-slice, corners 24 u'),
          ('brass_corner', brass_corner, 40, 'fixed, rotated / mirrored for 4 corners'),
          ('parchment', parchment, 128, 'tiled (tileTexture), seamless'),
          ('key', key_cap, 24, '9-slice, corners 8 u; light so setColor tint works')]

def read_png(path):  # 8-bit RGBA/RGB, non-interlaced
    d = open(path, 'rb').read(); pos = 8; idat = b''; w = h = ct = 0
    while pos < len(d):
        n = struct.unpack('>I', d[pos:pos+4])[0]; t = d[pos+4:pos+8]; c = d[pos+8:pos+8+n]; pos += 12 + n
        if t == b'IHDR': w, h, bd, ct = struct.unpack('>IIBB', c[:10]); assert bd == 8 and ct in (2, 6)
        elif t == b'IDAT': idat += c
    bpp = 4 if ct == 6 else 3; raw = zlib.decompress(idat); stride = w * bpp; prev = bytearray(stride); img = []; i = 0
    for _ in range(h):
        ft = raw[i]; line = bytearray(raw[i+1:i+1+stride]); i += 1 + stride
        for x in range(stride):
            a = line[x-bpp] if x >= bpp else 0; b = prev[x]; cc = prev[x-bpp] if x >= bpp else 0
            if ft == 1: line[x] = (line[x] + a) & 255
            elif ft == 2: line[x] = (line[x] + b) & 255
            elif ft == 3: line[x] = (line[x] + (a + b) // 2) & 255
            elif ft == 4:
                pp = a + b - cc; pa, pb, pc = abs(pp - a), abs(pp - b), abs(pp - cc)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else cc)) & 255
        prev = line
        img.append([(line[k], line[k+1], line[k+2], (line[k+3] if bpp == 4 else 255) / 255.0) for k in range(0, stride, bpp)])
    return img

# G96D3A_OVERRIDE="brass_corner=<png>,key=<png>": use those 2x pieces in the mockup instead of the procedural ones
# (procedural PNGs are then not rewritten).
OVR = dict(kv.split('=', 1) for kv in os.environ.get('G96D3A_OVERRIDE', '').split(',') if '=' in kv)
tex = {}
for name, fn, units, _ in PIECES:
    if name in OVR:
        tex[name] = read_png(OVR[name]); print('override', name, flush=True); continue
    for s in (2, 4):
        img = fn(s)
        if not OVR: write_png(os.path.join(OUT, f'{name}_{units*s}.png'), img)
        if s == 2: tex[name] = img
    print('done', name, flush=True)

# ---------------------------------------------------------------- mockup helpers
SW, SH = 1280, 720
canvas = [[(17.0, 17.0, 17.0)] * SW for _ in range(SH)]
def put(x, y, c):
    if 0 <= x < SW and 0 <= y < SH and c[3] > 0:
        b = canvas[y][x]; a = c[3]; canvas[y][x] = (b[0] + (c[0] - b[0]) * a, b[1] + (c[1] - b[1]) * a, b[2] + (c[2] - b[2]) * a)

def sample(img, x, y, wrap=False):
    h, w = len(img), len(img[0])
    if wrap: x %= w; y %= h
    x = clamp(x - .5, 0, w - 1); y = clamp(y - .5, 0, h - 1)
    x0, y0 = int(x), int(y); x1, y1 = min(x0 + 1, w - 1), min(y0 + 1, h - 1); fx, fy = x - x0, y - y0
    if wrap: x1 %= w; y1 %= h
    def L(a, b, t): return tuple(a[k] + (b[k] - a[k]) * t for k in range(4))
    return L(L(img[y0][x0], img[y0][x1], fx), L(img[y1][x0], img[y1][x1], fx), fy)

def blit9(img, cpx, X, Y, Wd, Ht, scale, tint=None):  # 9-slice: corners cpx (texture px) drawn at scale
    tw = len(img[0]); cd = cpx * scale
    def m(d, D):  # dst offset -> src coord
        if d < cd: return d / scale
        if d > D - cd: return tw - (D - d) / scale
        return cpx + (d - cd) / (D - 2 * cd) * (tw - 2 * cpx)
    for j in range(int(Ht)):
        sy = m(j + .5, Ht)
        for i in range(int(Wd)):
            c = sample(img, m(i + .5, Wd), sy)
            if tint: c = (c[0] * tint[0] / 255, c[1] * tint[1] / 255, c[2] * tint[2] / 255, c[3])
            put(int(X) + i, int(Y) + j, c)

def blit(img, X, Y, scale, flipx=False, flipy=False):
    w, h = len(img[0]), len(img)
    for j in range(int(h * scale)):
        for i in range(int(w * scale)):
            sx, sy = (i + .5) / scale, (j + .5) / scale
            if flipx: sx = w - sx
            if flipy: sy = h - sy
            put(int(X) + i, int(Y) + j, sample(img, sx, sy))

def tile(img, X, Y, Wd, Ht, scale):
    for j in range(int(Ht)):
        for i in range(int(Wd)):
            put(int(X) + i, int(Y) + j, sample(img, (i + .5) / scale, (j + .5) / scale, wrap=True))

def rectf(X, Y, Wd, Ht, c, a=1.0):
    for j in range(int(Ht)):
        for i in range(int(Wd)): put(int(X) + i, int(Y) + j, (*c, a))

FONT = {  # 5x7 bitmap, only for the mockup text (the game will use its own fonts)
 'A':'01110100011000111111100011000110001','B':'11110100011000111110100011000111110','C':'01110100011000010000100001000101110',
 'D':'11110100011000110001100011000111110','E':'11111100001000011110100001000011111','F':'11111100001000011110100001000010000',
 'G':'01110100011000010111100011000101111','H':'10001100011000111111100011000110001','I':'01110001000010000100001000010001110',
 'J':'00111000100001000010000101001001100','K':'10001100101010011000101001001010001','L':'10000100001000010000100001000011111',
 'M':'10001110111010110101100011000110001','N':'10001110011010110011100011000110001','O':'01110100011000110001100011000101110',
 'P':'11110100011000111110100001000010000','Q':'01110100011000110001101011001001101','R':'11110100011000111110101001001010001',
 'S':'01111100001000001110000010000111110','T':'11111001000010000100001000010000100','U':'10001100011000110001100011000101110',
 'V':'10001100011000110001100010101000100','W':'10001100011000110101101011101110001','X':'10001100010101000100010101000110001',
 'Y':'10001100010101000100001000010000100','Z':'11111000010001000100010001000011111','0':'01110100011001110101110011000101110',
 '1':'00100011000010000100001000010001110','2':'01110100010000100010001000100011111','3':'11111000100010000010000011000101110',
 '4':'00010001100101010010111110001000010','5':'11111100001111000001000011000101110','6':'00110010001000011110100011000101110',
 '7':'11111000010001000100010000100001000','8':'01110100011000101110100011000101110','9':'01110100011000101111000010001001100',
 ' ':'0'*35,'-':'00000000000000011111000000000000000',':':'00000011000110000000011000110000000','(':'00010001000100001000010000010000010',
 ')':'01000001000001000010000100010001000','/':'00001000010001000100010001000010000','.':'00000000000000000000000000110001100',
}
def text(t, X, Y, px, c):
    x = X
    for ch in t.upper():
        g = FONT.get(ch, FONT[' '])
        for r in range(7):
            for k in range(5):
                if g[r * 5 + k] == '1': rectf(x + k * px, Y + r * px, px, px, c)
        x += 6 * px
def textw(t, px): return len(t) * 6 * px - px

# ---------------------------------------------------------------- mockup layout (UI units -> px: 2.25)
U = 2.25; SC = U / 2                       # 2x textures (2 px/unit) drawn at 2.25 px/unit
FX, FY, FW, FH = 8 * U, 6 * U, 553 * U, 308 * U
blit9(tex['leather_frame'], 48, FX, FY, FW, FH, SC)
PX, PY, PW, PH = FX + 14 * U, FY + 30 * U, FW - 28 * U, FH - 30 * U - 46 * U
tile(tex['parchment'], PX, PY, PW, PH, SC)
for (cx, cy, fx_, fy_) in ((FX, FY, 0, 0), (FX + FW - 40 * U, FY, 1, 0), (FX, FY + FH - 40 * U, 0, 1), (FX + FW - 40 * U, FY + FH - 40 * U, 1, 1)):
    blit(tex['brass_corner'], cx, cy, SC, fx_, fy_)
title = 'PC CONTROLS'; tp = 6
text(title, FX + FW / 2 - textw(title, tp) / 2, FY + 9 * U, tp, PARCH)
K1, K2, KW, KH = PX + 300 * U, PX + 390 * U, 72 * U, 13 * U
rp = 3
text('ACTION', PX + 12 * U, PY + 6 * U, rp, INK2); text('KEY 1', K1 + 22 * U, PY + 6 * U, rp, INK2); text('KEY 2', K2 + 22 * U, PY + 6 * U, rp, INK2)
rectf(PX + 8 * U, PY + 17 * U, PW - 16 * U, 1, RULE)
rows = [('H', 'MOVEMENT'), ('R', 'MOVE FORWARD', 'W', 'UP'), ('R', 'MOVE BACK', 'S', 'DOWN'), ('R', 'MOVE LEFT', 'A', 'LEFT'),
        ('R', 'MOVE RIGHT', 'D', 'RIGHT'), ('H', 'COMBAT'), ('R', 'FIRE', 'MOUSE 1', None), ('C', 'AIM', 'NO KEY', None),
        ('R', 'RELOAD', 'R', None), ('R', 'TAKE COVER', 'C', None)]
y = PY + 21 * U
for r in rows:
    if r[0] == 'H':
        text(r[1], PX + 12 * U, y + 4 * U, rp, INK); rectf(PX + 12 * U + textw(r[1], rp) + 6 * U, y + 7 * U, PW - 40 * U - textw(r[1], rp), 1, RULE)
        y += 15 * U; continue
    conflict = r[0] == 'C'
    if conflict: rectf(PX + 8 * U, y, PW - 16 * U, 17 * U, WAX, 0.12)
    text(r[1], PX + 16 * U, y + 5 * U, rp, INK)
    for (kx, lab) in ((K1, r[2]), (K2, r[3])):
        if lab is None: continue
        blit9(tex['key'], 16, kx, y + 2 * U, KW, KH, SC, tint=(255, 190, 180) if conflict else None)
        text(lab, kx + KW / 2 - textw(lab, rp) / 2, y + 5.3 * U, rp, WAX if conflict else INK)
    if conflict: text('TAKEN BY FIRE', K2, y + 5.3 * U, rp, WAX)
    y += 17 * U
    rectf(PX + 8 * U, y - 1, PW - 16 * U, 1, RULE, 0.5)
help_ = 'RIGHT-CLICK: DEFAULT   BACKSPACE: CLEAR   ESC: CANCEL'
text(help_, FX + FW / 2 - textw(help_, 2) / 2, FY + FH - 42 * U, 2, (200, 186, 160))
for (lab, bx, bw) in (("DEFAULT ALL", FX + 40 * U, 100 * U), ('CANCEL', FX + FW - 190 * U, 80 * U), ('APPLY', FX + FW - 100 * U, 80 * U)):
    blit9(tex['key'], 16, bx, FY + FH - 32 * U, bw, 18 * U, SC, tint=(203, 180, 130))
    text(lab, bx + bw / 2 - textw(lab, 3) / 2, FY + FH - 26.5 * U, 3, INK)
img = [[(*c, 1.0) for c in row] for row in canvas]
write_png(os.path.join(OUT, 'mockup_1280x720.png'), img)
print('done mockup', flush=True)

# ---------------------------------------------------------------- contact sheet (2x pieces at 3x zoom on two backgrounds)
order = ['leather_frame', 'brass_corner', 'parchment', 'key']
Z = 2; gap = 20; cw = sum(len(tex[n][0]) * Z for n in order) + gap * 5; ch = max(len(tex[n]) * Z for n in order) * 2 + gap * 3
sheet = [[(40, 40, 40, 1.0) if j < ch // 2 else (230, 230, 230, 1.0) for i in range(cw)] for j in range(ch)]
x = gap
for n in order:
    t = tex[n]; h, w = len(t), len(t[0])
    for band, y0 in ((0, gap), (1, ch // 2 + gap // 2)):
        for j in range(h * Z):
            for i in range(w * Z):
                c = t[j // Z][i // Z]; b = sheet[y0 + j][x + i]; a = c[3]
                sheet[y0 + j][x + i] = (b[0] + (c[0] - b[0]) * a, b[1] + (c[1] - b[1]) * a, b[2] + (c[2] - b[2]) * a, 1.0)
    x += w * Z + gap
write_png(os.path.join(OUT, 'contact_sheet_2x_zoom2.png'), sheet)
print('done sheet', flush=True)
