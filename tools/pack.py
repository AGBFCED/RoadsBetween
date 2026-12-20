from pathlib import Path
import ctypes as c
import re, zipfile

dll=Path("build/outvs/Release/RoadsBetween.dll")
class Query(c.Structure):
    _fields_=[('skse',c.c_uint),('runtime',c.c_uint),('editor',c.c_uint),('isEditor',c.c_uint),('unused',c.c_void_p*4)]
class Info(c.Structure):
    _fields_=[('version',c.c_uint),('name',c.c_char_p),('release',c.c_uint)]
def smoke():
    api=c.CDLL(str(dll.resolve()))
    q=api.SKSEPlugin_Query
    q.argtypes=[c.POINTER(Query),c.POINTER(Info)]
    q.restype=c.c_bool
    assert api.SKSEPlugin_Load
    info=Info()
    for skse,runtime,editor,expected in [(0x2000140,0x1050610,0,True),(0x2000140,0x1060000,0,False),
            (0x2000130,0x1050610,0,False),(0x2000140,0x1050610,1,False)]:
        assert q(c.byref(Query(skse,runtime,0,editor)),c.byref(info))==expected
        assert info.name==b'RoadsBetween' and info.release==13
    print('PASS Windows x64 DLL load + SKSE query, including negative tests')
def check_translations():
    keys=[]
    for lang in ['en','ko']:
        lines=Path('data',lang+'.txt').read_text(encoding='utf8').splitlines()
        kv=dict(row.split('=',1) for row in lines)
        assert len(lines)==len(kv) and all(kv.values())
        keys.append(set(kv))
    assert keys[0]==keys[1]
    rates={row[5:]:v for row,v in (line.split("=",1) for line in
        Path("data/RoadsBetween.ini").read_text(encoding="utf8").splitlines()) if row.startswith("Rate_")}
    assert len(rates)==19 and set(rates)<=keys[0] and set(rates.values())=={"-1"}
    timed=set(re.findall(r'(?:"([A-Za-z]+)",(?:[1-9][0-9]*|companyMinutes\(\)|int\(std::ceil))', Path("src/choices.hpp").read_text(encoding="utf8")))
    assert len(timed)==24,timed
    for name in timed:
        assert name+"Begin" in keys[0] and name+"Mid" in keys[0],name
    assert {"recoverGear","troll","working","workDone","goToScene","nextChoice","imperials","stormcloaks"}<=keys[0]
    for path in Path('src').glob('*'):
        assert set(re.findall(r'(?:tr|tell|range|toggle|edit)\("([a-zA-Z]+)"',path.read_text(encoding='utf8')))<=keys[0]
    for src in ("stories.hpp","choices.hpp"):
        required=set(re.findall(r'"([a-zA-Z]+)"',Path('src',src).read_text(encoding='utf8')))
        assert required<=keys[0],required-keys[0]
if __name__=='__main__':
    smoke()
    check_translations()
    Path('dist').mkdir(exist_ok=True)
    root='SKSE/Plugins/'
    skins=[Path("Interface/RoadsBetween/Textures",part+".png") for part in ("Panel","Encounter","Traveller","Progress","Stop")]
    skins.extend(Path("Interface/RoadsBetween/Textures/Buttons",part+".png") for part in ("KeyE","KeyR","KeyEsc","PadA","PadX","PadB"))
    assert all(p.read_bytes().startswith(b"\x89PNG\r\n\x1a\n") for p in skins)
    archive=Path('dist/RoadsBetween-0.11.0-MO2.zip')
    with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
        z.write(dll,root+dll.name)
        for p in skins:z.write(p,p.as_posix())
        z.write("Interface/RoadsBetween/Travel.ini")
        for name in ['RoadsBetween.ini','ko.txt','en.txt']:
            z.write(Path('data')/name,root+'RoadsBetween/'+name)
        for name in ['spdlog','rapidcsv','lib','zlib']:
            z.write(Path('build')/name/'LICENSE',root+'RoadsBetween/licenses/'+name+'.txt')
        for doc in ['README.md','BUILD.md','ENCOUNTERS.md','CHANGELOG.md']:
            z.write(doc,root+'RoadsBetween/'+doc)
    with zipfile.ZipFile(archive) as z:
        assert not z.testzip() and all(n.startswith((root,"Interface/RoadsBetween/")) for n in z.namelist())
        assert not any(n.lower().endswith((".pex",".psc",".esp",".esl",".esm")) for n in z.namelist())
        assert z.read(root+dll.name)==dll.read_bytes()
    print('PASS MO2',archive)
    source=Path('dist/RoadsBetween-0.11.0-source.zip')
    files=[Path(n) for n in ['Interface/RoadsBetween/Travel.ini','README.md','BUILD.md','BACKLOG.md','ENCOUNTERS.md','CHANGELOG.md','.gitignore','CMakeLists.txt','build.cmd']]
    files.extend(skins+[Path("tools/skin.ps1"),Path("tools/buttons.ps1")])
    for directory in ['src','tests','tools','data']:
        files.extend(sorted(p for p in Path(directory).iterdir() if p.is_file() and p.suffix in
                            {'.cpp','.hpp','.py','.ini','.txt','.json'}))
    with zipfile.ZipFile(source,'w',zipfile.ZIP_DEFLATED) as z:
        for path in files:z.write(path,path.as_posix())
    with zipfile.ZipFile(source) as z:
        assert not z.testzip() and z.read('src/plugin.cpp')==Path('src/plugin.cpp').read_bytes()
    print('PASS source',source)
