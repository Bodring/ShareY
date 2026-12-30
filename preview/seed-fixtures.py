"""Make a fresh synthetic library for the interactive shell tests."""
from pathlib import Path
from datetime import datetime, timedelta
import os, sys, subprocess, shutil
work=Path(sys.argv[1]).resolve()
if (work/'flavor.txt').read_text().strip()!='test':
    raise SystemExit('Build -Shell -Test first')
home=work/'run'
media=home/'engine'
root=home/'Data/QA'
if root.exists() and any(root.iterdir()):
    raise SystemExit('The QA folder is not empty. Use the existing fixtures or a new work directory.')
root.mkdir(parents=True,exist_ok=True)
now=datetime.now()
for i in range(1248):
    name='Рассвет.jpg' if i==0 else f'Пример {i:04d}.jpg'
    item=root/name
    shutil.copyfile(media/('Sunrise.jpg' if i%2==0 else 'Example.jpg'),item)
    t=(now-timedelta(days=(i//9)*2,minutes=i%9*13)).timestamp()
    os.utime(item,(t,t))
for kind,frame in [('mp4','640x360'),('gif','420x236')]:
    args=[str(media/'ffmpeg.exe'),'-nostdin','-v','error','-n','-f','lavfi','-i',
          'testsrc2=size='+frame+':rate=12','-t','4']
    if kind=='mp4':args+=['-c:v','libx264','-pix_fmt','yuv420p','-movflags','+faststart']
    target=root/('Проверка.'+kind)
    subprocess.run(args+[str(target)],check=True,creationflags=subprocess.CREATE_NO_WINDOW)
    t=(now-timedelta(minutes=41)).timestamp()
    os.utime(target,(t,t))
(root.parent/'recent-files.txt').write_text(''.join(str(root/name)+'\n' for name in ['Рассвет.jpg','Проверка.mp4']+[f'Пример {i:04d}.jpg' for i in range(1,9)]),encoding='utf-16')
print('Created 1250 local QA files in',root)
