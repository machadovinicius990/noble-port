# G10.1: packs icon-<size>.png into one .ico (PNG entries). Usage: py -I pack_ico.py <dir> <out.ico>
import struct, sys, pathlib
d = pathlib.Path(sys.argv[1]); sizes = [16, 24, 32, 48, 64, 256]
data = [(s, (d / f'icon-{s}.png').read_bytes()) for s in sizes]
out = struct.pack('<HHH', 0, 1, len(data)); off = 6 + 16 * len(data); body = b''
for s, b in data:
    out += struct.pack('<BBBBHHII', s % 256, s % 256, 0, 0, 1, 32, len(b), off + len(body)); body += b
pathlib.Path(sys.argv[2]).write_bytes(out + body); print('ico', len(out + body), 'bytes')
