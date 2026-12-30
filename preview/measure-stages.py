"""Benchmark isolated copies of a trusted -Test build or clean package.py output.

Measure time to a responsive visible window, not completion of async thumbnails.
Memory is sampled after --settle seconds. CPU is cumulative for live processes.
"""
from pathlib import Path
import csv, ctypes as c, ctypes.wintypes as w, hashlib, os, time, runpy, subprocess, shutil, tempfile
from PIL import Image
src=Path(__file__).resolve().parent
api=runpy.run_path(str(src/'measure-native.py'))
u,k,P=map(api.get,('u','k','P'))
g=c.WinDLL('gdi32')
for f in (g.CreateCompatibleDC,g.CreateCompatibleBitmap,g.SelectObject,u.GetDC):f.restype=P
def frame(hwnd,pid,file):
    if not api['owned'](hwnd,pid):raise RuntimeError('unowned window')
    h=P(hwnd)
    r=w.RECT()
    u.GetClientRect(h,c.byref(r))
    a,b=r.right,r.bottom
    if not (100<a<=5000 and 100<b<=4000):raise RuntimeError('invalid frame dimensions')
    dc=P(u.GetDC(h))
    mem=P(g.CreateCompatibleDC(dc))
    bmp=P(g.CreateCompatibleBitmap(dc,a,b))
    old=P(g.SelectObject(mem,bmp))
    try:
        if not u.PrintWindow(h,mem,3):raise RuntimeError('PrintWindow failed')
        g.SelectObject(mem,old)
        hdr=(c.c_int*10)(40,a,-b,1|(32<<16))
        buf=c.create_string_buffer(a*b*4)
        if g.GetDIBits(mem,bmp,0,b,buf,hdr,0)!=b:raise RuntimeError('short frame')
        im=Image.frombytes('RGB',(a,b),buf.raw,'raw','BGRX')
        if im.getbbox() is None:raise RuntimeError('blank frame')
        im.save(file)
    finally:
        g.SelectObject(mem,old)
        g.DeleteObject(bmp)
        g.DeleteDC(mem)
        u.ReleaseDC(h,dc)
def cpu(pid):
    total=cycles=0
    for i in api['tree'](pid):
        h=P(k.OpenProcess(0x1000,False,i))
        ts=[c.c_ulonglong() for _ in range(4)]
        try:
            if not k.GetProcessTimes(h,*map(c.byref,ts)):raise c.WinError()
            total+=ts[2].value+ts[3].value
            count=c.c_ulonglong()
            if not k.QueryProcessCycleTime(h,c.byref(count)):raise c.WinError()
            cycles+=count.value
        finally:k.CloseHandle(h)
    return total/10000,cycles
