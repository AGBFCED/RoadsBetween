"""Survey a manually traced Tamriel road against the local exterior navmesh."""
import json, math, pathlib, sys
from esm import records, val, s, pos, name
# World coordinates traced from road statics, bridges and the city approach.
road = [
 (17225,-47204),(19000,-46700),(20414,-46042),(21580,-45238),
 (21941,-44792),(23020,-43703),(24409,-42253),(25189,-41218),
 (25040,-40802),(24283,-39517),(23459,-38293),(23454,-37831),
 (23693,-37193),(24654,-36373),(25996,-35839),(27073,-34976),
 (27620,-33950),(27790,-33070),(27936,-32318),(28049,-31443),
 (27852,-30797),(27645,-30041),(28100,-29835),(28630,-30200),
 (28921,-29903),(28808,-29214),(28310,-28775),(27350,-28395),
 (26210,-28336),(25593,-27927),(25422,-27584),(25400,-26950),
 (25832,-26226),(26465,-25566),(27390,-24452),(28092,-23801),
 (29188,-22880),(30622,-22187),(31839,-21419),(32509,-20947),
 (33403,-20240),(34164,-18935),(34350,-17859),(34148,-16954),
 (32712,-16768),(30797,-16634),(29230,-16748),(27504,-16647),
 (26098,-16437),(24995,-15822),(23075,-15173),(21018,-14894),
 (19751,-14636),(18313,-14085),(17567,-13341),(17372,-12285),
 (17213,-10941),(16629,-10085),(16259,-8852),(15936,-6976),
 (15930,-5840),(16162,-4773),(17029,-4255),(17933,-4699),
 (18112,-5632),(18110,-6479),(18256,-7155),(18673,-7397),(18942,-7426)]
def extract():
    markers={}
    with open('build/nav.txt','w') as out:
        for t,i,d,w,c in records('WRLD REFR NAVM'):
            if t==b'REFR' and i in [0x162a4,0x162ce,0xe732c]:
                markers[i]=(w,name(d),pos(d))
            if t!=b'NAVM' or w!=60: continue
            v=val(d,b'NVNM')
            rev,_,world,y,x,n=s.unpack_from('<IIIhhI',v)
            if world!=60 or not (2<=x<=9 and -13<=y<=0): continue
            assert rev==12
            vs=list(s.iter_unpack('<fff',v[20:20+12*n]))
            offset=20+12*n
            for j in range(s.unpack_from('<I',v,offset)[0]):
                a,b,c=s.unpack_from('<HHH',v,offset+4+j*16)
                print(*(round(p,1) for k in [a,b,c] for p in vs[k]),file=out)
    print(markers)
    assert markers[0x162ce][1]=='WhiterunMapMarkerREF' and markers[0x162a4][1]=='RiverwoodMapMarker'
def surface(x,y):
    result=[]
    for a,b,c,d,e,f,g,h,i in mesh.get((x//512,y//512),[]):
        det=(e-h)*(a-g)+(g-d)*(b-h)
        if not det: continue
        u=((e-h)*(x-g)+(g-d)*(y-h))/det
        v=((h-b)*(x-g)+(a-g)*(y-h))/det
        if min(u,v,1-u-v)>=-0.00001:
            result.append(round(u*c+v*f+(1-u-v)*i))
    return sorted(set(result))
if __name__=='__main__' and len(sys.argv)>1: extract()
mesh={}
for row in open('build/nav.txt'):
    tri=list(map(float,row.split()))
    xs,ys=tri[::3],tri[1::3]
    for x in range(math.floor(min(xs)/512),math.floor(max(xs)/512)+1):
        for y in range(math.floor(min(ys)/512),math.floor(max(ys)/512)+1):
            mesh.setdefault((x,y),[]).append(tri)
def snap(x,y):
    for r in range(0,501,20):
        for a in range(0,360,30):
            dx,dy=round(r*math.sin(math.radians(a))), round(r*math.cos(math.radians(a)))
            zs=surface(x+dx,y+dy)
            if zs: return [x+dx,y+dy,zs[-1]]
    raise ValueError((x,y))
if __name__=='__main__':
    points=[snap(*p) for p in road]
    for j,p in enumerate(points):
        if j in [4,16,17,18,33,34,35,36,37,38,68] or tuple(p[:2])!=road[j] or len(surface(*p[:2]))>1:
            print(j,road[j],p,surface(*p[:2]))
    data=dict(version=1,world='Skyrim.esm:00003C',unitsPerMinute=405,
              destinations={'Skyrim.esm:0162A4':4,'Skyrim.esm:0162CE':68},
              stops=[12,17,30,36,45,54],points=points,zones=[])
    for j in [17,36]:
        x,y,z=points[j]
        dx,dy,_=[b-a for a,b in zip(points[j-1],points[j+1])]
        length=math.hypot(dx,dy)
        dx,dy=dx/length,dy/length
        zone={'index':j}
        for direction,key in [(1,'north'),(-1,'south')]:
            group=[snap(round(x+direction*(dx*forward-dy*side)),round(y+direction*(dy*forward+dx*side))) for forward,side in [(780,-125),(850,125),(1080,0),(1290,-135),(1350,135)]]
            print(j,key,group)
            zone[key]=group
        data['zones'].append(zone)
    pathlib.Path('build/survey.json').write_text(json.dumps(data,indent=2))
