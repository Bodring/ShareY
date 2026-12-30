"""Pack an isolated Preview without copying old profiles, source, or test assets."""
import hashlib
import json
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tempfile
import zipfile
sys.dont_write_bytecode=True
from window_capture import legacy_component
from pdf_capture import skip_pdf_component
from encoder_build import package_encoder

here=Path(__file__).resolve().parent
repo=here.parent
work=Path(sys.argv[1]).resolve()
out=Path(sys.argv[2]).resolve()
run=work/'run'
portable=out/'portable'
archive=out/'ShareY-1.0.0-win-x64.zip'
bundle='ShareY 1.0.0'
product='1.0.0'

def check(ok, message):
    if not ok:
        raise SystemExit(message)
def stream_digest(src):
    hh=hashlib.sha256()
    for b in iter(lambda:src.read(1024*1024),b''):
        hh.update(b)
    return hh.hexdigest().upper()

def digest(path):
    with path.open('rb') as src:
        return stream_digest(src)

def check_version(path):
    """Read the ProductVersion string directly from the Windows version resource."""
    import ctypes as c
    api=c.WinDLL('version.dll')
    size=api.GetFileVersionInfoSizeW(str(path),None)
    check(size>0,'No version resource in '+path.name)
    data=c.create_string_buffer(size)
    ptr=c.c_void_p()
    length=c.c_uint()
    def query(key):
        return api.VerQueryValueW(data,key,c.byref(ptr),c.byref(length)) and ptr.value
    check(api.GetFileVersionInfoW(str(path),0,size,data) and
          query(r'\VarFileInfo\Translation') and length.value>=4,'Invalid version resource in '+path.name)
    language,codepage=c.cast(ptr,c.POINTER(c.c_ushort))[:2]
    check(query(fr'\StringFileInfo\{language:04x}{codepage:04x}\ProductVersion') and
          length.value>0 and c.wstring_at(ptr,length.value).rstrip('\0')==product,
          f'Expected ProductVersion {product} in {path.name}')

def installed_compressor():
    """Use only a local Program Files installation, never PATH or the build tree."""
    if sys.platform!='win32':
        return None
    import ctypes
    try:
        directory=ctypes.create_unicode_buffer(260)
        if ctypes.windll.shell32.SHGetFolderPathW(None,0x26,None,0,directory)!=0: # CSIDL_PROGRAM_FILES
            return None
        exe=Path(directory.value)/'7-Zip'/'7z.exe'
        if not exe.is_absolute() or len(exe.drive)!=2 or ctypes.windll.kernel32.GetDriveTypeW(exe.anchor)!=3:
            return None
        # Inspect each component in order before touching any redirected child.
        for path in [*reversed(exe.parents),exe]:
            if path.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
                return None
        if exe.is_file():
            return exe
    except OSError:
        pass
    return None

