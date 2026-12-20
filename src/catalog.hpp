#pragma once
#include "road.hpp"
#include <filesystem>
#include <fstream>
#include <cstring>
#include <unordered_map>
#include <stdexcept>
#include <zlib.h>

namespace rb {
#include "events.hpp"
struct Plugin {
    std::filesystem::path path;
    // File-local master slots followed by the plugin's own full or light prefix.
    std::vector<unsigned> slots;
    unsigned resolve(unsigned id)const{
        auto i=id>>24;
        if(!id||i>=slots.size())return 0;
        auto prefix=slots[i];
        if(prefix==0xffffffff)return 0;
        return prefix|(id&((prefix>>24)==0xfe?0xfff:0xffffff));
    }
};
struct Catalog {
    struct Mesh {unsigned file,id,world,flags,length;uint64_t offset;};
    struct Event {unsigned world,base;Point pos;};
    std::vector<Plugin> sources;
    std::unordered_map<unsigned,Mesh> meshes;
    std::unordered_map<unsigned,unsigned> refs;
    std::unordered_map<unsigned,Event> events;
    unsigned dragonborn=0;
    static unsigned word(const char* p){unsigned result;std::memcpy(&result,p,4);return result;}
    static void check(bool ok){if(!ok)throw std::runtime_error("invalid plugin record");}
    unsigned worldOf(unsigned ref)const{
        auto it=refs.find(ref);return it==refs.end()?0:it->second;
    }
    void event(unsigned id,unsigned world,const Plugin& src,unsigned flags,std::vector<char>& raw){
        if(flags&0x40000){
            check(raw.size()>=4);
            uLongf n=word(raw.data());check(n>0&&n<=1024*1024);
            std::vector<char> buf(n);
            check(uncompress((Bytef*)buf.data(),&n,(Bytef*)raw.data()+4,uLong(raw.size()-4))==Z_OK&&n==buf.size());
            raw.swap(buf);
        }
        Event e{world};bool placed=false;
        for(size_t i=0;i+6<=raw.size();){
            auto p=raw.data()+i;
            uint16_t len;std::memcpy(&len,p+4,2);i+=6;
            if(i+len>raw.size())return;
            if(!std::memcmp(p,"NAME",4)&&len==4)e.base=src.resolve(word(p+6));
            if(!std::memcmp(p,"DATA",4)&&len>=12){
                float xyz[3];std::memcpy(xyz,p+6,12);
                e.pos={xyz[0],xyz[1],xyz[2]};placed=true;
            }
            i+=len;
        }
        if(placed&&e.base)events[id]=e;
    }
    void scan(std::ifstream& f,unsigned slot,uint64_t start,uint64_t end,unsigned world=0,int depth=0){
        check(depth<14);
        auto& src=sources.at(slot);
        for(auto i=start;i+24<=end;){
            char h[24];
            f.seekg(i);check(bool(f.read(h,24)));
            auto n=word(h+4),flags=word(h+8),local=word(h+12);
            if(!std::memcmp(h,"GRUP",4)){
                check(n>=24&&i+n<=end);
                if(local!=0||!std::memcmp(h+8,"WRLD",4))
                    scan(f,slot,i+24,i+n,local==1?src.resolve(flags):world,depth+1);
                i+=n;continue;
            }
            i+=24;check(i+n<=end);
            auto id=src.resolve(local);
            if(world&&id&&!(flags&4096)){
                if(!std::memcmp(h,"NAVM",4)){
                    if(flags&32)meshes.erase(id);
                    else if(n&&n<=16*1024*1024)meshes[id]={slot,id,world,flags,n,i};
                }else if(!std::memcmp(h,"REFR",4)&&(flags&0x420)){
                    if(flags&32){refs.erase(id);events.erase(id);}
                    else{
                        refs[id]=world;
                        bool original=world==60&&std::binary_search(std::begin(baseEvents),std::end(baseEvents),id);
                        bool dlc=world==dragonborn&&(id>>24)==(dragonborn>>24)&&
                            std::binary_search(std::begin(islandEvents),std::end(islandEvents),id&0xffffff);
                        if((original||dlc)&&n<=1024*1024){
                            std::vector<char> raw(n);check(bool(f.read(raw.data(),n)));
                            event(id,world,src,flags,raw);
                        }
                    }
                }
            }
            i+=n;
        }
    }
    void add(Plugin src){
        std::ifstream f(src.path,std::ios::binary|std::ios::ate);
        check(bool(f)&&f.tellg()>24);
        unsigned slot=unsigned(sources.size());sources.push_back(std::move(src));
        scan(f,slot,0,uint64_t(f.tellg()));
    }
};
}
