"""Local development for ShareY 1.0.0 and Preview 4. No network, no runtime dependency on Python."""
from pathlib import Path
import argparse
import hashlib
import os
import re
import stat
import subprocess
import sys
import tempfile
import unicodedata
import zipfile

KIT = Path(__file__).resolve().parent
HOSTS = ('ShareY.exe', 'ShareY Preview.exe')
QUICK = ('annotate', 'ocr', 'qr', 'repeat')
SIDEBAR = ('label', 'record', 'gallery', 'picker')
SECTIONS = ('settings', 'region', 'after', 'binds', 'format', 'files', 'profiles',
            'look', 'colors', 'video', 'browser', 'about', 'help')
BUILTIN = set(QUICK) | set('scroll multi part hidpi choose picker project pdf browser region'.split())
ICONS = set('window tool-text tool-image tool-magnify format shortcuts settings info recent eyedropper'.split())
LANGS = ('ru', 'en', 'de', 'es', 'fr', 'zh-CN')
META = set(LANGS) | {'version', 'icon'}
LIMIT = 64 * 1024 * 1024


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def valid_id(name):
    require(re.fullmatch('[a-z][a-z0-9-]{0,38}[a-z0-9]', name) and
            not re.fullmatch('con|aux|nul|prn|com[0-9]|lpt[0-9]', name), 'Invalid module ID')
    return name


def plain(path, folder=False):
    info = path.lstat()
    require(not path.is_symlink() and not getattr(info, 'st_file_attributes', 0) &
            (stat.FILE_ATTRIBUTE_REPARSE_POINT | stat.FILE_ATTRIBUTE_OFFLINE | stat.FILE_ATTRIBUTE_DEVICE),
            'Links and offline paths are not supported')
    require(stat.S_ISDIR(info.st_mode) if folder else stat.S_ISREG(info.st_mode), 'Unexpected file type')
    return path


def read_small(path):
    with plain(path).open('rb') as src:
        data = src.read(65537)
    require(1 <= len(data) <= 65536, 'Metadata size out of range')
    return data


def parse(data):
    require(1 <= len(data) <= 65536, 'Metadata size out of range')
    rows, part = {}, None
    for value in data.decode('utf-8').replace('\r\n', '\n').split('\n'):
        line = value.strip()
        if not line or line.startswith('#'):
            continue
        require(len(line) <= 512 and '\r' not in value, 'Invalid line')
        if line.startswith('[') and line.endswith(']'):
            name = line[1:-1]
            require(name not in rows and len(rows) < 65, 'Duplicate or excess section')
            part = rows[name] = {}
        else:
            key, sep, value = line.partition('=')
            key = key.strip()
            require(part is not None and sep and key and key not in part, 'Invalid or duplicate field')
            part[key] = value.strip()
    return rows


def dump(rows):
    lines = []
    for title, row in rows.items():
        lines.append('[' + title + ']')
        lines.extend(k + '=' + v for k, v in row.items())
        lines.append('')
    data = '\n'.join(lines).encode('utf-8')
    require(parse(data) == rows, 'Non-canonical configuration')
    return data


def metadata(row, binary=True):
    allowed = META | ({'sha256'} if binary else set())
    require(set(row) <= allowed, 'Unknown metadata field')
    require(row.get('icon', 'window') in ICONS and 'en' in row, 'Unknown icon or missing en title')
    parts = row.get('version', '').split('.')
    require(2 <= len(parts) <= 4 and all(re.fullmatch('0|[1-9][0-9]{0,8}', p) for p in parts), 'Invalid version')
    if binary:
        require(re.fullmatch('[a-fA-F0-9]{64}', row.get('sha256', '')), 'Invalid digest')
    for key in LANGS:
        if key in row:
            s = row[key]
            require(1 <= len(s.encode('utf-16-le')) <= 96 and s == s.strip() and
                    all(unicodedata.category(ch) not in ('Cc','Cf','Zl','Zp') for ch in s), 'Invalid title')


def descriptor(data, binary):
    rows = parse(data)
    require(set(rows) == {'module'}, 'Expected [module]')
    row = rows['module']
    require(row.pop('api', '') == '1', 'Unsupported API')
    name = valid_id(row.pop('id', ''))
    metadata(row, binary)
    return name, row


