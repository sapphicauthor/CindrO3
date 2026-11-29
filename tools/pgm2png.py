# Turns a host-simulator frame (out/*.pgm, 8-bit P5) into a 1/3-size PNG you can look at.
# Usage: python3 -I tools/pgm2png.py out/reading-007.pgm /tmp/frame.png
import sys,zlib,struct
src,dst=sys.argv[1],sys.argv[2]
d=open(src,'rb').read()
lines=[];pos=0
while len(lines)<3:
    e=d.index(b'\n',pos); l=d[pos:e]; pos=e+1
    if not l.startswith(b'#'): lines.append(l)
w,h=map(int,lines[1].split()); px=d[pos:]
f=3;W,H=w//f,h//f
rows=b''.join(b'\x00'+px[(y*f)*w:(y*f)*w+w][::f][:W] for y in range(H))
def ch(t,b): return struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b)&0xffffffff)
open(dst,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',W,H,8,0,0,0,0))+ch(b'IDAT',zlib.compress(rows))+ch(b'IEND',b''))
