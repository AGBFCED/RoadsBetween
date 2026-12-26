#pragma once
#include <string>
#include <fstream>
#include <algorithm>
#include <charconv>
#include <map>
#include <cmath>
#include <sstream>
#include <array>
namespace rb {
struct TravelStyle {
    float scale=1,width=700,dx=0,title=21,text=16,hint=15,line=3,radius=6;
    int skyScale=75;
    static constexpr int artMin=50,artMax=225;
    int artScale=100;
    bool pictures=true,sky=true,times=true,hints=true,stops=true,png=true;
    unsigned accent=0xff81c6eb,cream=0xffe9f6fa,muted=0xffcfc9c0,bg=0xe31f1910;
    unsigned panelTint=0xffffff,iconTint=0xffffffff;
    float panelTop(float height,float panel,float unit) const{
        return std::max(0.f,height-panel-78*unit);
    }
    static std::array<float,3> rgb(unsigned c){
        return {(c&255)/255.f,((c>>8)&255)/255.f,((c>>16)&255)/255.f};
    }
    static unsigned withRGB(unsigned c,const std::array<float,3>& values){
        unsigned result=c&0xff000000;
        for(unsigned i=0;i<3;++i)
            result|=unsigned(std::lround(std::clamp(values[i],0.f,1.f)*255))<<(8*i);
        return result;
    }
    static std::string hex(unsigned c){
        constexpr auto digits="0123456789ABCDEF";
        std::string text="#";
        for(unsigned i=0;i<3;++i,c>>=8){text+=digits[(c>>4)&15];text+=digits[c&15];}
        return text;
    }
    int opacity()const{return int(std::lround((bg>>24)*100./255));}
    void setOpacity(int percent){
        bg=(bg&0xffffff)|(unsigned(std::clamp(percent,20,100)*255/100)<<24);
    }
    std::string updated(std::istream& in)const{
        std::map<std::string,std::string> changes{
            {"Accent",hex(accent)},{"Text",hex(cream)},{"Muted",hex(muted)},{"Background",hex(bg)},
            {"PanelTint",hex(panelTint)},{"IconTint",hex(iconTint)},{"Opacity",std::to_string(opacity())},
            {"UsePNG",std::to_string(png)},{"ShowTime",std::to_string(times)},{"ShowSky",std::to_string(sky)},
            {"SkyScale",std::to_string(skyScale)},{"ShowArt",std::to_string(pictures)},
            {"ArtScale",std::to_string(artScale)},
            {"ShowStops",std::to_string(stops)},{"ShowHints",std::to_string(hints)}};
        std::ostringstream out;
        std::string row;
        while(std::getline(in,row)){
            if(row.starts_with("\xef\xbb\xbf")){out<<row.substr(0,3);row.erase(0,3);}
            auto key=row.substr(0,row.find('='));
            key.erase(0,key.find_first_not_of(" \t"));
            key.erase(key.find_last_not_of(" \t")+1);
            if(auto it=changes.find(key);it!=changes.end()){
                if(it->second.empty())continue;
                out<<key<<"="<<it->second<<"\n";
                it->second.clear();
            }else out<<row<<"\n";
        }
        for(const auto& [key,value]:changes)if(!value.empty())out<<key<<"="<<value<<"\n";
        return out.str();
    }
    bool read(std::istream& in){
        std::map<std::string,std::string> kv;
        std::string row;
        while(std::getline(in,row)){
            if(row.starts_with("\xef\xbb\xbf"))row.erase(0,3);
            auto i=row.find('=');
            if(i==std::string::npos||row.starts_with(';'))continue;
            auto clean=[](std::string v){
                auto first=v.find_first_not_of(" \t\r");
                return first==std::string::npos?std::string{}:v.substr(first,v.find_last_not_of(" \t\r")-first+1);
            };
            kv[clean(row.substr(0,i))]=clean(row.substr(i+1));
        }
        bool valid=!kv.empty();
        auto numeric=[&](const char* key,int def,int lo,int hi){
            if(!kv.contains(key))return def;
            auto& s=kv[key];
            int val=0;
            auto r=std::from_chars(s.data(),s.data()+s.size(),val);
            if(r.ec!=std::errc{}||r.ptr!=s.data()+s.size()){valid=false;return def;}
            return std::clamp(val,lo,hi);
        };
        auto color=[&](const char* key,unsigned def){
            if(!kv.contains(key))return def;
            auto& s=kv[key];
            if(s.size()!=7||s.front()!='#'){valid=false;return def;}
            unsigned v=0;
            auto r=std::from_chars(s.data()+1,s.data()+7,v,16);
            if(r.ec!=std::errc{}||r.ptr!=s.data()+7){valid=false;return def;}
            return 0xff000000u|(v>>16)|(v&0xff00)|((v&255)<<16);
        };
        png=numeric("UsePNG",1,0,1);
        pictures=numeric("ShowArt",1,0,1);
        artScale=numeric("ArtScale",100,artMin,artMax);
        scale=numeric("Scale",100,60,160)*.01f;
        width=float(numeric("Width",700,420,1060));
        dx=float(numeric("OffsetX",0,-960,960));
        title=float(numeric("TitleSize",21,14,26));text=float(numeric("TextSize",16,12,19));
        hint=float(numeric("HintSize",15,12,19));
        sky=numeric("ShowSky",1,0,1);
        skyScale=numeric("SkyScale",75,60,100);
        times=numeric("ShowTime",1,0,1);hints=numeric("ShowHints",1,0,1);stops=numeric("ShowStops",1,0,1);
        line=float(numeric("LineWidth",3,1,7));radius=float(numeric("MarkerSize",6,3,12));
        accent=color("Accent",accent);cream=color("Text",cream);muted=color("Muted",muted);
        panelTint=color("PanelTint",panelTint)&0xffffff;
        iconTint=color("IconTint",iconTint);
        bg=color("Background",bg);setOpacity(numeric("Opacity",89,20,100));
        return valid;
    }
};
}
