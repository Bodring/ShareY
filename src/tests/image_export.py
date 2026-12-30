r"""Windows x64. Run with python -B image_export.py path\to\ImageExport.dll."""
import ctypes as c
import mmap
import random
import struct
import sys
import zlib
from pathlib import Path


class Pixels(c.Structure):
    _fields_ = [('data', c.c_void_p), ('length', c.c_uint64)] + [
        (key, c.c_int) for key in ('width', 'height', 'stride', 'opaque')]

    def __init__(self, width, height, raw, opaque=1, padding=0):
        self.storage = c.create_string_buffer(raw)
        super().__init__(c.addressof(self.storage), len(raw), width, height,
                         width * 4 + padding, opaque)


dll = c.CDLL(str(Path(sys.argv[1]).resolve()))
rng = random.Random(11)


class Region(c.Structure):
    _fields_ = [('address', c.c_void_p), ('allocation', c.c_void_p),
                ('allocation_protection', c.c_uint32), ('partition', c.c_uint16),
                ('length', c.c_size_t), ('state', c.c_uint32),
                ('protection', c.c_uint32), ('kind', c.c_uint32)]


def query(ptr):
    region = Region()
    assert c.windll.kernel32.VirtualQuery(c.c_void_p(ptr), c.byref(region), c.sizeof(region)) == c.sizeof(region)
    return region


def protected_png(pixels, level, *, fmt=0, scale=100, mode=0, quick=False, fail=False):
    settings = (c.c_int * 6)(fmt, 91, level, 1, scale, mode)
    data, size = c.c_void_p(), c.c_int()
    code = dll.imagePngBuffer(c.byref(pixels), settings, c.byref(data), c.byref(size), int(quick))
    if fail:
        assert code != 0 and not data.value and size.value == 0
        return
    assert code == 0 and data.value and size.value > 0
    try:
        region = query(data.value)
        assert region.state == 0x1000 and region.protection == 2  # committed, read-only
        assert region.allocation == data.value and region.length == (size.value+mmap.PAGESIZE-1)//mmap.PAGESIZE*mmap.PAGESIZE
        boundary = query(data.value + region.length)
        assert boundary.state == 0x2000 and boundary.allocation == data.value  # reserved, inaccessible
        return c.string_at(data, size.value)
    finally:
        assert c.windll.kernel32.VirtualFree(data, 0, 0x8000)


def encode(pixels, level, fmt=0, threshold=1, scale=100, mode=0, fail=False):
    settings = (c.c_int * 6)(fmt, 91, level, threshold, scale, mode)
    data, size = c.c_void_p(), c.c_int()
    code = dll.imageBuffer(c.byref(pixels), settings, c.byref(data), c.byref(size))
    if fail:
        assert code and not data.value and not size.value
        return
    assert code == 0 and data.value and size.value > 50
    try:
        return c.string_at(data, size.value)
    finally:
        c.windll.ole32.CoTaskMemFree(data)


def decode(png):
    assert png[:8] == b'\x89PNG\r\n\x1a\n'
    i, blocks = 8, []
    while i < len(png):
        n, kind = struct.unpack_from('>I4s', png, i)
        payload = png[i+8:i+8+n]
        assert zlib.crc32(kind + payload) == struct.unpack_from('>I', png, i+8+n)[0]
        if kind == b'IHDR':
            w, h, depth, color, *other = struct.unpack('>IIBBBBB', payload)
            assert depth == 8 and color in (2, 6) and not any(other)
            channels = 3 if color == 2 else 4
        if kind == b'IDAT':
            blocks.append(payload)
        i += n + 12
    assert i == len(png) and kind == b'IEND'
    raw = zlib.decompress(b''.join(blocks))
    width = w * channels
    assert len(raw) == (width + 1) * h
    result = bytearray()
    for start in range(0, len(raw), width+1):
        method = raw[start]
        row = bytearray(raw[start+1:start+1+width])
        if method == 1:
            for x in range(channels, width):
                row[x] = (row[x] + row[x-channels]) & 255
        elif method == 2 and start:
            for x in range(width):
                row[x] = (row[x] + result[x-width]) & 255
        else:
            assert method in (0, 2)
        result.extend(row)
    return w, h, result


def rgb(raw):
    return b''.join(raw[i:i+3][::-1] for i in range(0, len(raw), 4))


def display_png(raw, width, height, stride, level, fail=False):
    storage = c.create_string_buffer(raw)
    data, size = c.c_void_p(), c.c_int()
    result = dll.imageDisplayPng(storage, width, height, stride, len(raw),
                                 level, 3779, 5669, c.byref(data), c.byref(size))
    if fail:
        assert result and not data.value and not size.value
        return
    assert not result and data.value and size.value > 0
    try:
        assert query(data.value).protection == 2
        png = c.string_at(data, size.value)
        assert b'gAMA'+struct.pack('>I', 45455) in png
        assert b'pHYs'+struct.pack('>IIB', 3779, 5669, 1) in png
        return decode(png)
    finally:
        assert c.windll.kernel32.VirtualFree(data, 0, 0x8000)


