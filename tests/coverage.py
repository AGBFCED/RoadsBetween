"""Produce temporary, local test inputs from the user's masters, without copying masters."""
import sys
from pathlib import Path
sys.path.insert(0,'tools')
from esm import records,uid,val,pos
def survey(file,world,events):
    sys.argv[1]=str(file)
    markers={}
    linked={}
    triggers=[]
    for t,i,d,w,c in records('WRLD REFR'):
        if t!=b'REFR' or w!=world or b'DATA' not in d: continue
        base=uid(d,b'NAME')
        if base==0x34:linked[i]=pos(d)
        if b'XMRK' in d:markers[i]=(pos(d),uid(d,b'XLKR')>>32)
        vm=val(d,b'VMAD')
        if base in events and b'EventNum' not in vm and b'WETriggerScript' in vm and (world!=60 or c==0xd74):
            triggers.append((i,pos(d)))
    with open('build/'+file.stem+'.points','w') as stream:
        for i,p in triggers:print(0,i,*p,file=stream)
        for i,(p,link) in markers.items():print(1,i,*linked.get(link,p),file=stream)
    print(file.name,len(markers),'markers',len(triggers),'triggers')
data=Path(sys.argv[1])
survey(data/'Skyrim.esm',60,{0x4a5ee,0x9c152})
survey(data/'Dragonborn.esm',0x02000800,{0x201aa28,0x201aa29})
