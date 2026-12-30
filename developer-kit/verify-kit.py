"""Exercise the CLI using a disposable ShareY 1.0.0 or Preview 4 copy. Never start ShareY."""
from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile
import zipfile
import shutil
import os

sys.stdout.reconfigure(encoding='utf-8')
kit = Path(__file__).resolve().parent
host = Path(sys.argv[1])
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    app = root / 'App'
    app.mkdir()
    names = ('ShareY.exe', 'ShareY Preview.exe')
    hosts = [name for name in names if os.path.lexists(host/name)]
    assert len(hosts) == 1, 'Supply a single release or Preview installation'
    for name in (hosts[0], 'ShareY.Core.dll'):
        shutil.copyfile(host / name, app / name)
    active = app / 'Modules' / 'active.ini'
    def run(*args, reject=False):
        original = active.read_bytes() if active.exists() else b''
        p = subprocess.run([sys.executable, kit/'sharey-dev.py', *args], cwd=root,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, encoding='utf-8',
                           env={**os.environ, 'PYTHONUTF8':'1'})
        if reject:
            assert p.returncode and 'Traceback' not in p.stdout, p.stdout
            assert original == (active.read_bytes() if active.exists() else b'')
        else:
            assert p.returncode == 0, p.stdout
        print('OK', 'reject' if reject else 'accept', *args)
        return p.stdout
    run('new', 'test-tool', 'Test project')
    run('new', 'nul', 'reserved', reject=True)
    run('new', '../../x', 'escape', reject=True)
    run('build', 'Test project', 'new.zip')
    run('check', 'new.zip')
    run('build', kit/'example', 'sample.zip')
    run('check', 'sample.zip')
    with zipfile.ZipFile(root/'sample.zip') as z:
        meta, exe = z.read('module.ini'), z.read('tool.exe')
    for title, contents, binary in [
            ('api',meta.replace(b'api=1', b'api=2'),exe),
            ('changed',meta,exe+b'!'),
            ('id',meta.replace(b'text-stats',b'../x'),exe),
            ('script',meta+b'command=example.exe\n',exe),
            ('duplicate',meta+b'api=1\n',exe),
            ('large',meta+b' '*65536,exe),
            ('path',meta,exe)]:
        path = title+'.zip'
        with zipfile.ZipFile(root/path,'x') as z:
            z.writestr('module.ini',contents)
            z.writestr('tool.exe',binary)
            if title == 'path':
                z.writestr('../dummy','')
        run('add-local',path,'--app','App','--trust-local',reject=True)
    run('add-local','sample.zip','--app','App',reject=True)
    add = ('add-local','sample.zip','--app','App','--trust-local')
    run(*add)
    run(*add,reject=True)
    assert not (app/'Data').exists()
    run('layout','--app','App','--quick','ocr,ocr,qr,repeat',reject=True)
    run('layout','--app','App','--quick','ocr,qr,unknown,repeat',reject=True)
    run('layout','--app','App','--sidebar','label,record,picker',reject=True)
    run('layout','--app','App','--quick','tool.text-stats,ocr,qr,repeat',
        '--sidebar','label,gallery,record,picker,tool.text-stats')
    info = run('inspect','--app','App')
    assert 'quick=tool.text-stats' in info and hashlib.sha256(exe).hexdigest() in info
    run('export-layout', 'before.ini', '--app', 'App')
    before = (root/'before.ini').read_bytes()
    assert before.startswith(b'[layout]') and b'api=1' in before and b'sha256' not in before and b'[tool.' not in before
    for output in ('before.ini','App/backup.ini','App/Modules/active.ini','malformed.exe'):
        run('export-layout',output,'--app','App',reject=True)
    for sections in ('-settings', 'look,look', 'region,-region', 'region,fake', 'region,', 'look,--region'):
        run('layout','--app','App','--sections='+sections,reject=True)
    run('layout','--app','App','--sections','settings,-browser,look','--frame','M3a','--density','compact')
    assert 'api=2' in run('inspect','--app','App')
    current = active.read_bytes()
    run('export-layout','after.ini','--app','App')
    after = (root/'after.ini').read_bytes()
    assert b'frame=M3a' in after and b'density=compact' in after and b'[tool.' not in after
    for bad in (b'api=2\ncommand=tool.exe',b'api=1\nframe=M3a',b'api=2\nframe=M4',
                b'api=2\ndensity=0',b'api=2\nquick=tool.unknown,part,ocr,qr',
                b'api=2\nsections=-settings',b'api=2\n[tool.xy]\nen=Title',
                b'api=2\n[layout]\napi=2',b'api=3',b'api=2\n' + b' '*65536):
        (root/'bad.ini').write_bytes(b'[layout]\n'+bad)
        run('apply-layout','bad.ini','--backup','unused.ini','--app','App',reject=True)
        assert not (root/'unused.ini').exists()
    old_exe = app/hosts[0]
    other = next(name for name in names if name != hosts[0])
    old_exe.rename(app/other)
    run('check-layout','after.ini','--app','App')
    old_exe.write_bytes(b'ambiguous')
    run('inspect','--app','App',reject=True)
    old_exe.unlink()
    (app/other).rename(old_exe)
    for name in names:
        second = root/'Second'
        second.mkdir(exist_ok=True)
        (second/name).write_bytes(b'marker')
        run('export-layout','Second/unsafe.ini','--app','App',reject=True)
        assert not (second/'unsafe.ini').exists()
        (second/name).unlink()
    exe_bytes = old_exe.read_bytes()
    old_exe.write_bytes(exe_bytes.replace(b'ShareYLayout',b'MissingField'))
    run('check-layout','after.ini','--app','App',reject=True)
    old_exe.write_bytes(exe_bytes)
    run('check-layout','before.ini','--app','App')
    for backup in ('before.ini','App/draft.ini'):
        run('apply-layout','before.ini','--backup',backup,'--app','App',reject=True)
    assert current == active.read_bytes()
    run('apply-layout','before.ini','--backup','copy.ini','--app','App')
    assert after == (root/'copy.ini').read_bytes() and (root/'before.ini').read_bytes() == before
    run('apply-layout','copy.ini','--app','App')
    assert current == active.read_bytes() and not (app/'Data').exists()
    run('disable','text-stats','--app','App')
    run('apply-layout','copy.ini','--app','App',reject=True)
    assert 'tool.' not in run('inspect','--app','App')
    run(*add)
    run('layout','--app','App','--reset')
    assert 'sidebar=' not in run('inspect','--app','App')
    for preset in sorted((kit/'layouts').glob('*.ini')):
        run('check-layout',preset,'--app','App')
    (app/'Modules/text-stats/tool.exe').write_bytes(exe+b'!')
    run('inspect','--app','App',reject=True)
    run('apply-layout','before.ini','--app','App',reject=True)
    assert not (app/'Data').exists()
    print('DONE')