def validate(rows):
    layout = rows.get('layout', {})
    version = layout.get('api')
    keys = {'api', 'quick', 'sidebar'}
    if version == '2':
        keys.update(('frame', 'density', 'sections'))
    require(version in ('1', '2') and set(layout) <= keys, 'Invalid layout')
    require(layout.get('frame', 'M1') in ('M1', 'M2', 'M3a'), 'Unknown window style')
    require(layout.get('density', 'normal') in ('normal','compact'), 'Unknown density')
    if 'sections' in layout:
        items = layout['sections'].split(',')
        ids = [s.removeprefix('-') for s in items]
        require(len(ids) == len(set(ids)) and set(ids) <= set(SECTIONS) and
                '-settings' not in items, 'Invalid section order or hidden Settings')
    installed = set(rows) - {'layout'}
    for section in installed:
        require(section.startswith('tool.'), 'Unknown section')
        valid_id(section[5:])
        metadata(rows[section])
    q = layout.get('quick', ','.join(QUICK)).split(',')
    nav = layout.get('sidebar', ','.join(SIDEBAR)).split(',')
    require(len(q) == len(set(q)) == 4 and set(q) <= (BUILTIN | installed), 'Invalid quick commands')
    require(4 <= len(nav) <= 6 and len(nav) == len(set(nav)) and
            set(SIDEBAR) <= set(nav) <= (set(SIDEBAR) | installed), 'Invalid sidebar')
    return dump(rows)


def binary_hash(data):
    require(256 <= len(data) <= LIMIT and data.startswith(b'MZ'), 'Expected a Windows executable')
    return hashlib.sha256(data).hexdigest()


def unpack(path):
    require(plain(path).stat().st_size <= LIMIT + 131072, 'Package too large')
    with zipfile.ZipFile(path) as z:
        require(sorted(z.namelist()) == ['module.ini', 'tool.exe'], 'Unexpected package contents')
        for info in z.infolist():
            require(info.compress_type in (zipfile.ZIP_DEFLATED, zipfile.ZIP_STORED) and
                    not info.flag_bits & 1 and info.file_size <= (65536 if info.filename == 'module.ini' else LIMIT),
                    'Unsupported ZIP entry')
        name, row = descriptor(z.read('module.ini'), True)
        binary = z.read('tool.exe')
        require(binary_hash(binary) == row['sha256'].lower(), 'Executable digest mismatch')
    return name, row, binary


def scaffold(name, directory):
    valid_id(name)
    directory.mkdir()
    (directory / 'module.ini').write_bytes(read_small(KIT / 'template/module.ini').replace(b'example-tool', name.encode()))
    (directory / 'Tool.cs').write_bytes(read_small(KIT / 'template/Tool.cs'))


def build(directory, out):
    name, row = descriptor(read_small(plain(directory, True) / 'module.ini'), False)
    source = plain(directory / 'Tool.cs').resolve()
    fx = Path(os.environ['WINDIR']) / 'Microsoft.NET/Framework64/v4.0.30319'
    compiler = plain(fx / 'csc.exe')
    def literal(s):
        return '"' + ''.join('\\u%04x' % int.from_bytes(b, 'little') for b in
                             (s[i:i+2] for i in range(0,len(s),2))) + '"'
    titles = ','.join(literal(row.get(k, row['en']).encode('utf-16-le')) for k in LANGS)
    with tempfile.TemporaryDirectory() as tmp:
        temp = Path(tmp)
        (temp / 'Title.cs').write_text('internal static class ToolTitle {internal static string Localized(){'
            'return ToolHost.Pick(' + titles + ');}}', encoding='ascii')
        subprocess.run([compiler, '/nologo', '/noconfig', '/nostdlib', '/codepage:65001', '/target:winexe',
                        '/platform:x64', '/optimize+', '/out:tool.exe', '/win32manifest:' + str(KIT / 'Tool.manifest'),
                        *['/r:' + str(fx / (m + '.dll')) for m in
                          ('mscorlib', 'System', 'System.Core', 'System.Drawing', 'System.Windows.Forms')],
                        KIT / 'ToolHost.cs', 'Title.cs', source], check=True, cwd=temp)
        binary = (temp / 'tool.exe').read_bytes()
    row['sha256'] = binary_hash(binary)
    content = dump({'module': {'api': '1', 'id': name, **row}})
    with zipfile.ZipFile(out, 'x', zipfile.ZIP_DEFLATED) as z:
        z.writestr('module.ini', content)
        z.writestr('tool.exe', binary)
    unpack(out)
    print(name, row['version'], row['sha256'], out)


