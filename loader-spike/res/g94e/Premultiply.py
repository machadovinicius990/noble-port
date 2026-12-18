# G9.4e: the game's UI blends with premultiplied alpha (white RGB under alpha 0 drew a white square in run H). Rewrites
# the two approved PNGs with RGB = alpha (same drawing, same alpha). TextureData::loadRawData uploads the decoded rows
# bottom-up (run K showed the gift upside down), so the rows are stored flipped. Usage: py -I Premultiply.py src.png dst.png
import struct,sys,zlib
def rd(p):
    b=open(p,'rb').read();pos=8;idat=b'';w=h=0
    while pos<len(b):
        n,t=struct.unpack('>I4s',b[pos:pos+8]);c=b[pos+8:pos+8+n];pos+=12+n
        if t==b'IHDR':w,h=struct.unpack('>II',c[:8]);assert c[8]==8 and c[9]==6
        elif t==b'IDAT':idat+=c
    raw=zlib.decompress(idat);s=w*4+1;assert all(raw[y*s]==0 for y in range(h))
    return w,h,[raw[y*s+1:(y+1)*s] for y in range(h)]
def chunk(t,c):return struct.pack('>I',len(c))+t+c+struct.pack('>I',zlib.crc32(t+c)&0xffffffff)
w,h,rows=rd(sys.argv[1]);out=[]
for r in rows:
    o=bytearray(r)
    for i in range(w):a=r[4*i+3];o[4*i]=o[4*i+1]=o[4*i+2]=a
    out.append(o)
out.reverse()
raw=b''.join(b'\x00'+bytes(r) for r in out)
open(sys.argv[2],'wb').write(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b''))
print(sys.argv[2],w,h)
