#pragma once
#include "style.hpp"
#include "road.hpp"
namespace rb::prompts {
enum Key { confirm, secondary, cancel, count };
struct Art { const char *cap,*file,*symbol;int frame; };
constexpr Art art[2][count]{
    {{"E","KeyE","E",18},{"R","KeyR","R",19},{"Esc","KeyEsc","Esc",1}},
    {{"A","PadA","360_A",276},{"X","PadX","360_X",278},{"B","PadB","360_B",277}}
};
struct Device {
    bool pad=false;
    void key(bool controller){pad=controller;}
    void mouse(int dx,int dy){if(dx>2||dx<-2||dy>2||dy<-2)pad=false;}
    void stick(float x,float y){if(x*x+y*y>.16f)pad=true;}
};
struct Slot {
    float x=0,y=0;
    bool enabled=true;
    bool used()const{return y>0;}
};
struct Layout {
    float w,h;
    Slot slots[count]{};
};
inline Layout layout(const TravelStyle& style,Phase state,bool canStop,const Card& card){
    float w=style.width;
    Layout p{w,float(48+(style.times?25:0)+(style.hints?38:0))};
    if(state==Phase::scene){
        p.h=88;
        Option choices[]={card.first,card.second,card.third};
        for(int i=0;i<count;i++)if(choices[i].label){
            p.slots[i]={w*.104f,p.h-4,choices[i].available};p.h+=32;
        }
    }else if(style.hints&&(state==Phase::preview||state==Phase::running||state==Phase::choice||state==Phase::stopPrompt)){
        if(state!=Phase::running||canStop)p.slots[state==Phase::running?secondary:confirm]={w*.133f,p.h-22};
        p.slots[cancel]={w*.56f,p.h-22};
    }
    return p;
}
struct Box {float left,top,scale;};
inline Box panelBox(const TravelStyle& s,Layout p,float w,float h){
    float base=std::min(w/1280.f,h/720.f);
    float k=std::min(base*s.scale,(w-24*base)/p.w);
    float half=p.w*k*.5f;
    float left=std::clamp(w*.5f+s.dx*base,half,w-half)-half;
    return {left,s.panelTop(h,p.h*k,base),k};
}
}