def make_zip(stage, members):
    exe=None if '--python-zip' in sys.argv[3:] else installed_compressor()
    if exe is not None:
        # Only explicit, verified paths, including non-ASCII names. The result
        # uses ordinary ZIP Store/Deflate readable by Windows and Python.
        manifest=stage/'members.txt'
        manifest.write_text('\n'.join(members)+'\n',encoding='utf-8')
        target=stage/'compressed.zip'
        try:
            subprocess.run([str(exe),'a','-tzip','-mm=Deflate','-mx9','-mmt=2','-mcu=on',
                            '-scsUTF-8','-bso0','-bsp0',target.name,'@'+manifest.name],
                           cwd=stage,check=True,stdin=subprocess.DEVNULL,timeout=600)
            print('ZIP Deflate via',exe)
            return target
        except (OSError,subprocess.SubprocessError) as error:
            print('Optional compressor unavailable:',error,file=sys.stderr)
    target=stage/'python.zip'
    print('ZIP Deflate via Python')
    with zipfile.ZipFile(target,'x',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for member in members:
            z.write(stage/member,member)
    return target

def check_zip(path,members):
    with zipfile.ZipFile(path) as z:
        check(len(z.filelist)==len(members) and set(z.namelist())==set(members),'Unexpected ZIP contents')
        for item in z.infolist():
            check(item.compress_type in (zipfile.ZIP_STORED,zipfile.ZIP_DEFLATED),'Unsupported ZIP method')
            check(item.filename.isascii() or item.flag_bits & 0x800,'Non-Unicode ZIP entry')
            with z.open(item) as data:
                check(stream_digest(data)==members[item.filename],'ZIP verification failed for '+item.filename)

check((work/'flavor.txt').read_text().strip()=='release','Rebuild -Core -Shell -Release first')
check((repo/'engine/Sunrise.jpg').is_file(),'Missing local compression photo')
check(not portable.exists() and not archive.exists(),'Use a new release directory. Refusing to overwrite an existing portable or ZIP.')
compact = (work/'framework-worker').exists()
if compact:
    import framework_worker
    framework_worker.verify(run)
assembly = 'engine/LiteCapture.exe' if compact else 'engine/LiteCapture.dll'
check((work/'engine.sha256').read_text().strip()==digest(run/assembly),'Rebuild the Preview engine (-Engine).')
for binary in ('ShareY.exe','ShareY.Core.dll',assembly,'engine/GalleryWorker.exe','engine/MarkProject.dll',
               'engine/MarkPaint.dll','engine/ImageExport.dll','engine/ScreenCapture.dll','engine/ShareY.Pdf.dll'):
    check_version(run/binary)
worker=(run/assembly).read_bytes()
renderer=run/'engine/ShareY.Pdf.dll'
check(renderer.is_file() and not renderer.is_symlink() and renderer.resolve().is_relative_to(run),'Missing native PDF renderer')
pdf=renderer.read_bytes()
check(b'Microsoft.Windows.SDK.NET' not in worker and (compact or (run/'engine/WinRT.Runtime.dll').is_file()) and
      all(entry+b'\0' in pdf and entry in worker for entry in (b'pdfOpen',b'pdfSelect',b'pdfRender',b'pdfClose')),
      'Rebuild the PDF renderer and worker (-Engine).')
check(b'screenWindowSource' in worker and b'screenWindowSource\0' in (run/'engine/ScreenCapture.dll').read_bytes() and
      all(name not in worker for name in (b'ShareX.HelpersLib',b'ShareX.ScreenCaptureLib',b'Avalonia.Base')),
      'Rebuild the native window capture worker (-Engine).')
check('ShareY Preview 4'.encode('utf-16-le') in worker,'Not a portable engine')
check('ShareY_Preview_104_SideBySide'.encode('utf-16-le') in (run/'ShareY.Core.dll').read_bytes(),'Not an isolated core')
def exclude_probes(binary, label, commands):
    for command in commands.split():
        check(command.encode('utf-16-le') not in binary, f'{label} includes {command}. Rebuild without -Test.')
exclude_probes(worker, 'Capture worker',
               '--preview-queue-fixture --session-test --export-test --png-benchmark '
               '--web-test --pdf-test --self-test --surface-test --sdr-test --hdr-test')
exclude_probes((run/'engine/GalleryWorker.exe').read_bytes(), 'Gallery worker', '--ocr-test')
exclude_probes((run/'ShareY.exe').read_bytes(), 'Shell', '--smoke --media-fixture --render-fixture')
exclude_probes((run/'ShareY.Core.dll').read_bytes(), 'Core', '--render-fixture --render-cancel --render-mark')
check(all(command.encode('utf-16-le') in worker for command in
          ('session','window','monitor','--make-icons','--pdf','--preview-browser',
           'chrome-extension://hbcfmjnpkalbhmkajkclhcehjihongek/','render@sharey.local',
           '--storage','--deliver','--movie-trim','--movie-recover')),
      'Capture worker is missing a live command')
gallery=(run/'engine/GalleryWorker.exe').read_bytes()
check(all(command.encode('utf-16-le') in gallery for command in
          ('--preview-jobs','--preview-read','--preview-scan','--preview-encode')),
      'Gallery worker is missing a live command')
check(b'imagePreviewPixels' in (run/'engine/ImageExport.dll').read_bytes() and b'imagePreviewPixels' in (run/'engine/GalleryWorker.exe').read_bytes(),'Missing native sample encoder')
check(b'imagePngBuffer' in (run/'engine/ImageExport.dll').read_bytes() and b'imagePngBuffer' in worker,'Mismatch between PNG worker and allocator')
check(b'imageDisplayPng\0' in (run/'engine/ImageExport.dll').read_bytes() and
      'imageDisplayPng'.encode('utf-16-le') in (run/'ShareY.exe').read_bytes(),
      'Rebuild the shell and image encoder together for manual PNG copies')
core=(run/'ShareY.Core.dll').read_bytes()
check(b'PV_QrLuma\0' in core,'Rebuild the QR luminance converter (-Core).')
check(b'projectWritePng\0' in (run/'engine/MarkProject.dll').read_bytes() and b'projectWritePng\0' in core,'Missing PNG project support')
check(all(entry+b'\0' in core for entry in (b'PV_DecodeRegion',b'PV_DecodePng',b'PV_EditPng',b'PV_EditFile',b'PV_StartPlayer',b'PV_Symbol',b'PV_BlurBackdrop',b'PV_CatalogStill',b'PV_CatalogNext',b'PV_WatchClip')),'Missing image, backdrop or playback code')
check(b'\x0cShareYLayout\x012\x00\x00' in (run/'ShareY.exe').read_bytes(),'Missing layout API 2')
check(not (run/'ShareY.exe').is_symlink(),'Unexpected executable')
check((work/'preview4.variant').read_text().strip()=='desktop','Test tree')
for path in ['ShareY.exe','ShareY.Core.dll',assembly]:
    content=(run/path).read_bytes().lower()
    for term in ['layoutstudio','sharey-dev.py','studio-test','text-stats.zip','webview2','sharey.html','sxl_main_2','--classic','--page=','sharey_preview_3_tray']:
        check(not any(term.encode(e) in content for e in ('ascii','utf-16-le')),'Forbidden dependency or route '+term+' in '+path)
entries=['ShareY.exe','ShareY.exe.config','ShareY.Core.dll','LICENSE','engine/ShareY.Pdf.dll']
entries.extend(package_encoder(work))
entries.append('Browser/README.txt')
locales=('en','ru','de','es','fr','zh_CN')
for family in ('Chromium','Firefox'):
    folder='Browser/'+family+'/'
    entries.extend(folder+item for item in ('background.js','icon.png','manifest.json'))
    entries.extend(folder+'_locales/'+locale+'/messages.json' for locale in locales)
for folder in ['Fonts','IconPacks','licenses','engine']:
    if compact and folder=='engine':
        entries.extend('engine/'+name for name in sorted(framework_worker.ENGINE) if name!='ShareY.Pdf.dll')
        entries.append('licenses/worker-MIT.txt')
        continue
    entries += [p.relative_to(repo).as_posix() for p in sorted((repo/folder).rglob('*'))
                if p.is_file() and p.relative_to(repo).as_posix()!='engine/Example.jpg'
                and not (folder=='engine' and (legacy_component(p.name) or skip_pdf_component(p.name)))]
for name in entries:
    src=run/name
    check('webview' not in name.lower() and src.name.lower()!='app.html','Browser host leaked: '+name)
    check(src.name.lower() not in ('tool.exe','layoutstudio.exe','verify-kit.py','build-studio.ps1','sharey-dev.py','module.ini','text-stats.zip'),'Development tool leaked: '+name)
    check(src.is_file() and not src.is_symlink() and src.resolve().is_relative_to(run),'Invalid source '+name)
    check(src.suffix.lower() not in ('.log','.ini','.pdb','.bak','.tmp','.dmp','.lnk','.cache','.bmp','.py','.cs','.ps1','.psm1','.cjs','.sln','.csproj','.h','.c','.cpp') and
          not any(u in name.lower().split('/') for u in ('data','qa','.git','profile','webview2','modules','developer-kit','developer')),'Unexpected file '+name)

# The browser needs the default messages even when the OS uses another language.
# Do not ship an old background script next to a newer manifest or translation.
for name in entries:
    if name.startswith('Browser/') and name!='Browser/README.txt':
        check((run/name).read_bytes()==(repo/name).read_bytes(),'Restage browser files: '+name)
for family in ('Chromium','Firefox'):
    root=run/'Browser'/family
    manifest=json.loads((root/'manifest.json').read_text('utf-8'))
    check(manifest.get('default_locale')=='en' and manifest.get('description')=='__MSG_description__',
          'Missing default locale in '+family)
    for locale in locales:
        content=json.loads((root/'_locales'/locale/'messages.json').read_text('utf-8'))
        if locale=='en': keys=set(content)
        check(set(content)==keys and 'description' in content and 'error_page' in content and
              all(isinstance(c.get('message'),str) and c['message'].strip() for c in content.values()),
              'Incomplete extension translation '+family+'/'+locale)

out.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(prefix='.pack-',dir=out) as temp:
    stage=Path(temp)
    folder=stage/bundle
    for name in entries:
        dst=folder/name
        dst.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(run/name,dst)
    readme='ПЕРЕД ЗАПУСКОМ.txt'
    (folder/readme).write_text((here/'PREVIEW-RU.txt').read_text('utf8'),encoding='utf-8-sig')
    entries.append(readme)
    hashes={name:digest(folder/name) for name in entries}
    members={f'{bundle}/{name}':value for name,value in hashes.items()}
    print('Staged',len(entries),'files',flush=True)
    compressed=make_zip(stage,members)
    check_zip(compressed,members)
    folder.rename(portable)
    compressed.rename(archive)
summary=[f'{digest(archive)}  {archive.name}']
for name in sorted(entries):
    summary.append(f'{hashes[name]}  portable/{name}')
(out/'SHA256.txt').write_text('\n'.join(summary)+'\n',encoding='utf8')
print(summary[0],archive.stat().st_size,'bytes')
