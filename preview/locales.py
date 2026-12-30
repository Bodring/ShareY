"""Collect shipped multilingual labels for the desktop shell at build time."""
from pathlib import Path
import html,json,re
here=Path(__file__).resolve().parent
root=here.parent
languages=("ru","en","de","es","fr","zh-Hans")
def read(p):return p.read_text("utf-8-sig")
def rows():
    catalog={}
    def add(group):
        if len(group)==6 and all(x.strip() for x in group) and re.search("[а-яА-ЯёЁ]",group[0]):
            catalog[group[0].strip()]=[x.strip() for x in group[1:]]
    local=[]
    for lang in languages:
        text=read(root/'macOS/Resources'/(lang+'.lproj')/'Localizable.strings')
        d={}
        for a,b in re.findall(r'^\s*("(?:[^"\\]|\\.)*")\s*=\s*("(?:[^"\\]|\\.)*")\s*;',text,re.M):
            try:d[json.loads(a)]=json.loads(b)
            except ValueError:continue
        local.append(d)
    for k in local[0]:
        if all(k in l for l in local):add([l[k] for l in local])
    token=r'L("(?:[^"\\]|\\.)*")'
    head=read(root/'src/language.h')
    values=[json.loads(x) for x in re.findall(r'/\*\s*\d+\s*\*/\s*'+token,head)]
    assert len(values)%6==0
    stride=len(values)//6
    for i in range(stride):add(values[i::stride])
    for folder in ['src','shared']:
        for p in sorted((root/folder).glob("*.h")):
            for row in re.finditer(r'\{(?:\s*L"(?:[^"\\]|\\.)*"\s*,){5}\s*L"(?:[^"\\]|\\.)*"\s*,?\s*\}',read(p)):
                try:add([json.loads(x) for x in re.findall(token,row[0])])
                except ValueError:continue
    manual=set()
    for p in sorted((here/'languages').glob('*.txt')):
        for n,line in enumerate(read(p).splitlines(),1):
            if not line or line.startswith('//'):continue
            parts=line.split('|')
            assert len(parts)==6 and all(x.strip() for x in parts),(p,n,line)
            markers=lambda s:sorted(re.findall(r'\{\w+\}',s))
            assert all(markers(t)==markers(parts[0]) for t in parts[1:]),("placeholder mismatch",p,n)
            assert parts[0] not in manual or catalog[parts[0]]==parts[1:],('duplicate',parts[0])
            manual.add(parts[0]);add(parts)
    return catalog
def ui_words():
    bag={}
    def store(s):
        s=html.unescape(s).strip()
        if re.search('[А-ЯЁа-яё]',s) and not any(k in s for k in ['${','>','<','\n','`']) and len(s)<440:
            bag.setdefault(s,[]).append(p.stem)
    for p in sorted((here/'ui').rglob("*.js")):
        text=read(p)
        for term in re.findall(r"(?<![\w])'([^'\r\n]{1,440})'",text):store(term)
        for term in re.findall(r'(?:aria-label|title|placeholder|alt)="([^"]+)"',text):store(term)
        for term in re.findall(r'>([^<>]+)<',text):store(term)
        for term in re.findall(r'(?:>|`|})([А-ЯЁа-яё][^<>{}`$\r\n]{1,230})(?:\$|<|`)',text):store(term)
    return bag
def build():
    dictionary=rows()
    source='\n'.join(read(p) for mask in ('ui/**/*.js','*.cs','Preview*.h','languages/*.txt') for p in here.glob(mask) if not p.name.startswith("Check"))
    return {k:v for k,v in dictionary.items() if k in source}
if __name__=='__main__':
    import sys
    from collections import Counter
    dictionary=rows()
    missing={k:v for k,v in ui_words().items() if k not in dictionary}
    print("dictionary",len(dictionary),"total",len(ui_words()),"unmatched",len(missing))
    if len(sys.argv)>1:
        Path(sys.argv[1]).write_text('\n'.join(v[0]+'|'+k for k,v in missing.items()),'utf8')
        print(Counter(v[0] for v in missing.values()))
