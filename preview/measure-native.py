"""Measure independent, clean archive copies. Only address windows owned by the new PID.

Usage: measure-native.py 1.0.0 ROUNDS --from DIRECTORY (also accepts 3 or 4)."""
from pathlib import Path
import ctypes as ct, ctypes.wintypes as wt
import shutil, csv, time, subprocess, sys, zipfile, hashlib, uuid, statistics, os
here=Path(__file__).resolve().parent
root=here.parents[1]
work=root/'work/sharey-four'
out=root/'outputs/ShareY'
k,u=ct.WinDLL('kernel32',use_last_error=True),ct.WinDLL('user32',use_last_error=True)
P=ct.c_void_p
D=wt.DWORD
class Mem(ct.Structure):
    _fields_=[('cb',D),('faults',D)]+[(v,ct.c_size_t) for v in 'peakws ws pagedPeak paged npPeak np swap peakSwap commit privatews shared'.split()]
class Entry(ct.Structure):
    _fields_=[('size',D),('usage',D),('pid',D),('heap',ct.c_size_t),('module',D),('threads',D),('parent',D),('pri',wt.LONG),('flags',D),('name',wt.WCHAR*260)]
k.OpenProcess.restype=k.CreateToolhelp32Snapshot.restype=k.OpenMutexW.restype=u.FindWindowW.restype=P
u.SetProcessDpiAwarenessContext(P(-4))
def owned(h,pid):
    owner=D()
    return h and u.GetWindowThreadProcessId(P(h),ct.byref(owner)) and owner.value==pid
def post(window,pid,msg,wp=0):
    if not owned(window,pid) or not u.PostMessageW(P(window),msg,wp,0):raise RuntimeError('unowned or closed window')
def tree(pid):
    rows={}
    snap=k.CreateToolhelp32Snapshot(2,0)
    e=Entry();e.size=ct.sizeof(Entry)
    ok=k.Process32FirstW(P(snap),ct.byref(e))
    while ok:
        rows[e.pid]=(e.parent,e.name)
        ok=k.Process32NextW(P(snap),ct.byref(e))
    k.CloseHandle(P(snap))
    if pid not in rows:raise RuntimeError('no app')
    ids={pid}
    while True:
        found=ids|{i for i,(parent,_) in rows.items() if parent in ids}
        if ids==found:break
        ids=found
    return {i:rows[i][1] for i in sorted(ids)}
def memory(pid):
    values=[]
    for i,name in tree(pid).items():
        h=k.OpenProcess(0x410,False,i)
        if not h:raise OSError('cannot query '+name)
        m=Mem();m.cb=ct.sizeof(Mem)
        try:
            if not k.K32GetProcessMemoryInfo(P(h),ct.byref(m),ct.sizeof(m)) or m.privatews==0:raise OSError('memory '+name)
            values.append((name,m.privatews,m.commit))
        finally:k.CloseHandle(P(h))
    return values
def window_resources(pid):
    # One isolated, measured host. Reading the counts does not collect or trim.
    h=k.OpenProcess(0x400,False,pid)
    if not h:raise OSError('Cannot query host handles')
    try:
        handles=D()
        if not k.GetProcessHandleCount(P(h),ct.byref(handles)):raise ct.WinError(ct.get_last_error())
        result=[handles.value]
        for kind in (0,1):
            ct.set_last_error(0)
            value=u.GetGuiResources(P(h),kind)
            if not value and ct.get_last_error():raise ct.WinError(ct.get_last_error())
            result.append(value)
        return result
    finally:k.CloseHandle(P(h))

def window(pid,caption='ShareY'):
    handles=[]
    @ct.WINFUNCTYPE(wt.BOOL,P,P)
    def visit(h,data):
        if owned(h,pid) and u.IsWindowVisible(P(h)):
            title=ct.create_unicode_buffer(100);u.GetWindowTextW(P(h),title,100)
            if title.value==caption:handles.append(h)
        return True
    u.EnumWindows(visit,0)
    return handles[0] if handles else None
def wait_for(fn,timeout=15):
    start=time.monotonic()
    while time.monotonic()-start<timeout:
        value=fn()
        if value:return value
        time.sleep(.08)
    raise TimeoutError(fn)
