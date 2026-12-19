"""Validate and compile the single bidirectional v1 corridor to immutable C++ data."""
import json,math,pathlib,sys
Path=pathlib.Path
def check(ok,reason):
    if not ok: raise ValueError(reason)
def coord(p):
    check(len(p)==3 and all(type(x) is int and abs(x)<200000 for x in p),'coordinate')
    return '{'+','.join(map(str,p))+'}'
def compile_data(d):
    check(d['version']==1 and d['world']=='Skyrim.esm:00003C','Tamriel only')
    p=d['points']
    check(3<=len(p)<=512 and len(set(map(tuple,p)))==len(p),'duplicate points')
    check(all(0<math.dist(u,v)<3000 for u,v in zip(p,p[1:])),'broken road')
    check(100<=d['unitsPerMinute']<=2000,'walking speed')
    dest=d['destinations']
    check(dest=={'Skyrim.esm:0162A4':4,'Skyrim.esm:0162CE':len(p)-1},'marker binding')
    check(math.dist(p[4],[21941,-44792,-140])<100 and math.dist(p[-1],[18942,-7426,-3647])<100,'arrival')
    stops=d['stops']
    check(stops==sorted(set(stops)) and all(4<j<len(p)-1 for j in stops),'stop index')
    zones=d['zones']
    check(len(zones)==2 and len({z['index'] for z in zones})==len(zones),'zone ids')
    lines=['#pragma once','namespace rb {','inline constexpr double speed='+str(d['unitsPerMinute'])+';',
           'inline constexpr Point road[]={'+','.join(map(coord,p))+'};',
           'inline constexpr int stops[]={'+','.join(map(str,stops))+'};',
           'inline constexpr Zone zones[]={']
    for z in zones:
        j=z['index']
        check(j in stops,'zone without stop')
        rows=[]
        for key,step in [('north',1),('south',-1)]:
            group=z[key]
            check(len(group)==5,'incomplete spawn group')
            axis=[a-b for a,b in zip(p[j+step],p[j])]
            for k,q in enumerate(group):
                check(650<=math.dist(q,p[j])<=1700 and sum(a*(b-c) for a,b,c in zip(axis,q,p[j]))>0,'unsafe approach')
                check(all(math.dist(q,r)>140 for r in group[:k]),'overlap')
            rows.append('{'+','.join(map(coord,group))+'}')
        lines.append('{'+str(j)+','+','.join(rows)+'},')
    return '\n'.join(lines+['};','}'])
if __name__=='__main__':
    data=compile_data(json.loads(Path('data/road.json').read_text()))
    Path('build/route.hpp').write_text(data)
    print('Tamriel road data OK')
