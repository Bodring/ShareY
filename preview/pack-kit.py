"""Package the developer tools separately. Pass a directory containing build/LayoutStudio.exe."""
import hashlib
from pathlib import Path
import sys
import zipfile

here = Path(__file__).resolve().parent
kit = here.parent / 'developer-kit'
inputs = {
    name: kit / name for name in (
        'README.md', 'sharey-dev.py', 'verify-kit.py', 'ToolHost.cs', 'Tool.manifest',
        'StudioDocument.cs', 'LayoutStudio.cs', 'StudioPreview.cs', 'build-studio.ps1',
        'template/module.ini', 'template/Tool.cs', 'example/module.ini', 'example/Tool.cs',
        'layouts/capture.ini', 'layouts/record.ini', 'layouts/review.ini'
    )
}
folder = Path(sys.argv[1]).resolve(strict=True)
inputs['LayoutSpec.cs'] = here / 'LayoutSpec.cs'
inputs['LayoutStudio.exe'] = folder / 'build/LayoutStudio.exe'
exe = inputs['LayoutStudio.exe'].read_bytes()
if not exe.startswith(b'MZ') or '--test'.encode('utf-16le') in exe:
    raise ValueError('Build LayoutStudio without -Test')
output = folder / 'ShareY-Developer-Kit-2.zip'
hashes = {}
with zipfile.ZipFile(output, 'x', zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
    for name, source in sorted(inputs.items()):
        data = source.read_bytes()
        hashes[name] = hashlib.sha256(data).hexdigest().upper()
        archive.writestr(name, data)
    archive.writestr('SHA256.txt', ''.join(f'{digest}  {name}\n' for name, digest in hashes.items()))
with zipfile.ZipFile(output) as archive:
    assert archive.testzip() is None
    assert set(archive.namelist()) == set(hashes) | {'SHA256.txt'}
    for name, digest in hashes.items():
        assert hashlib.sha256(archive.read(name)).hexdigest().upper() == digest
print(output, len(inputs), hashlib.sha256(output.read_bytes()).hexdigest().upper())
