#pragma once
#include "catalog.hpp"
#include <filesystem>
#include <fstream>
#include <queue>
#include <stdexcept>
#include <unordered_map>
#include <cstring>
#include <zlib.h>

namespace rb {
// Read exterior NAVM records from active plugins. No game geometry is packaged.
class Network {
    struct Vertex {float x,y,z; Point point()const {return {x,y,z};}};
    struct Node {
        Vertex center;
        int next[3]{-1,-1,-1};
        int component=-1;
        bool preferred=false, water=false, landing=false;
    };
    struct Chunk {int start,size;};
    struct Link {int from,slot;uint32_t mesh;int triangle;};
    std::vector<Node> nodes;
    std::unordered_map<uint32_t,Chunk> meshes;
    std::vector<Link> portals;
    std::unordered_map<int,std::vector<int>> cells;
    size_t connected=0;
    int primary=-1;
    static int tile(double x){return int(std::floor(x/4096));}
    static int cell(int x,int y){return x*1024+y;}
    static void require(bool ok){if(!ok)throw std::runtime_error("unsupported or incomplete NAVM");}
    template<class T> static T read(const char* ptr){
        T x;std::memcpy(&x,ptr,sizeof(T));return x;
    }
    static uint32_t u32(const char* p){return read<uint32_t>(p);}
    static uint16_t u16(const char* p){return read<uint16_t>(p);}
    const Plugin* source=nullptr;
    unsigned global(unsigned id)const{return source?source->resolve(id):id;}
    void decode(uint32_t id,const char* p,size_t len,unsigned worldID){
        require(len>=24);
        if(global(u32(p+8))!=worldID)return;
        require(u32(p)==12);
        size_t nv=u32(p+16),off=20+nv*12;
        require(nv<65536&&off+4<=len);
        auto verts=p+20;
        auto vert=[&](int i){
            require(size_t(i)<nv);
            auto q=read<Vertex>(verts+12*i);
            require(std::abs(q.x)<1000000&&std::abs(q.y)<1000000&&std::abs(q.z)<1000000);
            return q;
        };
        size_t nt=u32(p+off);
        auto tri=p+off+4;
        off+=4+16*nt;
        require(nt<65536&&off+4<=len);
        size_t links=u32(p+off);
        require(off+4+10*links<=len);
        int start=int(nodes.size());
        meshes[id]={start,int(nt)};
        for(size_t j=0;j<nt;j++,tri+=16){
            Node n;
            auto flags=u16(tri+12);
            if(flags&8){nodes.push_back(n);continue;}
            auto a=vert(u16(tri)),b=vert(u16(tri+2)),c=vert(u16(tri+4));
            n.center={(a.x+b.x+c.x)/3,(a.y+b.y+c.y)/3,(a.z+b.z+c.z)/3};
            n.preferred=bool(flags&64);n.water=bool(flags&512);
            auto area2=std::abs((b.x-a.x)*(c.y-a.y)-(c.x-a.x)*(b.y-a.y));
            auto span=[](Vertex v,Vertex w){return std::hypot(v.x-w.x,v.y-w.y);};
            float width=std::max({span(a,b),span(b,c),span(c,a)});
            float dz=std::max({a.z,b.z,c.z})-std::min({a.z,b.z,c.z});
            n.landing=!n.water && !(flags&32) && area2>width*70 && dz<=width*.45f;
            for(int s=0;s<3;s++){
                auto k=u16(tri+6+2*s);
                if(k==0xffff)continue;
                if(flags&(1<<s)){
                    if(k>=links)continue;
                    auto e=p+off+4+10*k;
                    if(u32(e)==0)portals.push_back({start+int(j),s,global(u32(e+4)),u16(e+8)});
                }else if(k<nt)n.next[s]=start+k;
            }
            nodes.push_back(n);
        }
    }
    void record(uint32_t id,unsigned flags,std::vector<char>& bytes,unsigned worldID){
        std::vector<char> inflated;
        if(flags&0x40000){
            require(bytes.size()>=4);
            uLongf size=u32(bytes.data());
            require(size>0&&size<=16*1024*1024);
            inflated.resize(size);
            require(uncompress(reinterpret_cast<Bytef*>(inflated.data()),&size,
                 reinterpret_cast<const Bytef*>(bytes.data()+4),uLong(bytes.size()-4))==Z_OK&&size==inflated.size());
            inflated.swap(bytes);
        }
        for(size_t i=0;i+6<=bytes.size();){
            auto p=bytes.data()+i;
            size_t size=u16(p+4);i+=6;
            if(std::memcmp(p,"XXXX",4)==0){
                require(i+10<=bytes.size());
                size=u32(p+6);p+=10;i+=10;
            }
            require(i+size<=bytes.size());
            if(std::memcmp(p,"NVNM",4)==0){decode(id,bytes.data()+i,size,worldID);return;}
            i+=size;
        }
    }
    void scan(std::ifstream& file,uint64_t begin,uint64_t end,unsigned worldID,int depth=0){
        require(depth<12);
        for(auto i=begin;i+24<=end;){
            char h[24];
            file.seekg(i);require(bool(file.read(h,24)));
            auto len=u32(h+4),flags=u32(h+8),id=u32(h+12);
            if(!std::memcmp(h,"GRUP",4)){
                require(len>=24&&i+len<=end);
                if((id!=0||!std::memcmp(h+8,"WRLD",4))&&(id!=1||flags==worldID))
                    scan(file,i+24,i+len,worldID,depth+1);
                i+=len;
            }else{
                i+=24;require(i+len<=end);
                if(!std::memcmp(h,"NAVM",4)&&!(flags&32)){
                    require(len<=16*1024*1024);
                    std::vector<char> raw(len);
                    require(bool(file.read(raw.data(),len)));
                    record(id,flags,raw,worldID);
                }
                i+=len;
            }
        }
    }
    void index(){
        for(auto l:portals){
            auto it=meshes.find(l.mesh);
            if(it!=meshes.end() && l.triangle<it->second.size)
                nodes[l.from].next[l.slot]=it->second.start+l.triangle;
        }
        portals.clear();portals.shrink_to_fit();meshes.clear();
        // Keep local groups as well, e.g. a separate island within a mod world.
        std::vector<int> work;
        for(int i=0;i<int(nodes.size());i++){
            if(nodes[i].component>=0)continue;
            nodes[i].component=i;work.clear();work.push_back(i);
            for(size_t k=0;k<work.size();k++){
                int cur=work[k];
                auto& n=nodes[cur];
                for(auto& j:n.next){
                    if(j<0)continue;
                    if(distance(n.center.point(),nodes[j].center.point())>4096){j=-1;continue;}
                    if(nodes[j].component<0){nodes[j].component=i;work.push_back(j);}
                }
            }
            if(work.size()>connected){connected=work.size();primary=i;}
        }
        require(connected>0);
        for(int i=0;i<int(nodes.size());i++)if(nodes[i].component==primary||nodes[i].next[0]>=0||nodes[i].next[1]>=0||nodes[i].next[2]>=0){
            auto& n=nodes[i];
            auto p=n.center;cells[cell(tile(p.x),tile(p.y))].push_back(i);
        }
    }
    int nearest(Point p,int group=-1)const{
        if(!(std::abs(p.x)<1000000&&std::abs(p.y)<1000000&&std::abs(p.z)<1000000))return -1;
        int best=-1;
        double score=4096.*4096;
        for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){
            auto it=cells.find(cell(tile(p.x)+dx,tile(p.y)+dy));
            if(it==cells.end())continue;
            for(auto i:it->second){
                if(group!=-1&&nodes[i].component!=group)continue;
                auto v=nodes[i].center;
                double x=v.x-p.x,y=v.y-p.y,z=v.z-p.z;
                double d=x*x+y*y+3*z*z+(nodes[i].water?400000.:0.);
                if(d<score&&std::abs(z)<1600){best=i;score=d;}
            }
        }
        return best;
    }
    std::vector<int> path(int start,int end,std::optional<Point> avoid)const{
        using Item=std::pair<float,int>;
        std::priority_queue<Item,std::vector<Item>,std::greater<Item>> open;
        std::vector<int> via(nodes.size(),-1);
        std::vector<float> g(nodes.size(),1e30f);
        auto separation=[&](int i,int j){
            auto a=nodes[i].center,b=nodes[j].center;
            float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
            return std::sqrt(x*x+y*y+z*z);
        };
        auto cost=[&](int i){return nodes[i].water?16.f:(nodes[i].preferred?1.f:3.8f);};
        g[start]=0;open.push({separation(start,end),start});
        while(!open.empty()){
            auto [f,i]=open.top();open.pop();
            if(i==end)break;
            if(f>g[i]+separation(i,end)+.01f)continue;
            for(int j:nodes[i].next){
                if(j<0||nodes[j].component!=nodes[start].component)continue;
                if(avoid&&(nodes[j].water||distance(nodes[j].center.point(),*avoid)<800))continue;
                float alt=g[i]+separation(i,j)*(cost(i)+cost(j))*.5f;
                if(alt>=g[j])continue;
                g[j]=alt;via[j]=i;open.push({alt+separation(j,end),j});
            }
        }
        if(start!=end&&via[end]<0)return {};
        std::vector<int> result;
        for(int i=end;i>=0;i=via[i])result.push_back(i);
        std::reverse(result.begin(),result.end());return result;
    }
public:
    size_t size()const{return connected;}
    std::optional<Point> crossingNear(Point structure)const{
        int id=nearest(structure);
        if(id<0||!nodes[id].landing||nodes[id].water)return {};
        auto q=nodes[id].center.point();
        if(distance(q,structure)>900)return {};
        return q;
    }
    void load(const std::filesystem::path& master,unsigned worldID){
        std::ifstream f(master,std::ios::binary|std::ios::ate);
        require(bool(f)&&f.tellg()>24);
        nodes.reserve(worldID==60?2300000:240000);
        scan(f,0,uint64_t(f.tellg()),worldID);
        index();
    }
    size_t load(const Catalog& db,unsigned worldID){
        std::vector<Catalog::Mesh> records;
        for(auto& [id,m]:db.meshes)if(m.world==worldID)records.push_back(m);
        std::sort(records.begin(),records.end(),[](auto& a,auto& b){
            return a.file==b.file?a.offset<b.offset:a.file<b.file;
        });
        unsigned current=~0u;
        std::ifstream file;
        size_t skipped=0;
        for(auto& m:records){
            if(current!=m.file){
                current=m.file;source=&db.sources.at(current);
                file=std::ifstream(source->path,std::ios::binary);
            }
            if(!file){++skipped;continue;}
            std::vector<char> raw(m.length);
            file.seekg(m.offset);
            if(!file.read(raw.data(),m.length)){++skipped;continue;}
            auto oldNodes=nodes.size(),oldLinks=portals.size();
            try{record(m.id,m.flags,raw,worldID);}
            catch(const std::runtime_error&){
                nodes.resize(oldNodes);portals.resize(oldLinks);meshes.erase(m.id);++skipped;
            }
        }
        source=nullptr;
        index();
        return skipped;
    }
    std::optional<Plan> route(Point from,Point to,std::optional<Point> avoid={})const;
};
}

