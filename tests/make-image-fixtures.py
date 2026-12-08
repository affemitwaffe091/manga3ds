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
