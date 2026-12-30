"""Run the actual packaged GalleryWorker on anonymous pipes and synthetic pixels.
Only for a trusted local ShareY build. No GUI, clipboard, accounts, or test switches.
"""
import argparse
import hashlib
from pathlib import Path
import random
import re
import struct
import subprocess
import time


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def call(worker, command, data, *, split=0, reject=False):
    with subprocess.Popen([worker, *command], cwd=worker.parent, stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          creationflags=subprocess.CREATE_NO_WINDOW) as child:
        try:
            if split:
                child.stdin.write(data[:split])
                child.stdin.flush()
                # Let a blocked receiver wake up before writing the other half.
                time.sleep(.06)
            out, err = child.communicate(memoryview(data)[split:], timeout=60)
        except BaseException:
            child.kill()
            child.communicate()
            raise
        why = f"{command[0]} prefix {split}, exit {child.returncode}, response {len(out)} bytes"
        if reject:
            require(0 < child.returncode < 256 and not out and not err, "Invalid packet accepted or crashed: " + why)
        else:
            require(child.returncode == 0 and out and not err, "Rejected a complete packet: " + why)
        return out


def code_image(width, height, negative):
    path = Path(__file__).resolve().parents[1] / "src/tests/QRPatterns.h"
    blob = path.read_text("utf-8-sig").split("qrTest0[]={", 1)[1].split("};", 1)[0]
    matrix = re.findall(r'"([.#]+)"', blob)
    require(len(matrix) == 37 and all(len(row) == 37 for row in matrix), "Missing test symbol")
    paper, ink = b"\xed\xfa\xfb\xff", b"\x51\x28\x25\xff"
    if negative:
        paper, ink = ink, paper
    data = bytearray(struct.pack("<4I", 12 + width * height * 4, width, height, 2))
    row = paper * width
    scale = 8
    top, left = 48, 56
    for y in range(height):
        i = (y - top) // scale
        if 0 <= i < len(matrix):
            code = b"".join((ink if c == "#" else paper) * scale for c in matrix[i])
            data.extend(row[:left*4] + code + row[left*4+len(code):])
        else:
            data.extend(row)
    return data


def scan(worker):
    cmd = ("--preview-scan", "en-US")
    for width, height, negative in ((512, 400, False), (400, 4097, True), (8193, 400, False)):
        data = code_image(width, height, negative)
        ref = call(worker, cmd, data)
        require(len(ref) == 8+17812 and struct.unpack_from("<II", ref) == (1, 1), "Missing QR code")
        left, top, right, bottom = struct.unpack_from("<4i", ref, 8)
        require(56 <= left < right <= 56+37*8 and 48 <= top < bottom <= 48+37*8, "Invalid QR bounds")
        require(ref[24:].decode("utf-16-le").split("\0")[0] == "Привет, ShareY!\nLine 2 🙂", "Changed QR text")
        if width == 512:
            for split in (1, 2, 3, 4, 5, 8, 12, 15, 16, 17, 65537):
                require(ref == call(worker, cmd, data, split=split), f"Split at {split} changed QR reply")
        call(worker, cmd, data[:-1], reject=True)
    for header in ((12, 0, 1, 2), (16, 1, 1, 999), (16, 65536, 65536, 2),
                   (16, 1, 2, 2), (12+4*32769, 32769, 1, 2),
                   (12+4*8192*8193, 8192, 8193, 1)):
        call(worker, cmd, struct.pack("<4I", *header)+b"\xff"*4, reject=True)
    for kind in (1, 2):
        # A short message with the largest supported dimensions must not
        # force the entire declared pixel buffer into physical memory.
        call(worker, cmd, struct.pack("<4I", 12+4*8192*8192, 8192, 8192, kind), reject=True)
    print("QR payload, coordinates, inversion, partial headers, wide/tall rows and invalid frames OK")


def encode(worker):
    pixels = bytearray(random.Random(20261230).randbytes(672*288*4))
    pixels[3::4] = b"\xff" * (672*288)

    def render(fmt, jpeg=92, png=1, threshold=2048, zoom=100, kernel=0):
        options = tuple(map(str, (fmt, jpeg, png, threshold, zoom, kernel, 0)))
        out = call(worker, ("--preview-encode", *options), pixels)
        require(len(out) == 16+len(pixels), "Unexpected preview length")
        size, kind, w, h = struct.unpack_from("<4I", out)
        require(kind in (0, 1) and size > 50 and (w, h) == (672*zoom//100, 288*zoom//100), "Preview metadata")
        return size, kind, out[16:]

    for level in (0, 1, 6, 9):
        _, kind, decoded = render(0, png=level)
        require(kind == 0 and decoded == pixels, f"PNG level {level} changed pixels")
    low, high = render(1, jpeg=1), render(1, jpeg=95)
    require(low[0] < high[0] and low[1] == high[1] == 1, "JPEG preview sizes")
    error_low, error_high = (sum(abs(x-y) for x, y in zip(r[2], pixels)) for r in (low, high))
    require(error_low > error_high > 0, "JPEG quality ignored")
    require(render(2, threshold=1)[1] == 1 and render(2, threshold=4096)[1] == 0, "Auto threshold")
    for kernel in range(4):
        require(render(0, zoom=200, kernel=kernel)[1] == 0, "Missing filter output")
    cmd = ("--preview-encode", "1", "95", "1", "2048", "100", "0", "0")
    call(worker, cmd, pixels[:-1], reject=True)
    call(worker, (cmd[0], cmd[1], "0", *cmd[3:]), pixels, reject=True)
    print("PNG levels, JPEG quality, automatic format, filters and truncated preview OK")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path, help="Run or portable directory in a trusted build")
    app = cli.parse_args().folder.resolve()
    worker = app / "engine/GalleryWorker.exe"
    require(worker.is_file(), "Build the GalleryWorker first")
    sha = hashlib.sha256(worker.read_bytes()).hexdigest().upper()
    manifest = app.parent / "SHA256.txt"
    if app.name == "portable" and manifest.is_file():
        require(f"{sha}  portable/engine/GalleryWorker.exe" in manifest.read_text("utf-8-sig").splitlines(),
                "Wrong worker for this manifest")
    print("GalleryWorker SHA256", sha)
    scan(worker)
    encode(worker)
    for data in (b"", b"\0\0", struct.pack("<I", 0), struct.pack("<I", 256*1024*1024+1),
                 struct.pack("<I", 33)+b"x"*33, struct.pack("<I", 65537)+b"\x89PNG\r\n\x1a\n"):
        call(worker, ("--preview-read", "en-US"), data, reject=True)
    print("Short OCR length, size limit, signature and truncated PNG rejected. DONE")


if __name__ == "__main__":
    main()