# Only the last pixel is translucent. Scan past the first row while
# ignoring padding, and keep GDI+ rounding distinct from capture math.
display = bytes((3, 2, 1, 255, 6, 5, 4, 255, 0, 0, 0, 0, 7, 8, 9, 255, 1, 0, 2, 2))
for level in range(10):
    assert display_png(display, 2, 2, 12, level) == (
        2, 2, bytes((1, 2, 3, 255, 4, 5, 6, 255, 9, 8, 7, 255, 255, 0, 127, 2)))
    assert display_png(display[:-1]+b'\xff', 2, 2, 12, level) == (
        2, 2, bytes((1, 2, 3, 4, 5, 6, 9, 8, 7, 2, 0, 1)))
display_png(display[:-1], 2, 2, 12, 1, fail=True)
display_png(display, 2, 2, 7, 1, fail=True)
display_png(display, 2, 2, 12, 10, fail=True)
print('Manual PNG: PArgb rounding, alpha, density, RGB fast path, padding and bounds OK')


for w, h in ((1, 1), (1, 1025), (62, 19), (327, 211), (65535, 1)):
    for raw in (rng.randbytes(4*w*h), b'\x07\x0a\xff\x00' * (w*h)):
        source = Pixels(w, h, raw)
        expected = rgb(raw)
        for level in range(10):
            assert decode(encode(source, level)) == (w, h, expected)
        assert source.storage.raw[:-1] == raw

raw = bytes([0, 0, 0, 0, 64, 0, 128, 128]) + b'pad!' + bytes([0, 255, 0, 255] * 2)
source = Pixels(2, 2, raw, 0, 4)
assert decode(encode(source, 1))[2] == bytes([0, 0, 0, 0, 255, 0, 128, 128] + [0, 255, 0, 255]*2)
target = Pixels(2, 2, bytes(16))
assert dll.imageThumbnail(c.byref(source), c.byref(target)) == 0
assert target.storage.raw[:8] == bytes([255]*4 + [191, 127, 255, 255])
source.length -= 1
encode(source, 1, fail=True)
source.length += 1
source.stride = 4
encode(source, 1, fail=True)

for w, h in ((1, 1), (1, 5), (5, 1), (37, 53)):
    src = Pixels(w, h, rng.randbytes(w*h*4))
    for mode in range(4):
        width, height = (w*3+1)//2, (h*3+1)//2
        dst = Pixels(width, height, bytes(width*height*4))
        assert dll.imageResize(c.byref(src), c.byref(dst), 150, mode) == 0
        assert decode(encode(src, 3, scale=150, mode=mode)) == (
            width, height, rgb(dst.storage.raw[:-1]))
        dst.length -= 1
        assert dll.imageResize(c.byref(src), c.byref(dst), 150, mode) != 0
assert encode(src, 1, 2).startswith(b'\xff\xd8')
assert encode(src, 1, 2, 100) == encode(src, 1)
encode(src, 10, fail=True)
encode(src, 1, mode=4, fail=True)
encode(src, 1, scale=801, fail=True)
protected_png(src, 1, fmt=1, fail=True)
protected_png(src, 10, fail=True)
protected_png(src, 1, scale=801, fail=True)
for w, h in ((1, 1), (1, 1024), (128, 128), (1280, 360)):
    for raw in (bytes(w*h*4), rng.randbytes(w*h*4)):
        pixels = Pixels(w, h, raw)
        for level in (0, 1, 9):
            assert protected_png(pixels, level) == encode(pixels, level)
            assert decode(protected_png(pixels, level, quick=True)) == (w, h, rgb(raw))
print('Protected PNG pages, guard boundary, allocator ownership and byte equality OK')

# Cross the parallel threshold and alternate stored and Huffman blocks.
for w, h in ((679, 257), (680, 257), (21845, 13), (1920, 389)):
    stride = w * 4
    raw = b''.join(rng.randbytes(stride) if (y * w * 3 // 85000) % 2
                   else bytes([y % 256, 20, 30, 255]) * w for y in range(h))
    pixels = Pixels(w, h, raw)
    expected = rgb(raw)
    for level in (1, 9):
        first = encode(pixels, level)
        assert decode(first) == (w, h, expected)
        assert encode(pixels, level) == first
print('PNG CRC, zlib, 10 compression levels, RGB/RGBA, stride, thumbnail, scaling, auto and bounds OK')
