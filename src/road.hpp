#pragma once
#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <random>
#include <vector>
#include <cstdint>

namespace rb {
struct Point { double x,y,z; };
struct Zone { int node; Point north[5],south[5]; };
inline Point lerp(Point a,Point b,double t) {
    return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
}
inline double distance(Point a,Point b) {
    return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
}
}
#include "route.hpp"
namespace rb {
constexpr int river=4, gate=int(std::size(road))-1;
struct Step { Point pos; double minutes; int node; };
struct Plan {
    std::vector<Step> steps;
    int direction=1;
    double total() const {return steps.back().minutes;}
    Point at(double t) const {
        for (size_t i=1;i<steps.size();i++) {
            auto &a=steps[i-1],&b=steps[i];
            if (t<=b.minutes) return lerp(a.pos,b.pos,std::clamp((t-a.minutes)/(b.minutes-a.minutes),0.,1.));
        }
        return steps.back().pos;
    }
};
inline const Zone* zone(int id) {
    for (auto& z:zones) if(z.node==id)return &z;
    return nullptr;
}
inline bool safe(int id) {
    return std::find(std::begin(stops),std::end(stops),id)!=std::end(stops);
}
// A chain has a unique shortest path. Split only the entry edge at the projection.
inline std::optional<Plan> plan(Point here,int dest) {
    if(dest!=gate&&dest!=river)return {};
    int edge=-1;
    double best=1e9;
    Point join{};
    for(int i=0;i<gate;i++){
        auto a=road[i],b=road[i+1];
        double x=b.x-a.x,y=b.y-a.y;
        double t=std::clamp(((here.x-a.x)*x+(here.y-a.y)*y)/(x*x+y*y),0.,1.);
        auto q=lerp(a,b,t);
        double radius=i<7?690:(i>=gate-2?480:320);
        if(i==8||i==9)radius=170;
        double d=distance(here,q);
        if(d<best && d<=radius && std::abs(q.z-here.z)<145) {
            edge=i; join=q; best=d;
        }
    }
    if(edge<0||distance(here,road[dest])<140)return {};
    Plan p;
    p.direction=dest>edge?1:-1;
    p.steps.push_back({here,0,-1});
    auto append=[&](Point q,int node) {
        auto a=p.steps.back();
        double d=distance(q,a.pos);
        if(d>0.01)p.steps.push_back({q,a.minutes+d/speed,node});
        else if(node>=0)p.steps.back().node=node;
    };
    append(join,-1);
    for(int j=p.direction>0?edge+1:edge;;j+=p.direction){
        append(road[j],j);
        if(j==dest)break;
    }
    return p;
}
struct Config {
    int chance=10, avoid=50, force=0;
    double seconds=12;
};
enum class Phase {preview,running,choice,stopPrompt,ready,consumed,cancelled};
enum class Action {none,accept,back,stop};
struct Arrival { Step target; int count,direction; };
struct Session {
    Plan route;
    Config cfg;
    Phase state=Phase::preview;
    double elapsed=0;
    size_t next=1,last=0;
    bool encountered=false;
    int group=0;
    std::mt19937 rng;
    Session(Plan p,Config c,unsigned seed):route(std::move(p)),cfg(c),rng(seed){}
    int roll(int n){return std::uniform_int_distribution<int>(1,n)(rng);}
    void advance(double seconds) {
        if(state!=Phase::running||seconds<=0)return;
        double target=std::min(route.total(),elapsed+route.total()*seconds/cfg.seconds);
        while(next<route.steps.size() && route.steps[next].minutes<=target) {
            auto i=next++;
            auto& s=route.steps[i];
            if(!safe(s.node)||s.minutes<0.1)continue;
            last=i;
            if(!encountered && zone(s.node) && s.minutes>=5 && route.total()-s.minutes>=5 &&
                (cfg.force?cfg.force==s.node:roll(100)<=cfg.chance)){
                elapsed=s.minutes; encountered=true; group=2+roll(3);
                state=Phase::choice; return;
            }
        }
        elapsed=target;
        if(target>=route.total()){
            state=Phase::ready;last=route.steps.size()-1;group=0;
        }
    }
    void act(Action a) {
        if(a==Action::none)return;
        switch(state){
        case Phase::preview:
            if(a==Action::accept)state=Phase::running;
            if(a==Action::back)state=Phase::cancelled;
            break;
        case Phase::running:
            if(a==Action::stop && last)state=Phase::stopPrompt;
            if(a==Action::back)state=Phase::cancelled;
            break;
        case Phase::choice:
            if(a==Action::accept)state=Phase::ready;
            else if(a==Action::back){
                if(roll(100)<=cfg.avoid){group=0;state=Phase::running;}
                else state=Phase::ready;
            }
            break;
        case Phase::stopPrompt:
            if(a==Action::accept){elapsed=route.steps[last].minutes;state=Phase::ready;}
            if(a==Action::back)state=Phase::running;
            break;
        default:break;
        }
    }
    std::optional<Arrival> take(){
        if(state!=Phase::ready)return {};
        state=Phase::consumed;
        return Arrival{route.steps[last],group,route.direction};
    }
};
struct Date {int year,month,day;double hour;};
inline std::optional<double> timeDebt(double observed,double cost){
    if(!std::isfinite(observed)||!std::isfinite(cost)||cost<=0||observed<-.5||observed>cost+1)return {};
    if(observed>=cost-.05)return 0.;
    if(observed>2)return {}; // Outside ordinary unpaused time. Do not overwrite another clock.
    return cost-std::max(0.,observed);
}
inline Date later(Date d,double minutes) {
    constexpr int monthDays[]={31,28,31,30,31,30,31,31,30,31,30,31};
    d.hour+=minutes/60.;
    while(d.hour>=24){
        d.hour-=24;
        if(++d.day>monthDays[d.month]){
            d.day=1;
            if(++d.month==12){d.month=0;d.year++;}
        }
    }
    return d;
}
inline int clockMinute(double minutes) {return int(std::lround(minutes))%1440;}
}
