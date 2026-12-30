"""Keep the selected media engine pinned across incremental Preview builds."""
import hashlib
from pathlib import Path
import shutil

source = Path(__file__).resolve().parent / 'encoder'
COMPACT, ORIGINAL = [line.split()[0] for line in (source / 'approved.txt').read_text('ascii').splitlines()]


def identity(path):
    if not path.is_file() or path.is_symlink():
        raise SystemExit('Missing or redirected media engine: ' + str(path))
    checksum = hashlib.sha256()
    with path.open('rb') as file:
        for data in iter(lambda: file.read(1024 * 1024), b''):
            checksum.update(data)
    digest = checksum.hexdigest().upper()
    if digest not in (COMPACT, ORIGINAL):
        raise SystemExit('Unverified FFmpeg build: ' + digest)
    return digest


def stage_encoder(work, fallback, selected):
    target = work / 'run/engine/ffmpeg.exe'
    stamp = work / 'encoder.sha256'
    if selected:
        path = Path(selected)
    elif stamp.exists() and stamp.read_text('ascii').strip() == COMPACT:
        path = target
    else:
        path = fallback
    digest = identity(path)
    if not selected and path == target and digest != COMPACT:
        raise SystemExit('The selected compact encoder was replaced. Rebuild with -EncoderFile.')
    if path != target:
        if target.is_symlink():
            raise SystemExit('Redirected FFmpeg destination')
        if not target.is_file() or target.stat().st_size != path.stat().st_size or identity(target) != digest:
            target.parent.mkdir(exist_ok=True, parents=True)
            shutil.copy2(path, target)
        if identity(target) != digest:
            raise SystemExit('The media engine changed during staging')
    stamp.write_text(digest + '\n', 'ascii')
    print('FFmpeg:', 'ShareY 9.1' if digest == COMPACT else 'original', digest)


def package_encoder(work):
    run = work / 'run'
    actual = identity(run / 'engine/ffmpeg.exe')
    if (work / 'encoder.sha256').read_text('ascii').strip() != actual:
        raise SystemExit('Unstaged media engine')
    if actual != COMPACT:
        return []
    notices = source / 'licenses'
    pins = (source / 'ENCODER-NOTICES.sha256').read_text('ascii').splitlines()
    if len(pins) != 7:
        raise SystemExit('Missing compact media engine notices')
    entries = []
    for line in pins:
        expected, member = line.split()
        notice = notices / Path(member).name
        if (member != 'licenses/encoder/' + notice.name or notice.suffix != '.txt'
                or member in entries or notice.is_symlink()
                or hashlib.sha256(notice.read_bytes()).hexdigest() != expected):
            raise SystemExit('Invalid media notice ' + member)
        dest = run / member
        dest.parent.mkdir(exist_ok=True, parents=True)
        if not dest.resolve().is_relative_to(run) or dest.is_symlink():
            raise SystemExit('Redirected media engine notice')
        shutil.copy2(notice, dest)
        entries.append(member)
    return entries
