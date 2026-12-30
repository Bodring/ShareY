"""Private, reproducible on-disk catalogue. Does not read user screenshots."""
import struct,zlib,os
from pathlib import Path
def chunk(tag,data):
    return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))
def picture(i):
    rgb=bytes((64+i%150,100+i%85,190+i%55))
    scan=(bytes(1)+rgb*256)*144
    return (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',256,144,8,2,0,0,0))
            +chunk(b'IDAT',zlib.compress(scan))+chunk(b'IEND',b''))
if __name__=='__main__':
    root=Path(__file__).resolve().parents[2]/'work/sharey-four/on-disk-12500'
    root.mkdir()
    colors=[picture(i) for i in range(80)]
    for i in range(12500):
        file=root/f'Область-{i:05}.png'
        with file.open('xb') as f:f.write(colors[i%80])
        stamp=1798510200-1700*i
        os.utime(file,(stamp,stamp))
    print(root)
