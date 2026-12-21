#pragma once
#include "network.hpp"
#include "terrain.hpp"
namespace rb {
// Route via another surveyed bridge. Both legs must avoid the flooded area.
template<class Tag>
inline void planBridge(Session& s,const Network& net,Tag tag){
    if(s.bypass)return;
    auto from=s.route.steps[s.last].pos,to=s.route.steps.back().pos;
    if(s.tales.active==Tale::rockfall){
        auto rock=s.route.at(std::min(s.elapsed+15.,s.route.total()-5));
        if(distance(from,rock)<=900||distance(rock,to)<=900)return;
        auto tail=net.route(from,to,rock);
        if(!tail||s.elapsed+tail->total()<=s.route.total()+1||s.elapsed+tail->total()>3*1440)return;
        for(size_t i=1;i<tail->steps.size();++i){
            auto a=tail->steps[i-1].pos,b=tail->steps[i].pos;
            int samples=1+int(distance(a,b)/180);
            for(int k=0;k<=samples;k++)if(distance(lerp(a,b,double(k)/samples),rock)<500)return;
        }
        tag(*tail);
        Plan candidate=s.route;candidate.steps.resize(s.last+1);
        for(size_t j=1;j<tail->steps.size();j++){
            auto step=tail->steps[j];step.minutes+=s.elapsed;candidate.steps.push_back(step);
        }
        candidate.generated=std::move(tail->generated);candidate.storyZones=std::move(tail->storyZones);
        s.bypass=std::move(candidate);return;
    }
    auto avoid=s.route.steps[s.last].site.crossing.value_or(s.route.at(std::min(s.elapsed+5.,s.route.total())));
    if(distance(from,avoid)<900)return;
    std::vector<Point> options;
    for(auto q:terrain::bridges)if(distance(q,from)>3800&&distance(q,from)<25000&&distance(q,avoid)>3000)
        options.push_back(q);
    std::sort(options.begin(),options.end(),[&](Point a,Point b){return distance(from,a)+distance(a,to)<distance(from,b)+distance(b,to);});
    for(size_t i=0;i<std::min<size_t>(2,options.size());i++){
        auto bridge=net.crossingNear(options[i]);
        if(!bridge)continue;
        auto a=net.route(from,*bridge,avoid);
        if(!a)continue;
        auto b=net.route(*bridge,to,avoid);
        if(!b||a->total()+b->total()+s.elapsed<=s.route.total()+1||a->total()+b->total()+s.elapsed>3*1440)continue;
        Plan tail=std::move(*a);
        tail.steps.back().node=-1;
        double offset=tail.total();
        for(size_t k=1;k<b->steps.size();k++){
            auto step=b->steps[k];step.minutes+=offset;tail.steps.push_back(step);
        }
        tail.generated.insert(tail.generated.end(),b->generated.begin(),b->generated.end());
        tail.storyZones.insert(tail.storyZones.end(),b->storyZones.begin(),b->storyZones.end());
        tag(tail);
        if(s.tales.escort&&!std::any_of(tail.steps.begin(),tail.steps.end(),[](auto& step){
            return !step.trigger&&step.walkable&&step.minutes>=6;
        }))continue;
        Plan candidate=s.route;candidate.steps.resize(s.last+1);
        for(size_t j=1;j<tail.steps.size();j++){
            auto step=tail.steps[j];step.minutes+=s.elapsed;candidate.steps.push_back(step);
        }
        candidate.generated=std::move(tail.generated);
        candidate.storyZones=std::move(tail.storyZones);
        s.bypass=std::move(candidate);return;
    }
}
}
