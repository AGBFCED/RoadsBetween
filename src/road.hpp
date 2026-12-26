#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <optional>
#include <random>
#include <vector>
#include <cstdint>
#include <string>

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
#include "stories.hpp"
struct Step { Point pos; double minutes; int node; bool halt=false; bool walkable=false; unsigned trigger=0; Site site{}; };
struct Plan {
    std::vector<Step> steps;
    std::vector<Zone> generated;
    int direction=1;
    // Extra placements at existing stops are for story choices only. They must
    // not increase the frequency of random attacks or consume a warning.
    std::vector<Zone> storyZones;
    const Zone* battleSite(int id)const{
        if(auto z=encounter(id))return z;
        for(auto& z:storyZones)if(z.node==id)return &z;
        return nullptr;
    }
    const Zone* encounter(int id)const {
        for(auto& z:generated)if(z.node==id)return &z;
        if(generated.empty())for(auto& z:zones)if(z.node==id)return &z;
        return nullptr;
    }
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
enum class Threat { bandit,vampire,cultist,wolf,bear,sabre,troll,imperial,stormcloak,caravanGuard,duelist,mercenary,ghost,thalmor,spider,silver,dawn,flame };
constexpr std::array<const char*,9> names{"bandit","vampire","cultist","wolf","bear","sabre","troll","imperials","stormcloaks"};
// Entries after the nine shared pools are story-only. A checkpoint declaration still has two guards.
constexpr int minGroup[]={3,2,2,3,1,1,1,3,3,3,1,3,1,3,1,3,3,1},maxGroup[]={5,3,3,5,1,2,1,5,5,3,1,3,1,3,1,3,3,1};
static_assert(std::size(minGroup)==names.size()+9&&std::size(maxGroup)==std::size(minGroup));
constexpr unsigned trollBase(unsigned level){return level>=22?0x23abb:0x23aba;}
constexpr int typeIndex(Threat t){return static_cast<int>(t);}
constexpr const char* threatName(Threat t){
    if(t>=Threat::caravanGuard){
        constexpr const char* labels[]={"caravanGuard","roadDuel","roadEnemy","roadGhost","roadThalmor","roadSpider","roadSilver","roadDawn","roadFlame"};
        return labels[typeIndex(t)-typeIndex(Threat::caravanGuard)];
    }
    return names[typeIndex(t)];
}
constexpr bool soldiers(Threat t){return t==Threat::imperial||t==Threat::stormcloak;}
constexpr int raidBounty(Threat t){return t==Threat::caravanGuard?40:0;}
constexpr unsigned enemyFaction(Threat t){
    return soldiers(t)?0x74a4f:t>=Threat::caravanGuard?0x1dd0f:0;
}
constexpr bool validGroup(Threat t,Battle battle,int count){
    if(battle==Battle::checkpoint)return soldiers(t)&&count==2;
    int i=typeIndex(t);
    return count>=minGroup[i]&&count<=maxGroup[i];
}
constexpr Threat armyFor(int owner){return owner==1?Threat::imperial:Threat::stormcloak;}
constexpr int armySide(Threat t){return t==Threat::imperial?1:t==Threat::stormcloak?2:0;}
constexpr bool soldierBattleAllowed(Battle battle,int side,int owner,int localOwner){
    if(owner!=1&&owner!=2)return false;
    if(battle!=Battle::ordinary&&localOwner!=owner)return false;
    // Helping a prisoner is an explicit, independent reason to fight.
    return battle==Battle::pursuit||battle==Battle::exposed||enemies(side,owner);
}
inline bool patrolAllowed(Threat t,const JourneyRules& rules){
    return !soldiers(t)||(rules.mainland&&enemies(rules.side,armySide(t)));
}
inline int evasion(float sneak){
    return std::isfinite(sneak)?int(std::lround(std::clamp(sneak,0.f,95.f))):0;
}
// Player and story requirements for recurring road encounters, not the
// one-time town introduction. Unknown quest/global data stays locked.
struct RoadStory {
    bool enabled=false;
    int voiceStage=-1,miraakStage=-1,level=0;
    bool island=false,hunter=false,harkonAlive=false;
    double today=-1,nextSpecial=-1;
    int cultistChance=0;
    bool cultists()const{
        return enabled&&voiceStage>=160&&miraakStage>=0&&miraakStage<550&&
            (level>=25||island)&&cultistChance>0;
    }
    bool vampires()const{
        return enabled&&hunter&&harkonAlive&&nextSpecial>=0&&today>nextSpecial;
    }
};
struct Config {
    int chance=10, avoid=50, force=0;
    double seconds=12;
    int vanillaChance=25;
    bool vanilla=true,bandits=true;
    std::array<bool,names.size()> allowed{true};
    int sneak=0;
    JourneyRules stories;
    int maxEncounters=3,gapMinutes=15;
    int cultistChance=100;
    std::array<int,names.size()> rates=inheritedRates<names.size()>();
    void filterStory(const RoadStory& story){
        allowed[typeIndex(Threat::cultist)]&=story.cultists();
        allowed[typeIndex(Threat::vampire)]&=story.vampires();
        cultistChance=story.cultistChance;
    }
};
// Change playback only. The clock, stops and encounter checks use route minutes.
inline double animationSeconds(double minutes,int maximum,int minimumTenths){
    double cap=std::clamp(maximum,6,30);
    return std::clamp(minutes*cap/240.,std::clamp(minimumTenths,10,50)/10.,cap);
}
struct Trigger {unsigned id;Point pos;};
inline void bindEvents(Plan& p,const std::vector<Trigger>& triggers){
    for(auto& t:triggers){
        size_t best=0;
        double score=1750.;
        for(size_t i=1;i+1<p.steps.size();i++){
            auto& s=p.steps[i];
            if(!(s.walkable||safe(s.node))||s.trigger||s.minutes<6||p.total()-s.minutes<6)continue;
            double d=distance(s.pos,t.pos);
            if(d<score&&std::abs(s.pos.z-t.pos.z)<700){score=d;best=i;}
        }
        if(best){
            auto& step=p.steps[best];
            step.trigger=t.id;step.halt=true;
        }
    }
}
enum class Phase {preview,running,choice,scene,stopPrompt,ready,consumed,cancelled,activity};
enum class Action {none,accept,back,stop};
#include "activity.hpp"
// The sample only exists in a map-only simulation. No synthetic position is
// ever used as a world landing or spawn point.
inline void prepareSample(Plan& route,JourneyRules& r){
    r.stock.fill(20);r.stock[gold]=3000;r.facts.skill.fill(50);
    auto mark=[&](double at){
        auto it=std::lower_bound(route.steps.begin(),route.steps.end(),at,
            [](const Step& s,double time){return s.minutes<time;});
        if(it->minutes!=at)it=route.steps.insert(it,Step{route.at(at),at,-3});
        it->halt=true;it->trigger=0;
        return size_t(it-route.steps.begin());
    };
    auto first=mark(route.total()/3.);
    auto second=mark(route.total()*2./3.);
    for(size_t i=1;i<first;i++)route.steps[i].trigger=0;
    auto& s=route.steps[first];s.site.owner=1;s.site.camp=true;s.site.crimeFaction=0x267ea;s.site.district=8;s.site.bounty=150;
    route.steps[second].site.shelter=true;
    route.steps[second].walkable=true;
    route.steps[second].site.fork=true;
    if(!route.encounter(s.node))route.generated.push_back(Zone{s.node});
}
struct Arrival {
    Step target; int count,direction;
    bool endpoint=false;
    Point previous{},spots[5]{};
    Threat threat=Threat::bandit;
    Ledger ledger;
};
struct Session {
    Plan route;
    Config cfg;
    Phase state=Phase::preview;
    double elapsed=0;
    size_t next=1,last=0;
    int encountersSeen=0;
    double nextEligible=0,followAfter=0;
    bool showcase=false;
    int followCount=0;
    int encounterLimit()const{return cfg.maxEncounters?std::max(0,cfg.maxEncounters+tales.allowance):0;}
    double clockElapsed()const{
        double value=elapsed+tales.extra(elapsed);
        if(state==Phase::activity&&!work.ending&&tales.active!=Tale::caravan&&
          !(tales.active==Tale::flood&&work.choice==Action::stop)&&
          !(tales.active==Tale::rockfall&&work.choice==Action::back))
            value+=work.minutes*work.fraction();
        return value;
    }
    bool vanilla=false;
    int group=0;
    Threat threat=Threat::bandit;
    std::mt19937 rng;
    Session(Plan p,Config c,unsigned seed):route(std::move(p)),cfg(c),rng(seed){showcase=cfg.stories.sample!=0;tales.ledger.memory=cfg.stories.memory;
        tales.ledger.journal=cfg.stories.memoryAtStart;}
    int roll(int n){return std::uniform_int_distribution<int>(1,n)(rng);}
    double dayAt(double at)const{return cfg.stories.facts.day+(at+tales.extra(at))/1440.;}
    bool cooled(int id,double at)const{return ready(id,cfg.stories.tuning,cfg.stories.memoryAtStart,dayAt(at));}
    // An explicit chance rolls once per eligible site. If several pass,
    // pick one uniformly. Only the remaining types share the default chance.
    template<size_t N,class Eligible>
    int pickEncounter(const std::array<int,N>& rates,int first,int shared,Eligible eligible){
        std::array<int,N> hits{},pool{};int passed=0,available=0;
        for(int i=first;i<int(N);++i){
            int rate=rates[i];
            if(rate==0||(rate<0&&!shared)||!eligible(i))continue;
            if(rate<0)pool[available++]=i;
            else if(roll(100)<=rate)hits[passed++]=i;
        }
        if(passed)return hits[passed==1?0:roll(passed)-1];
        if(!available||roll(100)>shared)return -1;
        if constexpr(N==taleNames.size()||N==names.size()){
            const auto& r=cfg.stories;
            int total=0;
            for(int i=0;i<available;i++){
                if constexpr(N==taleNames.size())total+=weight(pool[i],r.tuning,r.memoryAtStart,r.facts.day);
                else{
                    int id=firstAttack+pool[i];
                    int w=800>>r.tuning.grades[id];
                    if(r.tuning.recent&&r.memoryAtStart.last[id]>0&&r.facts.day-r.memoryAtStart.last[id]<7)w/=2;
                    total+=w;
                }
                hits[i]=total;
            }
            if(!total)return -1;
            if(available==1&&total>=800)return pool[0];
            int draw=roll(available==1?800:total);
            for(int i=0;i<available;i++)if(draw<=hits[i])return pool[i];
            return -1;
        }
        return pool[available==1?0:roll(available)-1];
    }
    #include "choices.hpp"
    bool chooseThreat(){
        int index=cfg.force==1?0:pickEncounter(cfg.rates,0,cfg.force?100:cfg.chance,[&](int i){
            return (cfg.force||cooled(firstAttack+i,route.steps[last].minutes))&&cfg.allowed[i]&&patrolAllowed(Threat(i),cfg.stories)&&(i!=typeIndex(Threat::cultist)||cfg.cultistChance>=100||roll(100)<=cfg.cultistChance);
        });
        if(index<0)return false;
        if(!cfg.force&&tales.shortcutFrom>=0&&roll(2)==1)return false;
        if(!cfg.force&&index==0&&route.steps[last].minutes<=tales.companyUntil&&roll(100)<=75)return false;
        threat=Threat(index);
        group=minGroup[index]+roll(1+maxGroup[index]-minGroup[index])-1;
        return true;
    }
    void prompt(double minutes,bool isVanilla){
        elapsed=minutes;
        vanilla=isVanilla;
        ++encountersSeen;
        followAfter=minutes+std::min(18.,(route.total()-minutes)*.42);
        nextEligible=minutes+cfg.gapMinutes;
        cfg.force=0;  // A test encounter never forces the rest of the journey.
        state=Phase::choice;
    }
    void advance(double seconds) {
        if(!std::isfinite(seconds)||seconds<=0)return;
        if(state==Phase::activity){advanceWork(seconds);return;}
        if(state!=Phase::running)return;
        double advanceBy=route.total()*seconds*tales.speed()/cfg.seconds;
        if(elapsed<tales.companyUntil)advanceBy-=.25*std::min(advanceBy/1.25,tales.companyUntil-elapsed);
        double target=std::min(route.total(),elapsed+advanceBy);
        if(route.total()-target<1e-8)target=route.total();
        while(next<route.steps.size() && route.steps[next].minutes<=target) {
            auto i=next++;
            auto& s=route.steps[i];
            if(tales.escort&&i==tales.revealAt){
                last=i;elapsed=s.minutes;s.halt=true;tales.escort=false;
                tales.active=Tale::pilgrim;tales.beat=Beat::reveal;state=Phase::scene;return;
            }
            if((!s.halt&&!safe(s.node))||s.minutes<0.1)continue;
            last=i;
            if(!s.trigger&&i+1<route.steps.size()&&s.minutes>=followAfter&&offerLink(i,false))return;
            if(encountersSeen>=encounterLimit()||s.minutes<nextEligible)continue;
            if(cfg.stories.sample){
                if(s.minutes>=route.total()/3.&&offer())return;
                continue;
            }
            if(s.trigger&&(cfg.force==2||(!cfg.force&&cfg.vanilla&&cooled(vanillaEvent,s.minutes)&&roll(100)<=cfg.vanillaChance))){
                tales.ledger.journal.last[vanillaEvent]=float(dayAt(s.minutes));
                prompt(s.minutes,true);return;
            }
            if(offer())return;
            if(tales.warning&&route.encounter(s.node)&&!cfg.force){tales.warning=false;continue;}
            if((cfg.bandits||cfg.force==1)&&route.encounter(s.node)&&s.minutes>=5&&route.total()-s.minutes>=5&&
               (!cfg.force||cfg.force==1||cfg.force==s.node)){
                int risk=tales.nextRisk;tales.nextRisk=0;
                if(!chooseThreat()&&(risk<=0||!chooseThreat()))continue;
                if(risk<0&&roll(2)==1)continue;
                tales.ledger.journal.last[firstAttack+typeIndex(threat)]=float(dayAt(s.minutes));
                prompt(s.minutes,false);return;
            }
        }
        elapsed=target;
        if(target>=route.total()){
            // Drain pending stories before consuming the endpoint, even on roads without a halt.
            if(offerLink(route.steps.size()-1,true))return;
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
            if(a==Action::stop && last&&last+1<route.steps.size())state=Phase::stopPrompt;
            if(a==Action::back)state=Phase::cancelled;
            break;
        case Phase::scene:selectOption(a);break;
        case Phase::activity:
            if(work.ending&&a==Action::accept){
                state=work.after;
                if(state==Phase::scene&&tales.beat==Beat::receipt)resolve(Action::accept);
                work={};
            }
            break;
        case Phase::choice:
            if(a==Action::accept)state=Phase::ready;
            else if(a==Action::back){
                if(roll(100)<=cfg.avoid){group=0;vanilla=false;threat=Threat::bandit;state=Phase::running;}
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
        Arrival ticket{route.steps[last],group,route.direction,last+1==route.steps.size(),route.steps[last-1].pos};
        ticket.threat=threat;
        ticket.target.minutes+=tales.extra(ticket.target.minutes);
        ticket.ledger=tales.ledger;
        auto& book=ticket.ledger;
        book.count=encountersSeen+followCount;
        book.delay=int(std::lround(ticket.target.minutes-route.steps[last].minutes));
        if(ticket.endpoint&&book.journal.has(Parcel)){
            book.delivered=true;book.journal.drop(Parcel|Contraband);
        }
        if(book.journal.has(Family)&&cfg.stories.facts.city&&ticket.endpoint)book.journal.add(KinReady);
        if(threat==Threat::caravanGuard&&group)book.journal.add(Revenge);
        if(!vanilla)ticket.target.trigger=0;
        if(group||ticket.ledger.meeting==Meeting::nazeem||ticket.ledger.meeting==Meeting::hunter||ticket.ledger.meeting==Meeting::deer){
            auto z=route.battleSite(ticket.target.node);
            if(!z)return {};
            std::copy_n(route.direction>0?z->north:z->south,5,ticket.spots);
        }
        return ticket;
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