def host_exe(app):
    found = [app / name for name in HOSTS if os.path.lexists(app / name)]
    require(len(found) == 1, 'Expected exactly one ShareY.exe or ShareY Preview.exe')
    return plain(found[0])


def target(app):
    app = plain(app.absolute(), True)
    require(app.drive and not app.drive.startswith('\\'), 'Use a local copy')
    host_exe(app)
    core = plain(app / 'ShareY.Core.dll')
    require(core.stat().st_size < LIMIT and
            'ShareY_Preview_104_SideBySide'.encode('utf-16-le') in core.read_bytes(), 'Expected ShareY 1.0.0 or Preview 4')
    root = app / 'Modules'
    rows = {'layout': {'api':'1'}}
    if os.path.lexists(root):
        active = plain(root, True) / 'active.ini'
        if os.path.lexists(active):
            rows = parse(read_small(active))
    validate(rows)
    return root, rows


def read_tool(root, name):
    path = plain(plain(root / name, True) / 'tool.exe')
    require(path.stat().st_size <= LIMIT, 'Executable too large')
    return binary_hash(path.read_bytes())


def verify_modules(root, rows):
    for key in sorted(rows.keys() - {'layout'}):
        require(read_tool(root, key[5:]) == rows[key]['sha256'].lower(), 'Digest mismatch for ' + key)


def ensure_version(root, rows):
    # The first Preview 4 only understands the quick and sidebar fields.
    if rows['layout']['api'] == '2' or 'hidpi' in rows['layout'].get('quick', '').split(','):
        exe = host_exe(root.parent)
        require(exe.stat().st_size < LIMIT and b'\x0cShareYLayout\x012\x00\x00' in exe.read_bytes(),
                'Layout 2 requires ShareY Preview 4 Update 1 or newer')


def save_snapshot(out, root, layout):
    # Never put a snapshot into the binary tree or its private Data directory.
    require(out.suffix.lower() == '.ini' and not out.resolve().is_relative_to(root.parent.resolve()),
            'Choose an external .ini file')
    require(not any(os.path.lexists(parent / name) for parent in out.resolve().parents for name in HOSTS),
            'Choose a file outside all ShareY installations')
    with out.open('xb') as f:
        f.write(dump({'layout': layout}))


def merge_snapshot(path, rows):
    data = parse(read_small(path))
    require(set(data) == {'layout'}, 'A layout preset must contain only [layout]')
    result = dict(rows)
    result['layout'] = data['layout']
    validate(result)
    return result


def describe(rows):
    row = rows['layout']
    print('Frame', row.get('frame','M1'), 'density', row.get('density','normal'))
    print('Quick', row.get('quick', ','.join(QUICK)))
    print('Sidebar', row.get('sidebar', ','.join(SIDEBAR)))
    sections = row.get('sections', '').split(',') if 'sections' in row else []
    present = {s.removeprefix('-') for s in sections}
    print('Sections', ','.join(sections+[s for s in SECTIONS if s not in present]))


