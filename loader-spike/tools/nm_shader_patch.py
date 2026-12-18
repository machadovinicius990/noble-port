"""Shader differences for mods (nmpatch 1). Reads the shaders from the APKs of the user; nothing of the game goes into the .nmpatch
except what the author typed again. Standard library only.

  py -I tools/nm_shader_patch.py list
  py -I tools/nm_shader_patch.py extract DL_Lighting.vsh C:/work/DL_Lighting.vsh      (your own copy, to edit; do not distribute it)
  py -I tools/nm_shader_patch.py make    C:/work/DL_Lighting.vsh run/mods/my_mod/shaders/DL_Lighting.vsh.nmpatch

Option --apks FOLDER: where split_assets_main.config.astc.apk and split_assets_patch.config.astc.apk are (default: "PUT GAME FILES HERE", then "assets").
"""
import difflib, hashlib, io, os, sys, zipfile

class Part(io.RawIOBase):
    def __init__(s, path, off, size): s.f = open(path, 'rb'); s.o = off; s.n = size; s.p = 0
    def readable(s): return True
    def seekable(s): return True
    def tell(s): return s.p
    def seek(s, o, w=0): s.p = o if w == 0 else s.p + o if w == 1 else s.n + o; return s.p
    def readinto(s, b):
        s.f.seek(s.o + s.p); d = s.f.read(max(0, min(len(b), s.n - s.p))); b[:len(d)] = d; s.p += len(d); return len(d)

def opened(folder, kind):
    return zipfile.ZipFile(io.BufferedReader(Part(os.path.join(folder, f'split_assets_{kind}.config.astc.apk'), 444, {'main': 567171878, 'patch': 35378}[kind])))

def main(a):
    folder = None
    if '--apks' in a: i = a.index('--apks'); folder = a[i + 1]; del a[i:i + 2]
    folder = folder or next((f for f in ('PUT GAME FILES HERE', 'assets') if os.path.exists(os.path.join(f, 'split_assets_main.config.astc.apk'))), '')
    if not folder: sys.exit('Game APKs not found in "PUT GAME FILES HERE" or "assets" (pass --apks FOLDER).')
    if not a or a[0] not in ('list', 'extract', 'make') or len(a) != {'list': 1, 'extract': 3, 'make': 3}[a[0]]: sys.exit(__doc__)
    z = [opened(folder, 'patch'), opened(folder, 'main')]   # the game looks in patch.obb first
    def original(name):
        for x in z:
            if name in x.namelist(): return x.read(name)
        sys.exit(f'{name}: the game has no shader with this name')
    if a[0] == 'list': print('\n'.join(sorted({n for x in z for n in x.namelist() if n.endswith(('.vsh', '.fsh'))}))); return
    if a[0] == 'extract':
        if os.path.exists(a[2]): sys.exit(f'{a[2]} already exists')
        open(a[2], 'wb').write(original(a[1])); print(a[2]); return
    name = os.path.basename(a[1]); old = original(name); new = open(a[1], 'rb').read()
    crlf = old.split(b'\n')[0].endswith(b'\r')
    if not crlf: new = new.replace(b'\r\n', b'\n')
    o, n = old.split(b'\n'), new.split(b'\n'); out = []
    for op, i1, i2, j1, j2 in difflib.SequenceMatcher(None, o, n, autojunk=False).get_opcodes():
        if op == 'equal': continue
        out.append({'insert': f'@ insert {i1}', 'replace': f'@ replace {i1 + 1} {i2}', 'delete': f'@ delete {i1 + 1} {i2}'}[op])
        out += ['|' + l.decode('utf-8', 'surrogateescape').rstrip('\r') for l in n[j1:j2]]
    if not out: sys.exit('no difference')
    h = lambda b: hashlib.sha256(b).hexdigest()
    os.makedirs(os.path.dirname(a[2]) or '.', exist_ok=True)
    with open(a[2], 'w', encoding='utf-8', errors='surrogateescape', newline='\n') as f:
        f.write(f'nmpatch 1\nfile = {name}\nbase_sha256 = {h(old)}\nresult_sha256 = {h(new)}\n' + '\n'.join(out) + '\n')
    print(f'{a[2]}: {sum(l[0] == "@" for l in out)} change(s), {sum(l[0] == "|" for l in out)} new line(s)')

main(sys.argv[1:])
