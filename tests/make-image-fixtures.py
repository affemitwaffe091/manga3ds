from pathlib import Path
from PIL import Image, ImageDraw
import struct, zlib
p=Path('fixtures'); p.mkdir(exist_ok=True)
im=Image.new('RGB',(128,96),'white'); d=ImageDraw.Draw(im); d.rectangle((0,0,63,47),fill='red'); d.rectangle((64,0,127,47),fill='green'); d.rectangle((0,48,63,95),fill='blue')
for fmt in ('jpg','png','webp'): im.save(p/f'small.{fmt}')
tall=Image.new('RGB',(800,12000),'white');d=ImageDraw.Draw(tall)
for y in range(0,12000,120): d.rectangle((0,y,799,y+59),fill=(y//120%256,80,150))
tall.save(p/'tall.png')
def chunk(t,b): return struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b)&0xffffffff)
(p/'oversize.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',32768,32768,8,2,0,0,0))+chunk(b'IEND',b''))

# Encode the same RGB fixture in Adam7 order without depending on a PNG
# encoder's interlace option (Pillow writes ordinary PNG).
passes=((0,0,8,8),(4,0,8,8),(0,4,4,8),(2,0,4,4),(0,2,2,4),(1,0,2,2),(0,1,1,2))
raw=bytearray()
for x0,y0,dx,dy in passes:
    for y in range(y0,im.height,dy):
        raw.append(0)
        for x in range(x0,im.width,dx):
            raw.extend(im.getpixel((x,y)))
(p/'small.adam7.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',im.width,im.height,8,2,0,0,1))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))

# A progressive 4:4:4 JPEG needs substantially more coefficient memory
# than its compressed file or final scaled RGB output.
progressive=Image.new('RGB',(1800,2000),'white')
d=ImageDraw.Draw(progressive)
for y in range(0,2000,50): d.rectangle((0,y,1799,y+24),fill=(y%256,80,150))
progressive.save(p/'progressive.jpg',progressive=True,subsampling=0)
