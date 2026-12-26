from pathlib import Path
import ctypes as c
import argparse, re, struct, zipfile

VERSION="0.19.0"
TARGETS={
    "1.5.97":(0x01050610,0x02000140,"version-1-5-97-0.bin"),
    "1.6.1170":(0x01064920,0x02020060,"versionlib-1-6-1170-0.bin"),
}

class Query(c.Structure):
    _fields_=[('skse',c.c_uint),('runtime',c.c_uint),('editor',c.c_uint),('isEditor',c.c_uint),('unused',c.c_void_p*4)]
class Info(c.Structure):
    _fields_=[('version',c.c_uint),('name',c.c_char_p),('release',c.c_uint)]
def smoke(dll,game):
    runtime,skse,db=TARGETS[game]
    raw=dll.read_bytes()
    for version,(_,_,file) in TARGETS.items():
        assert (file.encode() in raw)==(version==game),file
    assert ("Roads Between "+VERSION+" |").encode() in raw, "Stale DLL"
    api=c.CDLL(str(dll.resolve()))
    q=api.SKSEPlugin_Query
    q.argtypes=[c.POINTER(Query),c.POINTER(Info)]
    q.restype=c.c_bool
    load=api.SKSEPlugin_Load
    load.argtypes=[c.POINTER(Query)]
    load.restype=c.c_bool
    info=Info()
    cases=[(r,s,0) for r,_,_ in TARGETS.values() for _,s,_ in TARGETS.values()]
    cases.extend([(runtime,skse,1),(runtime,skse-16,0),(0x01064921,skse,0),
                  (0x010649B0,skse,0),(0x01062800,skse,0),(0x01070680,skse,0)])
    for r,s,editor in cases:
        expected=(r,s,editor)==(runtime,skse,0)
        query=Query(s,r,0,editor)
        assert q(c.byref(query),c.byref(info))==expected,(game,r,s,editor)
        assert info.name==b'RoadsBetween' and info.release==25
        # Stop before SKSE::Init. Never initialise the engine with a fake interface.
        if not expected:
            assert not load(c.byref(query))
    assert not load(None)
    if game=="1.6.1170":
        # SKSE 2.2.6 checks the data export even if Query is never called.
        metadata=bytes((c.c_ubyte*0x350).in_dll(api,"SKSEPlugin_Version"))
        assert struct.unpack_from("<II",metadata)==(1,0x00130000)
        assert metadata[8:264].split(b"\0")[0]==b"RoadsBetween"
        assert struct.unpack_from("<II",metadata,0x304)==(0,4)
        assert struct.unpack_from("<16I",metadata,0x30c)==(runtime,)+(0,)*15
        assert struct.unpack_from("<I",metadata,0x34c)==(skse,)
    else:
        assert not hasattr(api,"SKSEPlugin_Version")
    print("PASS",game,db,"x64 exports, runtime and SKSE version gates")

