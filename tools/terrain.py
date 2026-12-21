"""Build compact road context tags from local Skyrim.esm and Dragonborn.esm."""
from pathlib import Path
from collections import Counter
from esm import records, name, uid, pos
import sys,re
root=Path(sys.argv[1])
out=['#pragma once','// Local road survey. See tools/terrain.py.','namespace rb::terrain {']
for island in [False,True]:
    sys.argv[1]=str(root/('Dragonborn.esm' if island else 'Skyrim.esm'))
    world=0x2000800 if island else 60
    objs={i:name(d) for t,i,d,w,c in records('STAT TREE FLOR MSTT ACTI')}
    loc={i:uid(d,b'PNAM') for t,i,d,w,c in records('LCTN')}
    trees=Counter()
    holds=[0x16769,0x1676a,0x1676b,0x1676c,0x1676d,0x1676e,0x1676f,0x16770,0x16772]
    sites={k:set() for k in (['shelters'] if island else ['bridges','graves','marsh','army','wood','town','camps','nirnroots'])}
    region={}
    for t,i,d,w,c in records('WRLD CELL REFR'):
        if w!=world:continue
        if t==b'CELL' and b'XCLC' in d and not island:
            import struct
            x,y=struct.unpack_from('<ii',d[b'XCLC'][0])
            l=uid(d,b'XLCN')
            for _ in range(8):
                if l not in loc or l in holds:break
                l=loc[l]
            if l in holds:region[x,y]=holds.index(l)
        if t!=b'REFR' or b'DATA' not in d:continue
        x,y,z=pos(d)
        n=objs.get(uid(d,b'NAME'),'')
        marker=uid(d,b'TNAM')&255 if b'XMRK' in d else -1
        if island:
            if marker in (2,13,54,56):sites['shelters'].add((x,y,z))
            continue
        if re.match('Tree(PineForest|Aspen|FallForest)',n):trees[x//4096,y//4096]+=1
        if re.match('Bridge(01|Short|Long|Narrow)|DragonBridge01|ImpExtBridge01|RiverwoodBridge',n):sites['bridges'].add((x,y,z))
        if n=='TreeFloraNirnroot01':sites['nirnroots'].add((x,y,z))
        if 'Tombstone' in n or marker==7:sites['graves'].add((x,y,z))
        if 'SwampFungal' in n or 'DeathBell' in n:sites['marsh'].add((x,y,z))
        if marker in (6,16,17):sites['army'].add((x,y,z))
        if marker in (1,2,3,13,42,43,44,45,46,47,48,49,50):sites['town'].add((x,y,z))
        if n.startswith('NorTentSmall'):sites['camps'].add((x,y,z))
    if not island:
        sites['wood']={(4096*x+2048,4096*y+2048,0) for (x,y),k in trees.items() if k>=14}
        print('hold cells',len(region))
        out.append('struct HoldCell { int x,y,index; };')
        out.append('inline constexpr HoldCell holds[]={')
        out.extend('{%d,%d,%d},'%(x,y,r) for (x,y),r in sorted(region.items()))
        out.append('};')
    for key,points in sites.items():
        print(key,len(points))
        assert points
        out.append('inline constexpr Point '+key+'[]={')
        out.extend('{%d,%d,%d},'%p for p in sorted(points))
        out.append('};')
Path("src/terrain.hpp").write_text('\n'.join(out+['}'])+'\n',encoding='utf8')
