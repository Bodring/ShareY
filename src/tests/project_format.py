"""Independent plistlib check after projects.ps1. Uses only the Python standard library."""
import ctypes as ct
from copy import deepcopy
from pathlib import Path
import plistlib
import struct
import sys
import tempfile
import zlib


class Frame(ct.Structure):
    _fields_ = [("width", ct.c_int), ("height", ct.c_int), ("count", ct.c_int),
                ("pixels", ct.c_void_p), ("marks", ct.c_void_p), ("owner", ct.c_void_p)]


def load(path):
    data = path.read_bytes()
    assert data.startswith(b"bplist00")
    return plistlib.loads(data)


def change_size(png, w, h):
    header = png[12:16] + struct.pack(">II", w, h) + png[24:29]
    return png[:12] + header + struct.pack(">I", zlib.crc32(header)) + png[33:]


def verify(repo, samples, temp):
    original = load(repo / "shared/tests/projects/layers.sharey")
    assert original == load(samples / "roundtrip.sharey")
    edited = load(samples / "windows.sharey")
    assert original["image"] == edited["image"]
    assert original["layers"][0] == edited["layers"][0]
    assert edited["layers"][1]["text"] == "Ёж 🐾!"
    assert edited["layers"][1]["style"] == original["layers"][1]["style"]
    assert load(samples / "long2.sharey")["layers"][1]["text"] == "Я" * 65536
    native = load(samples / "native.sharey")
    assert native == load(samples / "resaved.sharey")
    assert native["layers"][9]["source"] == [65, 186]
    assert native["layers"][11]["style"]["cursor"] == "pointing"
    assert native["layers"][-1]["tool"] == "RegionFreehand"
    assert native["layers"][0]["rotation"] == -.25
    assert struct.unpack(">II", (samples / "crop.png").read_bytes()[16:24]) == (280, 200)
    print("Independent read of Windows projects and comparison with Mac fixture OK")

    paint = ct.CDLL(str(repo / "engine/MarkPaint.dll"))
    codec = ct.CDLL(str(repo / "engine/MarkProject.dll"))
    assert paint.markPaintStart()
    path = temp / "test.sharey"
    out = temp / "out.sharey"

    def check(data, valid):
        path.write_bytes(plistlib.dumps(data, fmt=plistlib.FMT_BINARY))
        frame = Frame()
        try:
            ok = codec.projectRead(str(path), ct.byref(frame))
            assert bool(ok) == valid
            if valid:
                assert codec.projectWrite(str(out), ct.byref(frame))
                assert data == load(out)
        finally:
            codec.projectClose(ct.byref(frame))

    try:
        fractional = deepcopy(original)
        fractional["layers"][1]["points"][0] = [4.75, 9.125]
        fractional["layers"][0]["style"]["opacity"] = .625
        check(fractional, True)
        many = deepcopy(original)
        many["layers"] = [original["layers"][1]] * 256
        check(many, True)
        many["layers"].append(original["layers"][1])
        check(many, False)
        check(dict(original, version=2), False)
        for field, value in [("text", "X"*65537), ("rotation", float("nan")),
                             ("tool", "Select"), ("points", [[0, 0], [70000, 1]])]:
            bad = deepcopy(original)
            bad["layers"][1][field] = value
            check(bad, False)
        check(dict(original, image=change_size(original["image"], 32769, 1)), False)
        big = deepcopy(original)
        big["layers"][0]["picture"] = change_size(big["layers"][0]["picture"], 10000, 8000)
        check(big, False)
        with path.open("wb") as file:
            file.truncate(256*1024*1024+1)
        assert not codec.projectRead(str(path), ct.byref(Frame()))
        print("Fractional coordinates, opacity, limits, unsupported version and malformed layers OK")
    finally:
        paint.markPaintStop()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as temp:
        verify(Path(__file__).resolve().parents[2], Path(sys.argv[1]), Path(temp))