def run(base,exe,out,index,files,width,lang,settle,release,lab,idle,cycles):
    home=lab/'app'
    home.mkdir()
    name='ShareY_Preview_4_Tray'+('' if release else 'QA')
    def alone():
        lock=k.OpenMutexW(0x100000,False,r'Local\ShareY_Preview_104_SideBySide'+('' if release else '_QA'))
        if lock:k.CloseHandle(P(lock))
        if lock or u.FindWindowW(name,None):raise RuntimeError('another Preview session')
    alone()
    for folder in ('engine','Fonts','IconPacks','Browser','licenses'):
        shutil.copytree(base/folder,home/folder)
    for path in (base/'ShareY.Core.dll',exe):shutil.copyfile(path,home/path.name)
    shutil.copyfile(str(exe)+'.config',home/(exe.name+'.config'))
    if release:
        for path in ('LICENSE','ПЕРЕД ЗАПУСКОМ.txt'):shutil.copyfile(base/path,home/path)
        manifest=(base.parent/'SHA256.txt').read_text('utf-8-sig').splitlines()[1:]
        actual=[hashlib.sha256(f.read_bytes()).hexdigest().upper()+'  portable/'+f.relative_to(home).as_posix()
                for f in home.rglob('*') if f.is_file()]
        if sorted(actual)!=sorted(manifest):raise ValueError('package hash mismatch')
    weight=sum(p.stat().st_size for p in home.rglob('*') if p.is_file())
    data=home/'Data'
    data.mkdir()
    # GalleryProfile rejects media below the application directory.
    folder=lab/'QA'
    folder.mkdir()
    now=int(time.time())
    for i in range(files):
        target=folder/f'QA-{i:04}.jpg'
        shutil.copyfile(home/'engine'/('Sunrise.jpg' if i%2 else 'Example.jpg'),target)
        stamp=now-i
        os.utime(target,(stamp,stamp))
    (data/'settings.ini').write_text(f'[Lite]\nFolder={folder}\nKeys=0\nCursor=0\nFormat=2\nQuality=92\nFinishOnRelease=1\nSave=1\nCopy=1\nLanguageId={lang}\nScale=100\nTheme=14\nMode=2\nFontIndex=11\nHeadingFontIndex=11\nShowRecent=1\n',encoding='utf-16')
    (data/'window.txt').write_text(f'64,64,{width},790,0')
    def wait(fn,timeout=12):
        end=time.perf_counter()+timeout
        while time.perf_counter()<end:
            if proc.poll()!=None:raise RuntimeError(proc.returncode)
            result=fn()
            if result:return result
            time.sleep(.005)
        raise TimeoutError()
    rows=[]
    def measure(state,start,response=None,delay=settle):
        elapsed=((response or time.perf_counter())-start)*1000
        indexed=round((time.perf_counter()-start)*1000,2) if state=='gallery' and files else ''
        time.sleep(delay)
        tree=api['memory'](proc.pid)
        action_ms='' if state.startswith('idle-') or state=='final' else round(elapsed,2)
        cpu_ms,cycle_count=cpu(proc.pid)
        row=[index,state,action_ms,sum(t[1] for t in tree),sum(t[2] for t in tree),len(tree),*api['window_resources'](proc.pid),round(cpu_ms,2),exe.stat().st_size,weight]
        row.extend((indexed,round(row[9]-(rows[-1][9] if rows else 0),2),
                    round((time.perf_counter()-start)*1000,2),cycle_count))
        rows.append(row)
        print(row,flush=True)
    alone()
    start=time.perf_counter()
    proc=subprocess.Popen([home/exe.name,'--tray'],cwd=home)
    tray=None
    try:
        def find_tray():
            h=u.FindWindowW(name,'ShareY Preview')
            return h if api['owned'](h,proc.pid) else None
        tray=wait(find_tray)
        measure('tray',start)
        if api['window'](proc.pid):raise RuntimeError('unexpected startup window')
        actions=[('capture',107),('settings',106),('gallery',108),('reopen',108)]
        actions.extend((f'reopen-{i}',108) for i in range(2,cycles+1))
        for state,cmd in actions:
            start=time.perf_counter()
            api['post'](tray,proc.pid,0x8021,cmd)
            hwnd=wait(lambda:api['window'](proc.pid))
            if not u.SendMessageTimeoutW(P(hwnd),0,0,0,2,5000,None):raise TimeoutError('UI busy')
            response=time.perf_counter()
            if cmd==108 and files:
                # Verify format 4, the entire .NET length-prefixed root and count.
                raw=str(folder).encode('utf8')
                n=len(raw)
                length=bytes([n]) if n<128 else bytes([128|(n&127),n>>7])
                expected=(4).to_bytes(4,'little')+length+raw+files.to_bytes(4,'little')
                path=data/'Gallery.index'
                wait(path.is_file,45)
                if not path.read_bytes().startswith(expected):
                    raise RuntimeError('wrong gallery folder or incomplete index')
            measure(state,start,response)
            # PrintWindow forces extra paints, which would skew CPU deltas.
            if index==1 and not idle:frame(hwnd,proc.pid,out/(state+'.png'))
            start=time.perf_counter()
            api['post'](hwnd,proc.pid,0x112,0xf060)
            wait(lambda:not api['window'](proc.pid))
            if idle:
                measure('close-'+state,start,delay=.25)
                if state=='gallery':
                    for seconds in (2,10,60):
                        measure(f'idle-{seconds}',start,delay=max(0,start+seconds-time.perf_counter()))
                        if seconds>=idle:break
                elif state==actions[-1][0]:
                    measure('final',start,delay=max(0,start+2-time.perf_counter()))
            elif state=='gallery':measure('return',start)
            else:time.sleep(.35)
        if (data/'Preview.log').exists():raise RuntimeError('Preview.log present')
    finally:
        if api['owned'](tray,proc.pid):api['post'](tray,proc.pid,16)
        try:proc.wait(timeout=8)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()
            raise
    if proc.returncode:raise RuntimeError(proc.returncode)
    return rows
if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser()
    p.add_argument('build',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--release',action='store_true',help='use the output directory of package.py')

    p.add_argument('--settle',type=float,default=1.5)
    p.add_argument('--idle',type=int,choices=(0,2,10,60),default=0,
                   help='measure tray idle seconds without PrintWindow')
    p.add_argument('--cycles',type=int,choices=range(1,101),metavar='1..100',default=1)
    for key,value in [('width',1110),('lang',0),('files',48),('rounds',3)]:p.add_argument('--'+key,type=int,default=value)
    a=p.parse_args()
    if not (590<=a.width<=4000 and 0<=a.lang<6 and 0<=a.files<=1250 and 1<=a.rounds<=100 and .1<=a.settle<=60):
        p.error('invalid size, locale, rounds or settle time')
    base=a.build.resolve()
    if a.release:
        base=base/'portable'
        if (base/'Data').exists():raise ValueError('use an unopened package')
    else:
        if (base/'preview4.variant').read_text().strip()!='test':raise ValueError('Use -Test')
        base=base/'run'
    exe=base/'ShareY Preview.exe'
    out=a.output.resolve()
    out.mkdir(parents=True)
    with (out/'samples.csv').open('x',newline='') as f:
        writer=csv.writer(f)
        writer.writerow('round state ms privateWS commit processes handles gdi user cpu_ms exe_bytes runtime_bytes indexed_ms delta_cpu_ms sample_ms cpu_cycles'.split())
        for i in range(a.rounds):
            with tempfile.TemporaryDirectory(dir=out) as home:
                writer.writerows(run(base,exe,out,i+1,a.files,a.width,a.lang,a.settle,a.release,Path(home),a.idle,a.cycles))
            f.flush()
