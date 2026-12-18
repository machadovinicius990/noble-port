# G9.6d step 3a: crop the prototype corner and key from the headless-Edge capture, check transparency, write 2x/4x PNGs
# and a side-by-side sheet (procedural provisional vs prototype). Usage:
# py -I CropPrototypePieces.py <capture.png> <provisional_dir> <out_dir>
import os, sys, struct, zlib
src = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'MakeTextures.py')
code = open(src, encoding='utf-8').read()
ns = {'os': os, 'struct': struct, 'zlib': zlib}
for fn in ('def clamp', 'def write_png', 'def read_png'):  # reuse the exact helpers
    a = code.index(fn); b = code.index('\n\n', a)
    exec(code[a:b], ns)
read_png, write_png = ns['read_png'], ns['write_png']
cap, prov, out = sys.argv[1:4]; os.makedirs(out, exist_ok=True)
img = read_png(cap)
def crop(x, y, w, h): return [row[x:x+w] for row in img[y:y+h]]
pieces = {'brass_corner_80': crop(0, 0, 80, 80), 'brass_corner_160': crop(100, 0, 160, 160),
          'key_48': crop(280, 0, 48, 48), 'key_96': crop(340, 0, 96, 96)}
for n, p in pieces.items():
    write_png(os.path.join(out, f'proto_{n}.png'), p)
    a = [c[3] for r in p for c in r]
    print(n, 'alpha min %.3f max %.3f transparent px %d/%d' % (min(a), max(a), sum(1 for v in a if v == 0), len(a)))
# side-by-side sheet: rows corner/key; columns provisional | prototype; zoom 2; dark and light bands
pairs = [(read_png(os.path.join(prov, 'brass_corner_80.png')), pieces['brass_corner_80']),
         (read_png(os.path.join(prov, 'key_48.png')), pieces['key_48'])]
Z, G = 3, 24; W = G + (80 * Z + G) * 4; H = G + (80 * Z + G) * 2
sheet = [[(40, 40, 40, 1.0) if i < W // 2 else (230, 230, 230, 1.0) for i in range(W)] for j in range(H)]
for r, (a, b) in enumerate(pairs):
    for band in (0, 1):
        for k, t in enumerate((a, b)):
            x0 = G + band * (W // 2) + k * (80 * Z + G); y0 = G + r * (80 * Z + G)
            for j in range(len(t) * Z):
                for i in range(len(t[0]) * Z):
                    c = t[j // Z][i // Z]; s = sheet[y0 + j][x0 + i]; al = c[3]
                    sheet[y0 + j][x0 + i] = (s[0] + (c[0] - s[0]) * al, s[1] + (c[1] - s[1]) * al, s[2] + (c[2] - s[2]) * al, 1.0)
write_png(os.path.join(out, 'compare_provisional_vs_prototype_zoom3.png'), sheet)
print('sheet ok')