def change(args):
    root, rows = target(args.app)
    layout = rows['layout']
    payload = None
    active = root / 'active.ini'
    original = read_small(active) if os.path.lexists(active) else None
    # Require the same valid state throughout a read-modify-write operation.
    require((parse(original) if original is not None else {'layout':{'api':'1'}}) == rows,
            'Configuration changed. Retry.')
    if args.action == 'export-layout':
        save_snapshot(args.output, root, layout)
        describe(rows)
        return
    if args.action in ('check-layout', 'apply-layout'):
        old = layout
        rows = merge_snapshot(args.preset, rows)
        ensure_version(root, rows)
        verify_modules(root, rows)
        describe(rows)
        if args.action == 'check-layout':
            return
        if args.backup:
            save_snapshot(args.backup, root, old)
    elif args.action == 'add-local':
        name, row, payload = unpack(args.package)
        require('tool.'+name not in rows, 'Module already active')
        rows['tool.'+name] = row
    elif args.action == 'disable':
        key = 'tool.' + valid_id(args.name)
        require(key in rows, 'Unknown module')
        del rows[key]
        if key in layout.get('quick', '').split(','):
            used = layout['quick'].split(',')
            used[used.index(key)] = next(k for k in QUICK if k not in used)
            layout['quick'] = ','.join(used)
        if key in layout.get('sidebar', '').split(','):
            layout['sidebar'] = ','.join(x for x in layout['sidebar'].split(',') if x != key)
    elif args.action == 'layout':
        fields = ('quick', 'sidebar', 'sections', 'density', 'frame')
        require(args.reset or any(getattr(args, k) is not None for k in fields), 'Choose fields or --reset')
        if args.reset:
            layout.clear()
            layout['api'] = '1'
        if any(getattr(args, k) is not None for k in fields[2:]):
            layout['api'] = '2'
        for field in fields:
            if getattr(args, field) is not None:
                layout[field] = getattr(args, field)
    elif args.action == 'inspect':
        ensure_version(root, rows)
        verify_modules(root, rows)
        print(validate(rows).decode('utf-8'))
        return
    data = validate(rows)
    ensure_version(root, rows)
    root.mkdir(exist_ok=True)
    plain(root, True)
    if payload is not None:
        folder = root / name
        if os.path.lexists(folder):
            require(read_tool(root, name) == row['sha256'].lower(), 'Different tool already present')
        else:
            folder.mkdir()
            with (plain(folder, True) / 'tool.exe').open('xb') as f:
                f.write(payload)
    with tempfile.NamedTemporaryFile(dir=root, delete=False) as f:
        f.write(data)
        temp = Path(f.name)
    try:
        current = read_small(active) if os.path.lexists(active) else None
        require(current == original, 'Configuration changed. Retry.')
        os.replace(temp, active)
    finally:
        temp.unlink(missing_ok=True)
    print('OK', args.action, root / 'active.ini')


def main():
    cmd = argparse.ArgumentParser(description=__doc__)
    commands = cmd.add_subparsers(dest='action', required=True)
    create = commands.add_parser('new')
    create.add_argument('name')
    create.add_argument('directory', type=Path)
    compile_tool = commands.add_parser('build')
    compile_tool.add_argument('directory', type=Path)
    compile_tool.add_argument('output', type=Path)
    commands.add_parser('check').add_argument('package', type=Path)
    for action in ('add-local','layout','disable','inspect','export-layout','check-layout','apply-layout'):
        task = commands.add_parser(action)
        task.add_argument('--app', required=True, type=Path)
        if action == 'add-local':
            task.add_argument('package', type=Path)
            task.add_argument('--trust-local', required=True, action='store_true',
                              help='I trust the executable and its source. No sandbox or signature check.')
        elif action == 'layout':
            task.add_argument('--quick')
            task.add_argument('--sidebar')
            task.add_argument('--sections')
            task.add_argument('--density', choices=('normal', 'compact'))
            task.add_argument('--frame', choices=('M1', 'M2', 'M3a'))
            task.add_argument('--reset', action='store_true')
        elif action == 'export-layout':
            task.add_argument('output', type=Path)
        elif action in ('check-layout','apply-layout'):
            task.add_argument('preset', type=Path)
            if action == 'apply-layout':
                task.add_argument('--backup', type=Path)
        elif action == 'disable':
            task.add_argument('name')
    args = cmd.parse_args()
    if args.action == 'new':
        scaffold(args.name, args.directory)
    elif args.action == 'build':
        build(args.directory, args.output)
    elif args.action == 'check':
        name, row, _ = unpack(args.package)
        print('OK', name, row['version'], row['sha256'])
    else:
        change(args)


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    try:
        main()
    except (ValueError, OSError, zipfile.BadZipFile, subprocess.CalledProcessError) as exc:
        sys.exit('Error: ' + str(exc))
