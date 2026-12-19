"""Read the user's licensed master locally. Export no masters or game assets."""
import sys,json,math
from pathlib import Path
sys.path.insert(0,'tools')
from esm import records, name, val, s
from validate import compile_data
from copy import deepcopy
import survey
d=json.loads(Path('data/road.json').read_text())
assert d==json.loads(Path('build/survey.json').read_text())
for z in d['zones']:
    for p in z['north']+z['south']:
        assert p[2] in survey.surface(*p[:2])
for p in d['points']:
    assert p[2] in survey.surface(*p[:2])
for change in ['point','stop','overlap','approach','world','marker','zone','outside']:
    e=deepcopy(d)
    if change=='point':e['points'][2]=e['points'][1]
    if change=='stop':e['stops'].append(500)
    if change=='overlap':e['zones'][0]['north'][0]=e['zones'][0]['north'][1]
    if change=='approach':e['zones'][1]['south']=e['zones'][1]['north']
    if change=='world':e['world']='Elsewhere'
    if change=='marker':e['destinations'].clear()
    if change=='zone':e['zones'][0]['index']=9
    if change=='outside':e['points'][4][0]=900000
    try:compile_data(e)
    except ValueError:pass
    else:raise AssertionError(change)
print('PASS navmesh & invalid data tests')
forms={}
for t,i,fields,_,_ in records('LVLN NPC_'):
    forms[i]=(name(fields),[(lvl,entry) for lvl,entry,_ in (s.unpack('<H2xIH2x',x) for x in fields.get(b'LVLO',[]))])
for i in (0x39cfc,0x3dec8,0x1e770):
    n,entries=forms[i]
    assert 'Bandit' in n
    assert [a for a,b in entries]==[1,5,9,14,19,25]
    for lvl,target in entries:
        children=forms[target][1]
        assert children and all('Bandit' in forms[child][0] for _,child in children)
    print('PASS',n,[a for a,b in entries])
