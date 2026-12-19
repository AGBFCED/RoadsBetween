"""Read-only Skyrim.esm survey. Pass the path to Skyrim.esm as argument 1."""
import struct as s, mmap, sys, zlib, math
def scan(m,start,end,types,world=None,cell=None):
    while start<end:
        t,n,flags,fid=s.unpack_from('<4sIII',m,start)
        if t==b'GRUP':
            if fid==1:
                world=flags
            if fid==6:
                cell=flags
            if (fid!=0 or flags.to_bytes(4,'little') in types) :
                yield from scan(m,start+24,start+n,types,world,cell)
            start+=n
            continue
        start+=24
        if t in types and not flags&32:
            data=m[start:start+n]
            if flags&0x40000: data=zlib.decompress(data[4:])
            p=0
            parts={}
            while p<len(data):
                key,l=s.unpack_from('<4sH',data,p)
                p+=6
                if key==b'XXXX':
                    l, key=s.unpack_from('<I4s',data,p)
                    p+=10
                parts.setdefault(key,[]).append(data[p:p+l])
                p+=l
            yield t,fid,parts,world,cell
        start+=n
def records(types):
    with open(sys.argv[1],'rb') as f, mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as m:
        yield from scan(m,0,len(m),types.encode().split())
def val(d,k,default=b''):
    return d.get(k,[default])[0]
def name(d): return val(d,b'EDID').rstrip(b'\0').decode('ascii','replace')
def uid(d,k): return int.from_bytes(val(d,k),'little')
def pos(d): return tuple(round(x) for x in s.unpack_from('<fff',val(d,b'DATA')))
if __name__=='__main__':
    ids={}
    for t,i,d,w,c in records('WRLD CELL REFR STAT LVLN NPC_'):
        n=name(d)
        if t==b'STAT': ids[i]=n
        if t==b'LVLN' and 'Bandit' in n and 'Boss' not in n:
            print(hex(i),n,[ (lv,hex(entry),num) for lv,entry,num in (s.unpack('<H2xIH2x',x) for x in d.get(b'LVLO',[]))][:10])
        if t==b'CELL' and n in ['WhiterunExterior01','Riverwood','Riverwood01','RiverwoodExterior01']:print(n,val(d,b'XCLC'))
        if t==b'REFR' and w==60 and b'DATA' in d:
            x,y,z=pos(d)
            if -14000<x<22000 and -61000<y<2000 and (b'XMRK' in d or ('Riverwood' in n or 'Whiterun' in n) and ('Marker' in n or 'Map' in n)):
                print('marker',hex(i),n,(x,y,z),hex(uid(d,b'NAME')),val(d,b'TNAM'),hex(uid(d,b'XTEL')&0xffffffff))
