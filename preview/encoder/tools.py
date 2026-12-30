# Run in a clean local build directory with Python 3.12+.
import hashlib, pathlib, zipfile, tarfile
base = pathlib.Path(__file__).resolve().parent
src = base / 'incoming'
for f,sha in {
    'cmake-3.31.6-py3-none-win_amd64.whl': 'bbaed969cef3c427f4f17591feb28db4ae595e3a4bbd45cb35522cee14df6a32',
    'ninja-1.11.1.4-py3-none-win_amd64.whl': '4617b3c12ff64b611a7d93fd9e378275512bb36eff8babff7c83f5116b4f8d66',
    'x265-217c4f9b88a06513afb7ea44d55b832d6618f80c.tar.gz': '2a1891ecaf5e09b1019d8637b9baa763a64a6879a9dea27ed1d56be9931f2e73',
}.items():
    path = src / f
    with path.open('rb') as data:
        if hashlib.file_digest(data, 'sha256').hexdigest() != sha:
            raise SystemExit('wrong SHA256 for '+f)
    if f.endswith('.whl'):
        with zipfile.ZipFile(path) as arc:
            for name in arc.namelist():
                if name.startswith('cmake/data/share/cmake-3.31/Modules/') or name == 'cmake/data/bin/cmake.exe':
                    arc.extract(name, base)
                elif name.endswith('/scripts/ninja.exe'):
                    (base/'cmake/data/bin/ninja.exe').write_bytes(arc.read(name))
    else:
        with tarfile.open(path) as arc:
            arc.extractall(base,filter='data')