def many_commands(dev,app,workroot):
    """Populate only a fresh benchmark. Never run or distribute the extra copies."""
    import re, runpy
    kit=runpy.run_path(str(dev),run_name='sharey_local_kit')
    if (not workroot.is_relative_to(work) or not re.fullmatch(r'bench-(?:4|1[.]0[.]0)-[0-9a-f]{6}',workroot.name) or
        not app.resolve().is_relative_to(workroot) or (app/'Data').exists()):
        raise ValueError('Expected an unopened benchmark')
    modules=kit['plain'](app/'Modules',True)
    active=modules/'active.ini'
    original=kit['parse'](kit['read_small'](active))
    if set(original)!={'layout','tool.text-stats'}:
        raise ValueError('Expected the sole approved example')
    sample=original['tool.text-stats']
    kit['verify_modules'](modules,original)
    # Keep the same quick row and the same command as the one-tool run.
    # Putting it last ensures that a truncated parse cannot activate it.
    rows={'layout':original['layout']}
    for index in range(1,64):
        key=f'qa-{index:02d}'
        options=sample.copy()
        for language in kit['LANGS']:
            options[language]=sample[language]+f' {index:02d}'
        rows['tool.'+key]=options
        folder=modules/key
        folder.mkdir()
        shutil.copyfile(modules/'text-stats'/'tool.exe',folder/'tool.exe')
    rows['tool.text-stats']=sample
    data=kit['validate'](rows)
    kit['verify_modules'](modules,rows)
    try:
        kit['validate']({**rows,'tool.qa-64':sample})
    except ValueError:
        pass
    else:
        raise ValueError('Excess module was accepted')
    stage=modules/'catalogue-qa.tmp'
    with stage.open('xb') as out_file:
        out_file.write(data)
    stage.replace(active)
    if kit['parse'](kit['read_small'](active))!=rows or len(rows)!=65:
        raise ValueError('Incomplete fixture')
    print(f'Modules=64 metadata={len(data)} bytes. 64 hashes OK. 65th rejected.',flush=True)


