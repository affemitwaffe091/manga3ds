from pathlib import Path
import struct,zlib,wave
p=Path("3ds");p.mkdir(exist_ok=True)
def png(path,w,h):
 def chunk(t,b):return struct.pack(">I",len(b))+t+b+struct.pack(">I",zlib.crc32(t+b)&0xffffffff)
 rows=[]
 for y in range(h):
  row=bytearray([0])
  for x in range(w):
   X=x/w;Y=y/h
   color=(25,32,49)
   if .14<X<.86 and .22<Y<.78:
    color=(235,235,229)
    if .48<X<.52:color=(25,32,49)
    elif .20<X<.44 or .56<X<.80:
     if abs(Y-.36)<.026 or abs(Y-.48)<.026 or abs(Y-.60)<.026:color=(41,111,135)
   row.extend(color)
  rows.append(row)
 path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack(">IIBBBBB",w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(rows)))+chunk(b'IEND',b''))
png(p/'icon.png',48,48);png(p/'banner.png',256,128)
with wave.open(str(p/'silence.wav'),'wb') as f:f.setnchannels(1);f.setsampwidth(2);f.setframerate(22050);f.writeframes(bytes(4410))