def check_translations():
    keys=[]
    for lang in ['en','ko']:
        lines=Path('data',lang+'.txt').read_text(encoding='utf8').splitlines()
        # Bundled text must render without optional symbol fonts.
        for line in lines:
            assert all(0x20<=ord(c)<=0x7e or 0xac00<=ord(c)<=0xd7a3 for c in line),line
        kv=dict(row.split('=',1) for row in lines)
        assert len(lines)==len(kv) and all(kv.values())
        keys.append(set(kv))
    assert keys[0]==keys[1]
    rates={row[5:]:v for row,v in (line.split("=",1) for line in
        Path("data/RoadsBetween.ini").read_text(encoding="utf8").splitlines() if "=" in line) if row.startswith("Rate_")}
    assert len(rates)==125 and set(rates)<=keys[0] and set(rates.values())=={"-1"}
    timed=set(re.findall(r'(?:"([A-Za-z]+)",(?:[1-9][0-9]*|route\.total\(\)|companyMinutes\(\)|int\(std::ceil))', Path("src/choices.hpp").read_text(encoding="utf8")))
    assert len(timed)==27,timed
    for name in timed:
        assert name+"Begin" in keys[0] and name+"Mid" in keys[0],name
    assert {"recoverGear","troll","working","workDone","goToScene","nextChoice","imperials","stormcloaks"}<=keys[0]
    for path in Path('src').glob('*'):
        assert set(re.findall(r'(?:tr|tell|range|toggle|edit)\("([a-zA-Z]+)"',path.read_text(encoding='utf8')))<=keys[0]
    catalogue=Path("src/adventures.hpp").read_text(encoding='utf8')
    story_keys=set(re.findall(r'"([a-zA-Z0-9]+)"',catalogue))
    assert story_keys<=keys[0],story_keys-keys[0]
    for key in re.findall(r'"(learn[a-zA-Z]+)"',Path("src/road_effects.hpp").read_text(encoding='utf8')):
        assert key in keys[0],key
    assert len([key for key in keys[0] if re.fullmatch('lessonN[0-9]+Opt[A-C]Begin',key)])==78
    assert len(re.findall(r'^(?:### )\d+\. ',Path('ENCOUNTERS-0.15.md').read_text(encoding='utf8'),re.M))==65
    for src in ("stories.hpp","choices.hpp","follow.hpp"):
        required=set(re.findall(r'"([a-zA-Z]+)"',Path('src',src).read_text(encoding='utf8')))
        assert required<=keys[0],required-keys[0]
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument("--se",type=Path,default=Path("build/outvs"))
    parser.add_argument("--ae",type=Path,help="Include AE for release builds only")
    args=parser.parse_args()
    binaries={"1.5.97":args.se/"Release/RoadsBetween.dll"}
    if args.ae is not None:
        binaries["1.6.1170"]=args.ae/"Release/RoadsBetween.dll"
    for game,dll in binaries.items():smoke(dll,game)
    import subprocess,sys
    subprocess.run([sys.executable,'tools/expansion.py','--check'],check=True)
    check_translations()
    Path('dist').mkdir(exist_ok=True)
    root='SKSE/Plugins/'
    skins=[Path("Interface/RoadsBetween/Textures",part+".png") for part in ("Panel","Encounter","Traveller","Progress","Stop","SkyDay","SkyDusk","SkyNight")]
    skins.extend(Path("Interface/RoadsBetween/Textures/Buttons",part+".png") for part in ("KeyE","KeyR","KeyEsc","PadA","PadX","PadB"))
    pictures=Path("Interface/RoadsBetween/Textures/Encounters")
    skins.extend(pictures/f"Sheet{i}.png" for i in range(1,9))
    skins.append(pictures/"Insignia.png")
    for n in range(1,9):
        dims=struct.unpack(">II",(pictures/f"Sheet{n}.png").read_bytes()[16:24])
        assert dims[0]==dims[1] and dims[0]>=1024,dims
    assert all(p.read_bytes().startswith(b"\x89PNG\r\n\x1a\n") for p in skins)
    for game,dll in binaries.items():
        archive=Path(f"dist/RoadsBetween-{VERSION}-Skyrim-{game}-MO2.zip")
        with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
            z.write(dll,root+dll.name)
            for p in skins:z.write(p,p.as_posix())
            z.write("Interface/RoadsBetween/Travel.ini")
            for name in ['RoadsBetween.ini','ko.txt','en.txt']:
                z.write(Path('data')/name,root+'RoadsBetween/'+name)
            for name in ['spdlog','rapidcsv','lib','zlib']:
                z.write(Path('build')/name/'LICENSE',root+'RoadsBetween/licenses/'+name+'.txt')
            for doc in ['README.md','BUILD.md','ENCOUNTERS.md','ENCOUNTERS-0.15.md','CHANGELOG.md']:
                z.write(doc,root+'RoadsBetween/'+doc)
        with zipfile.ZipFile(archive) as z:
            assert not z.testzip() and all(n.startswith((root,"Interface/RoadsBetween/")) for n in z.namelist())
            assert not any(n.lower().endswith((".pex",".psc",".esp",".esl",".esm")) for n in z.namelist())
            assert z.read(root+dll.name)==dll.read_bytes()
            assert all(z.read(p.as_posix())==p.read_bytes() for p in skins)
        print('PASS MO2',archive)
    if args.ae is None:
        sys.exit(0)
    source=Path(f"dist/RoadsBetween-{VERSION}-source.zip")
    files=[Path(n) for n in ['Interface/RoadsBetween/Travel.ini','README.md','BUILD.md','BACKLOG.md','ENCOUNTERS.md','ENCOUNTERS-0.15.md','CHANGELOG.md','.gitignore','CMakeLists.txt','build.cmd']]
    files.extend(skins+[Path("tools/skin.ps1"),Path("tools/buttons.ps1")])
    for directory in ['src','tests','tools','data']:
        files.extend(sorted(p for p in Path(directory).iterdir() if p.is_file() and p.suffix in
                            {'.cpp','.hpp','.py','.cjs','.html','.ini','.txt','.json'}))
    with zipfile.ZipFile(source,'w',zipfile.ZIP_DEFLATED) as z:
        for path in files:z.write(path,path.as_posix())
    with zipfile.ZipFile(source) as z:
        assert not z.testzip() and z.read('src/plugin.cpp')==Path('src/plugin.cpp').read_bytes()
    print('PASS source',source)
