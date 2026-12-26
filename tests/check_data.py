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

# Skyrim.esm identities for roadside decisions. Only inspect the local master.
expected = {0xd517a:"CW01A",0xe2d29:"CW01B",0x23a43:"CWPlayerAllegiance",0x1fc5b:"LCharSoldierImperial",0x1fc5c:"LCharSoldierSons",
    0x2bf9a:"CWImperialFaction",0x2bf9b:"CWSonsFaction",0x74a4f:"CWSoldierPlayerEnemyFaction",0x1dd0f:"WEPlayerEnemy",
    0xc9ba0:"NN01",0x59b86:"Nirnroot",0xb701a:"NirnrootRed",0xeef58:"FavorJobsBeggarsAbility",
    0x1a6a4:"NazeemREF",0xba0cb:"MaiqTheLiarRef"}
escorts={0x103503,0x103504,0x105551,0x103502,0x103505,0x105553,0x1034fb,0x1034f5,0x106127}
for t,i,fields,_,_ in records("NPC_ LVLN FACT QUST INGR SPEL WRLD CELL ACHR GLOB"):
    if i in escorts:
        assert name(fields).startswith('WEAdventurer') and b'VMAD' not in fields
        assert not s.unpack_from('<I',val(fields,b'ACBS'))[0] & 0x822
        escorts.remove(i)
    if i not in expected:continue
    if i in (0x74a4f,0x1dd0f):
        assert s.pack('<III',0xdb1,0,1) in fields[b'XNAM']
    assert name(fields)==expected.pop(i),hex(i)
    if i in (0xd517a,0xe2d29):
        stages=[s.unpack_from('<H',v)[0] for v in fields[b'INDX']]
        assert len(stages)==len(fields[b'QSDT'])
        flags=dict(zip(stages,fields[b'QSDT']))
        assert flags[200]==bytes([1]) and flags[999]==bytes([2]) and flags[160]==bytes([0])
    if t==b'LVLN':assert len(fields[b'LVLO'])>1
    if t==b'ACHR':assert int.from_bytes(val(fields,b'NAME'),'little')=={0x1a6a4:0x13bbf,0xba0cb:0x954bf}[i]
    if t==b'SPEL':assert s.unpack('<fII',val(fields,b'EFIT'))==(10.,0,3600)
assert not escorts,escorts
assert not expected,expected
print("PASS CW01A/B oath and failure stages, soldier, enemy factions, nine escorts, actor, quest, ingredient and Gift of Charity forms")

# Stable base records used by the 0.15 stories and their combat resolutions.
extra={0x23aa6:'EncAtronachFlame',0x63b46:'GemAmethyst',0xa:'Lockpick',0x4da20:'Mushroom02',0x77e1c:'MountainFlower01Blue',
    0x3ad90:'DeerHide',0x669a2:'FoodVenison',0x65c97:'FoodBread01A',0x2e4e3:'SoulGemPettyFilled',
    0xae723:'CureDisease',0x57a7a:'Skooma',0xdb8a2:'IngotDwarven',0xf11c0:'DwarvenOil',0x3ad52:'BearPelt',
    0xfb994:'AltarArkaySpell',0xfb997:'AltarKynarethSpell',0xfb99a:'AltarTalosSpell',0xfb99b:'AltarZenitharSpell',
    0x91822:'PlayerWerewolfFaction',0x27242:'VampireFaction',0xa82bb:'Vampire',0x29da9:'ThievesGuildFaction',
    0x1bdb3:'DarkBrotherhoodFaction',0x48362:'CompanionsFaction',0x1f259:'CollegeofWinterholdFaction',0x2610c:'MQ104',
    0x56afd:'LvlEastEmpireMercenary',0x2ab87:'LvlSilverhandMelee1H',0x2ab89:'LvlSilverhandMelee2H',
    0x104b62:'LCharGhostWizard',0x10ec90:'LCharDwarvenSpider',0x2b129:'LCharThalmorMelee1H',
    0x2b128:'LCharThalmorMagic',0x2b12a:'LCharThalmorMissile'}
for t,i,fields,_,_ in records("MISC SLGM ALCH INGR SPEL QUST NPC_ LVLN FACT KYWD"):
    if i not in extra:continue
    assert name(fields)==extra.pop(i),(hex(i),name(fields))
    if t==b'LVLN':assert fields.get(b'LVLO')
    if t==b'SPEL':assert s.unpack('<fII',val(fields,b'EFIT'))[2]==28800
assert not extra,extra
dlc=Path(sys.argv[1]).with_name('Dawnguard.esm')
if dlc.exists():
    sys.argv[1]=str(dlc)
    guards={0x13ec3,0x13ec7}
    for t,i,fields,_,_ in records("NPC_"):
        if (i&0xffffff) in guards:
            assert name(fields).endswith('_NoCrime')
            guards.remove(i&0xffffff)
    assert not guards
print("PASS expansion supplies, shrine durations, factions, enemy lists and optional Dawnguard forms")

# Files here use master-local IDs. Runtime tests use different load orders.
def verify_landings(master,links,extra):
    path=Path(sys.argv[1]).with_name(master+'.esm')
    if not path.exists():return
    sys.argv[1]=str(path)
    expected=dict(extra)
    for marker,(origin,landing,destination) in links.items():
        expected[marker]=(origin,0x10)
        if landing:expected[landing]=(destination,0x34)
    for _,i,d,w,_ in records('WRLD REFR'):
        if i not in expected:continue
        world,base=expected.pop(i)
        assert w==world and int.from_bytes(val(d,b'NAME'),'little')==base,hex(i)
        if i in links:
            assert b'XMRK' in d
            linked=[s.unpack('<II',v)[1] for v in d.get(b'XLKR',[]) if len(v)==8 and not any(v[:4])]
            assert linked==([links[i][1]] if links[i][1] else []),(hex(i),linked)
    assert not expected,expected
    print("PASS road and landing records",master,len(links),"markers")
cities={}
for world,main,heading,keep in [(0x1a26f,0x162ce,0xc07ef,0xc44ad),(0x1691d,0x38436,0,0xc44b3),
                               (0x16bb4,0x1c390,0xc07d2,0xc44b1),(0x37edf,0x4d0f4,0,0xc44ab),
                               (0x16d71,0x1c38a,0x47015,0xc44af)]:
    cities[main]=(world,heading,world)
    cities[keep]=(world,keep+1,world)
cities[0x105f3a]=(0x16bb4,0x105f3b,0x16bb4)
verify_landings('Skyrim',cities,{i:(60,0x34) for i in (0xe732c,0xe732d,0xe732e,0xe7330,0xe7396)})
verify_landings('Dragonborn',{0x2016fe7:(60,0x2018fe1,0x2000800),0x2016fe6:(0x2000800,0x2016fe4,60)},
                {0x2018fe2:(60,0x34)})
verify_landings('Dawnguard',{0x2013f21:(0x2001db8,0x2013f22,0x2001db8),
                             0x200fc6c:(0x2001db8,0x200d915,0x2001db8),
                             0x200ba4d:(60,0x200ba4e,60),0x2008e41:(60,0x2008e42,60)},
                {0x20110b5:(60,0x31897)})