def bench(ver,rounds,full):
    if ver not in (3,4,'1.0.0'):raise ValueError('Expected 3, 4 or 1.0.0')
    stable=ver=='1.0.0'
    release=out/('1.0.0' if stable else f'Preview-1.0.0-{ver}')
    if '--from' in sys.argv:
        release=Path(sys.argv[sys.argv.index('--from')+1]).resolve(strict=True)
        if not (release.is_relative_to(work) or release.is_relative_to(out)):raise ValueError('Choose a local ShareY build')
    archive=release/f'ShareY-Preview-1.0.0-{ver}-win-x64.zip'
    current=release/'ShareY-1.0.0-win-x64.zip'
    if stable or (ver==4 and '--from' in sys.argv and not archive.exists() and current.is_file()):
        archive=current
        stable=True
        ver=4  # Shared shell protocol, tray class and mutex with Preview 4.
    version='1.0.0' if stable else ver
    caption='ShareY' if stable else 'ShareY Preview'
    sha=hashlib.sha256(archive.read_bytes()).hexdigest().upper()
    if sha!=(release/'SHA256.txt').read_text().split()[0]:raise RuntimeError('zip mismatch')
    root=work/('bench-'+str(version)+'-'+uuid.uuid4().hex[:6])
    root.mkdir()
    print(root,flush=True)
    viewer_series='--stress-views' in sys.argv
    extended='--viewer-count' in sys.argv
    limit=200
    if extended:
        limit=int(sys.argv[sys.argv.index('--viewer-count')+1])
        if (not viewer_series or ver!=4 or limit%25 or limit<25 or limit>2500 or full or
            any(v in sys.argv for v in ('--example','--exercise','--appearance','--capture-only','--cycles'))):
            raise ValueError('Use --stress-views --viewer-count 25..2500 (multiple of 25) alone with Preview 4 or 1.0.0')
    views='--views' in sys.argv or viewer_series
    exercise='--exercise' in sys.argv
    sample='--example' in sys.argv or exercise
    many='--many-tools' in sys.argv
    if many and (not exercise or ver!=4):
        raise ValueError('--many-tools requires --exercise with Preview 4 or 1.0.0')
    if sample:
        assert ver==4
        dev=here.parent/'developer-kit/sharey-dev.py'
        if '--sample' in sys.argv:
            sample_path=Path(sys.argv[sys.argv.index('--sample')+1]).resolve(strict=True)
            if sample_path.name!='text-stats.zip' or not sample_path.is_relative_to(work):raise ValueError('Choose a prepared local QA example')
            shutil.copyfile(sample_path,root/'sample.zip')
        else:subprocess.run([sys.executable,dev,'build',dev.parent/'example',root/'sample.zip'],check=True)
        print('Sample sha256',hashlib.sha256((root/'sample.zip').read_bytes()).hexdigest().upper(),flush=True)
        with zipfile.ZipFile(root/'sample.zip') as z:
            digest=hashlib.sha256(z.read('tool.exe')).hexdigest()
    large='--large' in sys.argv
    assert not large or (ver==4 and not exercise and not views)
    tray_cycles='--tray-cycles' in sys.argv
    if tray_cycles and (ver!=4 or sample or views or '--capture-only' in sys.argv or '--cycles' in sys.argv or full):
        raise ValueError('Use --tray-cycles alone or with --large or --library-only on Preview 4 or 1.0.0')
    fixture=work/('on-disk-12500' if large else 'test/run/Data/QA')
    count=12500 if large else 1250
    assert len(list(fixture.iterdir()))==count
    empty=root/'empty';empty.mkdir()
    name=f'ShareY_Preview_{ver}_Tray'
    primary=(u.GetSystemMetrics(0),u.GetSystemMetrics(1))
    dpi=u.GetDpiForSystem()
    w,h=round(1110*dpi/96),round(790*dpi/96)
    if w>=primary[0] or h>=primary[1]:raise RuntimeError('Unexpected screen size')
    def alone():
        handle=k.OpenMutexW(0x100000,False,fr'Local\ShareY_Preview_10{ver}_SideBySide')
        if handle:k.CloseHandle(P(handle))
        if handle or u.FindWindowW(name,None):raise RuntimeError('ShareY already running')
    alone()
    with (root/'memory.csv').open('x',encoding='utf-8-sig',newline='') as stream:
        table=csv.writer(stream,delimiter=';')
        table.writerow(['version','files','state','round','pws','commit','processes','webview','notes','tree']+(['handles','gdi','user'] if extended else []))
        for folder in ((fixture,) if large or views or '--library-only' in sys.argv or exercise else (empty,fixture)):
            for i in range(1,rounds+1):
                alone()
                home=root/f'{folder.name}-{i}'
                with zipfile.ZipFile(archive) as z:
                    z.extractall(home)
                app=home/'ShareY 1.0.0'/'ShareY.exe' if stable else next(home.glob('*/ShareY Preview.exe'))
                if sample:
                    subprocess.run([sys.executable,dev,'add-local',root/'sample.zip','--trust-local','--app',app.parent],
                                   check=True,stdout=subprocess.DEVNULL)
                if exercise:
                    subprocess.run([sys.executable,dev,'layout','--app',app.parent,'--quick','tool.text-stats,ocr,qr,repeat'],
                                   check=True,stdout=subprocess.DEVNULL)
                if many:many_commands(dev,app.parent,root)
                profile=app.parent/'Data';profile.mkdir()
                (profile/'window.txt').write_text(f'64,64,{w},{h},0')
                (profile/'settings.ini').write_text('[Lite]\nFolder='+str(folder)+'\nKeys=0\nCursor=0\nFormat=2\nQuality=92\nFinishOnRelease=1\nSave=1\nCopy=1\nLanguageId=0\nScale=100\nTheme=14\nMode=2\nFontIndex=11\nHeadingFontIndex=11\nShowRecent=1\n',encoding='utf-16')
                if folder==fixture:(profile/'recent-files.txt').write_text(str(folder/('Область-00000.png' if large else 'Рассвет.jpg'))+'\n',encoding='utf-16')
                si=subprocess.STARTUPINFO();si.dwFlags|=subprocess.STARTF_USESHOWWINDOW;si.wShowWindow=0
                p=subprocess.Popen([app,'--tray'],cwd=app.parent,startupinfo=si)
                tray=None
                try:
                    def find():
                        if p.poll() is not None:raise RuntimeError(f'exit {p.returncode}')
                        target=u.FindWindowW(name,caption)
                        return target if owned(target,p.pid) else None
                    tray=wait_for(find)
                    def measure(state,delay=3,visible=False,tool=False):
                        time.sleep(delay)
                        if (profile/'Preview.log').exists():raise RuntimeError('shell error')
                        if visible:
                            hwnd=wait_for(lambda:window(p.pid,caption))
                            r=wt.RECT();u.GetClientRect(P(hwnd),ct.byref(r))
                            if abs(r.right-w)>2 or abs(r.bottom-h)>2:raise RuntimeError(f'size {r.right}x{r.bottom} vs {w}x{h}')
                        elif window(p.pid,caption):raise RuntimeError('still open')
                        stats=memory(p.pid)
                        ws,private=[round(sum(row[j] for row in stats)/1048576,2) for j in (1,2)]
                        browsers=sum('webview' in row[0].lower() for row in stats)
                        row=[version,count if folder==fixture else 0,state,i,ws,private,len(stats),browsers,f'{primary[0]}×{primary[1]}, {dpi} DPI, {w}×{h}, M1, {delay} s',','.join(v[0] for v in stats)]
                        print(*row[:-1],flush=True)
                        if extended:
                            counts=window_resources(p.pid)
                            if visible and min(counts)<1:raise RuntimeError('No window resources')
                            print('Handles GDI USER',*counts,flush=True)
                            row.extend(counts)
                        table.writerow(row);stream.flush()
                        if tool:
                            print('Worker MiB',*[round(ws/1048576,2) for file,ws,_ in stats if file=='tool.exe'],flush=True)
                        if ver==4 and (browsers or len(stats)!=1+int(tool)):raise RuntimeError('Unexpected child process')
                        if ver==3 and visible and not browsers:raise RuntimeError('Browser did not start')
                    measure('Старт в трей')
                    def show(cmd):
                        post(tray,p.pid,0x8021,cmd)
                        target=wait_for(lambda:window(p.pid,caption))
                        if not owned(target,p.pid) or target==tray:raise RuntimeError('window mismatch')
                        u.SetWindowPos(P(target),P(1),0,0,0,0,0x13)
                        return target
                    hwnd=show(107)
                    measure('Захват',5,True)
                    def navigate_test(*options):
                        ps=shutil.which('pwsh.exe')
                        if not ps:raise RuntimeError('PowerShell 7 required')
                        subprocess.run([ps,'-NoProfile','-NonInteractive','-File',here/'qa-appearance.ps1',
                                        '-Window',str(hwnd),'-OwnerId',str(p.pid),'-CopyRoot',app.parent,*options],
                                       check=True,timeout=150 if options else 50,startupinfo=si)
                    if exercise:
                        navigate_test('-ExampleDigest',digest)
                        def worker():
                            for child,exe in tree(p.pid).items():
                                if exe.lower()=='tool.exe':
                                    htool=window(child,'Статистика текста')
                                    if htool:return child,htool
                        child,htool=wait_for(worker)
                        try:
                            measure('Модуль открыт',3,True,True)
                        finally:
                            if owned(htool,child):post(htool,child,0x10)
                            wait_for(lambda:len(tree(p.pid))==1)
                        measure('Модуль закрыт',5,True)
                    if '--appearance' in sys.argv:
                        hwnd=show(106)
                        time.sleep(2)
                        navigate_test()
                        measure('Внешний вид',5,True)
                    if views:
                        hwnd=show(108)
                        measure('Галерея',5,True)
                        if viewer_series:
                            for counter in range(25,limit+1,25):
                                navigate_test('-Viewer','-StressGroup',*(['-UseEnter'] if '--key-views' in sys.argv else []))
                                measure('Просмотр × '+str(counter),3,True)
                            measure('Просмотр после 30 с ожидания',27,True)
                            if extended:
                                post(hwnd,p.pid,0x112,0xF060)
                                wait_for(lambda:not window(p.pid,caption))
                                measure('Трей после просмотров',5)
                                hwnd=show(108)
                                measure('Возврат после просмотров',5,True)
                        else:
                            navigate_test('-Viewer')
                            measure('После 10 открытий и закрытий просмотра',5,True)
                    if '--capture-only' in sys.argv or views or exercise:
                        post(hwnd,p.pid,0x112,0xF060)
                        wait_for(lambda:not window(p.pid,caption))
                        continue
                    show(108)
                    if large:
                        idx=profile/'Gallery.index'
                        wait_for(idx.exists,90)
                        with idx.open('rb') as f:
                            def take():return int.from_bytes(f.read(4),'little')
                            assert take()==3
                            size=0
                            for shift in range(0,35,7):
                                num=f.read(1)[0];size|=(num&127)<<shift
                                if num<128:break
                            assert f.read(size).decode()==str(folder) and take()==count
                    measure('Галерея',5,True)
                    if '--cycles' in sys.argv:
                        assert ver==4
                        for step in range(1,11):
                            show(107)
                            time.sleep(1.5)
                            show(108)
                            if step in (1,5,10):measure('Цикл галереи '+str(step),3,True)
                            else:time.sleep(1.5)
                    time.sleep(.75)
                    post(hwnd,p.pid,0x112,0xF060)
                    wait_for(lambda:not window(p.pid,caption))
                    measure('Трей через 5 с',5)
                    if full:measure('Трей через 60 с',55)
                    hwnd=show(108);measure('Повторное открытие',5,True)
                    if tray_cycles:
                        for n in range(2,11):
                            post(hwnd,p.pid,0x112,0xF060)
                            wait_for(lambda:not window(p.pid,caption))
                            measure('Трей × '+str(n),5)
                            hwnd=show(108)
                            measure('Повторное открытие × '+str(n),5,True)
                finally:
                    if tray and owned(tray,p.pid):post(tray,p.pid,0x10)
                    try:p.wait(12)
                    except subprocess.TimeoutExpired:
                        # This is our private child process handle, never a name or a reused PID.
                        if not owned(tray,p.pid) and not window(p.pid,caption):
                            print('Warning: process outlived all windows',flush=True)
                            p.terminate()
                            p.wait(8)
                            raise RuntimeError('Unclean exit')
                        raise
                    if p.returncode:raise RuntimeError(p.returncode)
                time.sleep(.3)
    print('DONE',root,sha)
if __name__=='__main__':
    bench('1.0.0' if sys.argv[1]=='1.0.0' else int(sys.argv[1]),int(sys.argv[2]),'--long' in sys.argv)
