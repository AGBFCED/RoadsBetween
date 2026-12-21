#pragma once
#include "style.hpp"
#include "road.hpp"
namespace rb::prompts {
enum Key { confirm, secondary, cancel, count };
struct Art { const char *cap,*file; };
constexpr Art art[2][count]{
    {{"E","KeyE"},{"R","KeyR"},{"Esc","KeyEsc"}},
    {{"A","PadA"},{"X","PadX"},{"B","PadB"}}
};
// Map cursor input and the three direct story buttons are independent.
struct MapPointer {
    std::uint32_t count=0;
    float x=0,y=0;
    template<class Movie> void suspend(Movie* movie){
        if(!movie||!movie->GetMouseCursorCount())return;
        if(!count){
            count=movie->GetMouseCursorCount();
            std::uint32_t buttons=0;
            movie->GetMouseState(0,&x,&y,&buttons);
        }
        movie->NotifyMouseState(-32768.f,-32768.f,0);
        movie->SetMouseCursorCount(0);
    }
    template<class Movie> void restore(Movie* movie){
        if(movie&&count){
            movie->SetMouseCursorCount(count);
            movie->NotifyMouseState(x,y,0);
        }
        count=0;
    }
};
constexpr Action mouseAction(Phase state,unsigned button){
    if(state!=Phase::preview&&state!=Phase::scene&&state!=Phase::choice&&
       state!=Phase::stopPrompt&&state!=Phase::activity)return Action::none;
    if(button==0)return Action::accept;
    if(button==1)return Action::back;
    if(button==2&&state==Phase::scene)return Action::stop;
    return Action::none;
}
struct Device {
    bool pad=false;
    void key(bool controller){pad=controller;}
    void mouse(int dx,int dy){if(dx>2||dx<-2||dy>2||dy<-2)pad=false;}
    void stick(float x,float y){if(x*x+y*y>.16f)pad=true;}
};
struct Slot {
    float y=0;
    bool enabled=true;
    bool used()const{return y>0;}
};
struct Layout {
    float w,h;
    Slot slots[count]{};
};
inline Layout layout(const TravelStyle& style,Phase state,bool canStop,const Card& card,bool complete=false){
    float w=style.width;
    Layout p{w,float(48+(style.times?25:0)+(style.hints?38:0))};
    if(state==Phase::activity){
        p.h=132;
        if(complete)p.slots[confirm]={107};
    }
    else if(state==Phase::scene){
        p.h=88;
        Option choices[]={card.first,card.second,card.third};
        for(int i=0;i<count;i++)if(choices[i].label){
            p.slots[i]={p.h-4,choices[i].available};p.h+=32;
        }
    }else if(style.hints&&(state==Phase::preview||state==Phase::running||state==Phase::choice||state==Phase::stopPrompt)){
        if(state!=Phase::running||canStop)p.slots[state==Phase::running?secondary:confirm]={p.h-22};
        p.slots[cancel]={p.h-22};
    }
    return p;
}
// Widths are in panel units. Measure text on the render thread with the active
// font. Treat an icon and its caption as a single item, including wide Esc.
constexpr float keyWidth(bool pad,int key){
    return key==count?0.f:(!pad&&key==cancel?40.f:24.f);
}
struct Column {
    float key=0,text=0;
    float prefix()const{return key>0?key+8.f:0.f;}
    float width()const{return prefix()+text;}
};
struct Row {
    float left,right;
    Column first,second;
};
inline Row centered(float panel,Column a,Column b){
    float space=panel-44.f;
    float gap=b.width()>0?std::clamp(panel*.12f,32.f,96.f):0.f;
    float room=space-a.prefix()-b.prefix();
    float text=a.text+b.text;
    // Narrow the central gap before shrinking long translated labels.
    gap=std::min(gap,std::max(20.f,room-text));
    if(text>room-gap){
        float ratio=(room-gap)/text;
        a.text*=ratio;b.text*=ratio;
    }
    float start=(panel-a.width()-gap-b.width())*.5f;
    return {start,start+a.width()+gap,a,b};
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
