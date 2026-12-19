#include "road.hpp"
#include <cstdio>
#include <cstdlib>
#include <set>
using namespace rb;
#define CHECK(expr) do {if(!(expr)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#expr);std::exit(1);}}while(false)
bool eq(double a,double b){return std::abs(a-b)<1e-6;}
Plan fixture(){
    Plan p;
    p.steps={{road[river],0,river},{road[17],60,17},{road[36],110,36},{road[gate],150,gate}};
    return p;
}
Session begin(Config c,unsigned seed=23) {
    Session s(fixture(),c,seed);
    CHECK(s.state==Phase::preview && !s.take());
    s.act(Action::accept);return s;
}
Arrival finish(Session& s) {
    auto r=s.take();
    CHECK(r.has_value());
    s.act(Action::accept);s.advance(120);CHECK(!s.take());
    return *r;
}
int main(){
    double base=15*60+10;
    auto normal=begin({0,50,0,12});
    normal.advance(20);
    auto n=finish(normal);
    CHECK(n.count==0 && clockMinute(base+n.target.minutes)==17*60+40);
    for(int avoid:{0,100}){
        for(auto choice:{Action::accept,Action::back}){
            auto s=begin({100,avoid,17,6});
            s.advance(50);
            CHECK(s.state==Phase::choice&&s.elapsed==60);
            CHECK(distance(s.route.at(s.elapsed),road[17])<.01);
            s.advance(900);CHECK(s.elapsed==60);
            s.act(choice);s.act(Action::accept);
            if(avoid==100 && choice==Action::back){
                CHECK(!s.take());s.advance(8);
                auto r=finish(s);CHECK(!r.count&&r.target.minutes==150);
            }else{
                auto r=finish(s);CHECK(r.count>=3&&r.count<=5&&r.target.node==17);
                CHECK(clockMinute(base+r.target.minutes)==16*60+10);
                CHECK(clockMinute(base+r.target.minutes+15+90)==17*60+55);
            }
        }
    }
    auto stop=begin({0,0,0,10});
    stop.advance(1);stop.act(Action::stop);CHECK(stop.state==Phase::running);
    stop.advance(4);stop.act(Action::stop);CHECK(stop.state==Phase::stopPrompt);
    stop.act(Action::back);stop.advance(.1);stop.act(Action::stop);stop.act(Action::accept);
    CHECK(finish(stop).target.minutes==60);
    Session cancel(fixture(),{},1);cancel.act(Action::back);cancel.advance(60);CHECK(!cancel.take());
    auto midnight=later({201,11,31,23.5},90);
    CHECK(midnight.day==1&&midnight.month==0&&midnight.year==202&&midnight.hour==1);
    CHECK(later({201,1,28,23.5},90).month==2);
    CHECK(clockMinute(23*60+30+90)==60);
    CHECK(*timeDebt(0,150)==150&&*timeDebt(.5,60)==59.5);
    CHECK(*timeDebt(150,150)==0&&!timeDebt(70,150)&&!timeDebt(-3,150)&&!timeDebt(200,150));
    CHECK(!plan({0,0,0},gate)&&!plan(road[river],river)&&!plan(road[river],24));
    CHECK(!plan({road[17].x,road[17].y,road[17].z+300},gate));
    auto fwd=*plan(road[river],gate),rev=*plan(road[gate],river);
    CHECK(eq(fwd.total(),rev.total())&&fwd.direction==1&&rev.direction==-1);
    CHECK(eq(plan(road[0],river)->total()+fwd.total(),plan(road[0],gate)->total()));
    for(auto& z:zones){
        auto i=z.node;
        auto rest=*plan(road[i],gate);
        auto back=*plan(road[i],river);
        CHECK(eq(rest.total()+back.total(),fwd.total()));
        for(int dest:{gate,river}){
            Session fresh(*plan(road[i],dest),{100,0,i,12},1);
            fresh.act(Action::accept);fresh.advance(20);CHECK(finish(fresh).count==0);
        }
    }
    std::set<int> groups;
    int hits=0;
    for(unsigned seed=1;seed<=10000;seed++){
        int expected=-1,node=-1;
        for(int hz:{0,30,60,144}){
            Session s(fwd,{10,50,0,hz==60?6.:18.},seed);
            s.act(Action::accept);
            while(s.state==Phase::running)s.advance(hz?1./hz:60.);
            if(s.state==Phase::choice)s.act(Action::accept);
            auto a=finish(s);
            if(!hz){
                expected=a.count;node=a.target.node;
                if(expected){groups.insert(expected);hits++;}
            }
            CHECK(a.count==expected&&a.target.node==node);
        }
    }
    CHECK((groups==std::set<int>{3,4,5}));CHECK(hits>1700&&hits<2100);
    std::printf("PASS 15:10 -> 17:40 | stop 16:10 | resume 17:55 | midnight 01:00\n");
    std::printf("PASS 10000 seeds x 4 cadences: %d encounters, groups 3/4/5. Road: %.2f minutes\n",hits,fwd.total());
}
