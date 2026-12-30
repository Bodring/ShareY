from pathlib import Path
from zipfile import ZipFile,ZIP_DEFLATED,ZIP_STORED
import re,sys,locales
here=Path(__file__).resolve().parent
root=here.parent
dest=Path(sys.argv[1]).resolve()
# Reuse the native encoder's validation and its no-overwrite FFmpeg
# publishing path. The desktop host targets Framework 4.8, which does not
# expose EnumerationOptions or Path.IsPathFullyQualified.
movie=(root/"src/MovieTools.cs").read_text("utf-8-sig")
movie=movie[:movie.index("    static readonly string[][] labels")]+movie[movie.index("    static bool Safe"):movie.index("    public static int Run")]+"}\n"
movie=movie.replace("!Path.IsPathFullyQualified(path)",r"!(path.Length>3&&path[1]==':'&&path[2]=='\\')")
movie=movie.replace('Path.Combine(AppContext.BaseDirectory,"ffmpeg.exe")','Path.Combine(AppContext.BaseDirectory,"engine","ffmpeg.exe")')
start=movie.index("        var options=new EnumerationOptions")
end=movie.index("        foreach(string month",start)
movie=movie[:start]+movie[end:]
movie=movie.replace(",options)",")")
(dest/"PreviewMovie.cs").write_text(movie,"utf-8")
colors=[]
for line in (root/'src/palette.h').read_text('utf-8-sig').splitlines():
    name=re.search(r'L"(.*?)"',line)
    if not name:continue
    colors.append([name[1]]+['#'+bytes.fromhex(x)[::-1].hex() for x in re.findall(r'0x([a-fA-F0-9]{6})',line)])
# Local strings, the native palette and pixel-sized originals only.
# Larger sizes and monochrome masks come from the engine's validated SYI1 packs.
with ZipFile(dest/'desktop.zip','w',ZIP_DEFLATED) as z:
    # Recovery copy only. The normal path keeps a seekable file on disk.
    # The engine pass creates the pack in the build tree. A fresh Git
    # checkout does not contain the generated binaries in the project root.
    classic=dest/'run/engine/Classic.syi'
    if not classic.is_file():
        classic=root/'engine/Classic.syi'
    if not 4<classic.stat().st_size<=2*1024*1024 or classic.read_bytes()[:4]!=b'SYI1':
        raise ValueError('Invalid Classic.syi')
    z.write(classic,'classic-backup')
    # The palette is read on every window mount. Store its 1.4 KiB directly
    # so .NET Framework can stream it without allocating an inflater.
    z.writestr('themes','\n'.join('\t'.join(row) for row in colors),compress_type=ZIP_STORED)
    strings=locales.rows()
    # Only compiled desktop sources can contribute strings. Split by locale
    # so the default Russian shell opens no dictionaries. The player process
    # needs a much smaller table than the full settings window.
    modules=sys.argv[2:]
    if not modules:
        modules=re.findall(r"'(\w+)'",(here/'build.ps1').read_text('utf-8-sig').split('$sources=')[1].split('\n')[0])
    source='\n'.join((here/(m+'.cs')).read_text('utf-8-sig') for m in modules)
    source+='\n'+(here/'InterfaceSpec.txt').read_text('utf-8-sig')
    source+='\n'+'\n'.join(p.read_text('utf-8-sig') for p in sorted(here.glob('Preview*.h')))
    movie='\n'.join((here/(m+'.cs')).read_text('utf-8-sig') for m in ('MovieWindow','MediaSession'))
    for prefix,code in [('labels',source),('player',movie)]:
        active={k:v for k,v in strings.items() if k in code and not any(re.search(r'[\n\t\r]',s) for s in [k]+v)}
        for i in range(5):
            z.writestr(prefix+str(i+1),'\n'.join(k+'\n'+v[i] for k,v in active.items() if k!=v[i]))
    # Desktop.IconAt only draws original PNGs with width 16. DesktopMenu
    # additionally requires height 16. All other sizes use Classic.syi.
    for f in (root/'src/IconSources/WindowsClassic').rglob('*.png'):
        with f.open('rb') as stream:
            header=stream.read(24)
        if len(header)!=24 or header[:16]!=b'\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR':
            raise ValueError(f'Invalid PNG header: {f}')
        if int.from_bytes(header[16:20],'big')==16:
            z.write(f,f.name)
print('Desktop resources:',len(colors),'palettes')
