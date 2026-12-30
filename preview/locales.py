"""Collect shipped multilingual labels for the desktop shell at build time."""
from pathlib import Path
import json,re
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