namespace rb {
inline std::optional<Plan> Network::route(Point from,Point to,std::optional<Point> avoid)const{
    if(distance(from,to)<160)return {};
    int first=nearest(from),last=nearest(to);
    if(first<0||last<0)return {};
    if(nodes[first].component!=nodes[last].component){
        first=nearest(from,primary);last=nearest(to,primary);
        if(first<0||last<0)return {};
    }
    auto ids=path(first,last,avoid);
    if(ids.empty())return {};
    Plan result;
    auto pt=[&](size_t i){return nodes[ids[i]].center.point();};
    // All five positions must be on walkable triangles ahead on this exact path.
    auto layout=[&](size_t i,Zone& z){
        int count=0;double length=0;
        for(size_t j=i+1;j<ids.size();j++){
            auto& n=nodes[ids[j]];
            length+=distance(pt(j-1),pt(j));
            if(length>2300||n.water)break;
            auto q=pt(j);
            double d=distance(q,pt(i));
            if(!n.landing||d<670||d>1700||std::abs(q.z-pt(i).z)>480)continue;
            bool far=true;
            for(int k=0;k<count;k++)if(distance(q,z.north[k])<160)far=false;
            if(far)z.north[count++]=q;
            if(count==5)return true;
        }
        return false;
    };
    std::vector<double> prefix(ids.size(),0);
    for(size_t i=1;i<ids.size();i++)prefix[i]=prefix[i-1]+distance(pt(i-1),pt(i));
    double nextStop=4200,nextAmbush=std::clamp(prefix.back()*.29,3800.,14500.);
    std::vector<bool> halt(ids.size());
    for(size_t i=1;i+1<ids.size();i++){
        auto& n=nodes[ids[i]];
        if(!n.landing||!n.preferred||prefix.back()-prefix[i]<3200)continue;
        if(distance(from,pt(i))<2800||distance(to,pt(i))<2800)continue;
        if(prefix[i]>=nextAmbush && result.generated.size()<6){
            Zone z{1000+ids[i]};
            if(layout(i,z)){
                result.generated.push_back(z);halt[i]=true;
                nextAmbush=prefix[i]+22000;
            }
        }
        if(!halt[i]&&prefix[i]>=nextStop){
            halt[i]=true;
            Zone z{1000+ids[i]};
            if(layout(i,z))result.storyZones.push_back(z);
        }
        if(halt[i])nextStop=prefix[i]+11000;
    }
    // Reduce tiny zigzags from triangle centroids. Never skip a stop or a turn.
    result.steps.push_back({from,0,-1});
    auto add=[&](Point q,int id,bool stop){
        auto a=result.steps.back();double d=distance(a.pos,q);
        if(d>.5)result.steps.push_back({q,a.minutes+d/speed,id,stop});
        else if(id==-2)result.steps.back().node=-2;
    };
    size_t anchor=0;
    add(pt(0),-1,false);
    for(size_t i=1;i<ids.size();i++){
        bool keep=halt[i]||i+1==ids.size()||prefix[i]-prefix[anchor]>=850;
        if(!keep){
            auto a=pt(anchor),b=pt(i+1);
            auto span=prefix[i+1]-prefix[anchor];
            for(size_t j=anchor+1;j<=i&&span>0;j++)
                if(distance(pt(j),lerp(a,b,(prefix[j]-prefix[anchor])/span))>145){keep=true;break;}
        }
        if(keep){
            add(pt(i),1000+ids[i],halt[i]);
            auto& step=result.steps.back();auto& node=nodes[ids[i]];
            step.walkable=node.landing;
            step.site.road=node.preferred&&!node.water;
            step.site.fork=node.landing&&node.next[0]>=0&&node.next[1]>=0&&node.next[2]>=0;
            if(node.water){
                for(auto j=result.steps.rbegin();j!=result.steps.rend();++j){
                    if(j->walkable&&distance(j->pos,step.pos)>1200){
                        j->site.river=true;j->site.crossing=step.pos;break;
                    }
                }
            }
            anchor=i;
        }
    }
    add(to,-2,false);
    if(result.steps.size()<2||result.total()>3*1440)return {};
    return result;
}
}
