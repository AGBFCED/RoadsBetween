#pragma once
#include "prompts.hpp"
#include <string_view>

namespace rb::illustrations {
// The art catalogue is separate from save IDs. 1..90 follow the existing
// encounter menu. F1..F9 and variations are local presentation choices only.
constexpr int columns=3,rows=6,perSheet=columns*rows,sheets=8,total=perSheet*sheets;
static_assert(lastStory==116&&firstAttack==117&&vanillaEvent==126&&int(Link::count)==10);
enum Variant {blueGate=100,robbery,aid,trap,hunter,search,coffin,crimson,repaired};
static_assert(repaired+36==total);
inline int select(const Session& trip){
    if(trip.state==Phase::choice){
        if(trip.vanilla)return 90;
        int i=typeIndex(trip.threat);
        return i>=0&&i<int(names.size())?81+i:0;
    }
    if(trip.state!=Phase::scene&&trip.state!=Phase::activity)return 0;
    const auto& t=trip.tales;
    if(t.link!=Link::none)return 90+int(t.link);
    // Never expose secret rolls before their reveal. The M'aiq attack is
    // already in the opening text. An ordinary traveller's ambush isn't.
    std::string_view line;
    if(trip.state==Phase::activity&&trip.work.ending)line=trip.work.ending;
    else if(t.beat==Beat::receipt&&t.message)line=t.message;
    switch(t.active){
    case Tale::checkpoint:
        if(t.beat==Beat::interview||
           (trip.state==Phase::activity&&trip.work.label&&std::string_view(trip.work.label)=="questioning"))return search;
        if(trip.last<trip.route.steps.size()&&trip.route.steps[trip.last].site.owner==2)return blueGate;
        break;
    case Tale::maiq:if(t.secret)return robbery;break;
    case Tale::stranger:
        if(t.beat==Beat::trap||line=="trapSeen"||line=="banditsClose")return trap;
        if(t.beat==Beat::aid||line=="woundSeen"||line=="charity"||line=="warned")return aid;
        break;
    case Tale::snow:if(t.beat==Beat::camp||t.beat==Beat::shop||line=="boughtTorch"||line=="warned")return hunter;break;
    case Tale::pilgrim:
        if(t.beat==Beat::reveal||line=="coffinAlive"||line=="coffinAsh"||line=="farewell"||line=="partWays")return coffin;
        break;
    case Tale::nirnroot:if(line=="foundRed")return crimson;break;
    case Tale::cart:if(line=="paidFix"||line=="paidWood")return repaired;break;
    case Tale::tracks:if(line=="wolvesClose")return 81+typeIndex(Threat::wolf);break;
    default:break;
    }
    const int id=numberOf(t.active);
    if(id>=firstLesson&&id<=lastStory)return repaired+1+id-firstLesson;
    return id>=1&&id<firstLesson?id:0;
}
// Keep the crop and the destination on whole texel / pixel boundaries.
// The shipped 1254-square sheets have 418x209 cells. Inset 6x3 so that
// sampling at 100 percent is exactly 406x203 with no adjacent-cell bleed.
constexpr float defaultSheet=1254.f;
struct Tile {int sheet;float left,top,right,bottom;int nativeHeight;};
inline Tile tile(int id,float width=defaultSheet,float height=defaultSheet){
    if(id<1||id>total)return {-1,0,0,0,0,0};
    if(!(width>=96&&height>=96&&width<=16384&&height<=16384))width=height=defaultSheet;
    const int index=(id-1)%perSheet;
    const float cw=width/columns,ch=height/rows;
    const int half=int(std::floor(std::min(cw*.5f,ch)*.972f));
    const float left=std::round((index%columns+.5f)*cw-half);
    const float top=std::round((index/columns+.5f)*ch-half*.5f);
    return {(id-1)/perSheet,left/width,top/height,(left+2*half)/width,(top+half)/height,half};
}
// Sheets 3, 5 and 6 are optional replacements for the shared scenes.
// When absent, display the related painting and a specific journal seal.
struct Painting {int id;int seal;};
inline Painting resolve(int id,bool hasSheet){
    static constexpr int shared[]={
        28,62,58,18,10,3,29,17,20,3,26,17,32,26,57,21,31,1,
        16,25,26,34,19,19,27,5,58,34,26,55,65,6,33,3,70,34,
        5,18,68,16,25,7,60,67,17,68,58,60,58,2,3,8,15,25
    };
    static_assert(std::size(shared)==54);
    if(id<1||id>total)return {0,-1};
    if(hasSheet)return {id,-1};
    if(id>repaired)return {0,-1};
    const int index=(id>=37&&id<=54)?id-37:(id>=73?id-73+18:-1);
    return index<0?Painting{0,-1}:Painting{shared[index],index};
}
struct Bounds {float x,y,w,h;};
inline Bounds bounds(const TravelStyle& style,prompts::Layout keys,float w,float h,float stripHeight,int nativeHeight=203){
    const auto panel=prompts::panelBox(style,keys,w,h);
    const float unit=std::min(w/1280.f,h/720.f);
    const float top=(style.sky?154.f*style.skyScale*.01f+12.f:14.f)*unit;
    const float bottom=panel.top-stripHeight-12*unit;
    const float requested=std::round(nativeHeight*style.artScale*.01f);
    const float height=std::min({requested,std::floor((keys.w*panel.scale-14*unit)*.5f),
                                 std::floor(bottom)-std::ceil(top)});
    if(height<36||unit<=0)return {};
    return {std::round(panel.left+keys.w*panel.scale*.5f-height),std::floor(bottom)-height,
            2*height,height};
}
}
