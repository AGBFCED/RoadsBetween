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
        assert info.name==b'RoadsBetween'
    print('PASS Windows x64 DLL load + SKSE query, including negative tests')
def check_translations():
    keys=[]
    for lang in ['en','ko']:
        lines=Path('data',lang+'.txt').read_text(encoding='utf8').splitlines()
        kv=dict(row.split('=',1) for row in lines)
        assert len(lines)==len(kv) and all(kv.values())
        keys.append(set(kv))
    assert keys[0]==keys[1]
    for path in Path('src').glob('*'):
        assert set(re.findall(r'(?:tr|tell)\("([a-zA-Z]+)"',path.read_text(encoding='utf8')))<=keys[0]
if __name__=='__main__':
    smoke()
    check_translations()
    Path('dist').mkdir(exist_ok=True)
    root='SKSE/Plugins/'
    archive=Path('dist/RoadsBetween-0.1.0-dev-MO2.zip')
    with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
        z.write(dll,root+dll.name)
        for name in ['RoadsBetween.ini','ko.txt','en.txt']:
            z.write(Path('data')/name,root+'RoadsBetween/'+name)
        for name in ['spdlog','rapidcsv','lib']:
            z.write(Path('build')/name/'LICENSE',root+'RoadsBetween/licenses/'+name+'.txt')
        z.write('README.md',root+'RoadsBetween/README.md')
    with zipfile.ZipFile(archive) as z:
        assert not z.testzip() and all(n.startswith(root) for n in z.namelist())
        assert z.read(root+dll.name)==dll.read_bytes()
    print('PASS MO2',archive)
    source=Path('dist/RoadsBetween-0.1.0-dev-source.zip')
    files=[Path(n) for n in ['README.md','BUILD.md','.gitignore','CMakeLists.txt','build.cmd']]
    for directory in ['src','tests','tools','data']:
        files.extend(sorted(p for p in Path(directory).iterdir() if p.is_file() and p.suffix in
                            {'.cpp','.hpp','.py','.ini','.txt','.json'}))
    with zipfile.ZipFile(source,'w',zipfile.ZIP_DEFLATED) as z:
        for path in files:z.write(path,path.as_posix())
    with zipfile.ZipFile(source) as z:
        assert not z.testzip() and z.read('src/plugin.cpp')==Path('src/plugin.cpp').read_bytes()
    print('PASS source',source)
