"""Generate a local-only catalog test manifest from an MO2 profile (game closed)."""
from pathlib import Path
import sys,struct
sys.path.insert(0,'tools')
from esm import scan,pos
data,mo,profile=map(Path,sys.argv[1:4])
def lines(file):return (profile/file).read_text(encoding='utf-8-sig').splitlines()
plugins={}
folders=[data]+[mo/'mods'/m[1:] for m in reversed(lines('modlist.txt')) if m.startswith('+')]+[mo/'overwrite']
for f in folders:
    if f.is_dir():
        for p in f.iterdir():
            if p.suffix.lower() in ('.esp','.esm','.esl'):plugins[p.name.lower()]=p
active={x[1:].lower() for x in lines('plugins.txt') if x.startswith('*')}
active.update('skyrim.esm update.esm dawnguard.esm hearthfires.esm dragonborn.esm'.split())
names=[name.lower() for name in lines('loadorder.txt') if name.lower() in active and name.lower() in plugins]
full=small=0
indices={}
sources=[]
for name in names:
    p=plugins[name]
    with p.open('rb') as file:
        header=file.read(24)
        tag,n,flags=struct.unpack_from('<4sII',header)
        if tag!=b'TES4':continue
        header+=file.read(n)
    r=next(scan(header,0,len(header),[b'TES4']))[2]
    if flags&512 or name.endswith('.esl'):
        prefix=0xfe000000|(small<<12);small+=1
    else:prefix=full<<24;full+=1
    masters=[x.rstrip(b'\0').decode('utf8',errors='replace').lower() for x in r.get(b'MAST',[])]
    sources.append((p,masters,prefix))
    indices[name]=prefix
print('Profile',full,small)
with Path('build/profile.txt').open('w',encoding='utf8') as out:
    for p,masters,prefix in sources:
        print(*[indices.get(x,0xffffffff) for x in masters],prefix,sep=' ',end='\t',file=out)
        print(p,file=out)
        if p.name.lower()=='tposcthebordersofskyrim.esp':
            import mmap
            with p.open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as mem:
                with Path('build/border.points').open('w') as points:
                    for t,i,d,w,c in scan(mem,0,len(mem),[b'WRLD',b'REFR']):
                        if w==60 and b'XMRK' in d and b'DATA' in d and i>>24==len(masters):
                            print(prefix|(i&0xffffff),*pos(d),file=points)
        if p.name.lower()=='falskaar.esm':
            markers={}
            import mmap
            with p.open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as mem:
                for t,i,d,w,c in scan(mem,0,len(mem),[b'WRLD',b'REFR']):
                    if w and b'XMRK' in d and b'DATA' in d and w>>24==len(masters):
                        markers.setdefault(prefix|(w&0xffffff),[]).append((prefix|(i&0xffffff),*pos(d)))
            world=max(markers,key=lambda k:len(markers[k]))
            with Path('build/custom.points').open('w') as points:
                print(world,file=points)
                for m in markers[world]:print(*m,file=points)
            print('mod world',hex(world),len(markers[world]))
