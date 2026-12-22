#include "detour.hpp"
#include <iostream>
#include <sstream>
#include <chrono>
using namespace rb;
bool coverage(const Network& graph,const char* file){
    std::ifstream in(file);
    std::vector<Trigger> markers,events;
    int type;Trigger t;
    while(in>>type>>t.id>>t.pos.x>>t.pos.y>>t.pos.z)(type?markers:events).push_back(t);
    if(markers.empty())return false;
    int reached=0,vanilla=0,ambush=0;
    for(size_t i=0;i<markers.size();i++){
        auto m=markers[i];
        auto p=graph.route(markers[(i+13)%markers.size()].pos,m.pos);
        if(!p){std::cout<<"No route to "<<std::hex<<m.id<<std::dec<<"\n";continue;}
        reached++;
        bindEvents(*p,events);
        if(!p->generated.empty())ambush++;
        Session s(std::move(*p),{0,0,2,6},4);s.act(Action::accept);s.advance(12);
        if(s.state==Phase::choice){
            if(!s.vanilla||s.group)return false;
            s.act(Action::accept);
            auto a=s.take();if(!a||!a->target.trigger||a->endpoint||a->count)return false;
            vanilla++;
        }
    }
    std::cout<<file<<" routes "<<reached<<"/"<<markers.size()<<", vanilla "<<vanilla<<", bandits "<<ambush<<"\n";
    return reached>int(markers.size()*0.85)&&vanilla>0&&ambush>0;
}
#define CHECK(expr) do {if(!(expr)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#expr<<"\n";return 1;}}while(false)
int main(int argc,char** argv){
    if(argc<2)return 2;
    Network graph;
    auto checkAccess=[](const Network& nav,Point from,Point via,const char* label){
        auto path=nav.route(from,via);
        std::cout<<"access "<<label<<" "<<(path?path->total():-1)<<" min\n";
        return path&&distance(path->steps.back().pos,via)<1;
    };
    auto checkMainland=[&](){
        return checkAccess(graph,road[river],{141332,33717,-13993},"Windhelm docks")&&
               checkAccess(graph,road[river],{200505,-107812,7674},"Dayspring Canyon")&&
               checkAccess(graph,road[river],{-150720,121941,-13948},"Icewater Jetty");
    };
    auto checkIsland=[&](const Network& nav){
        return checkAccess(nav,{26318,53732,2357},{28933,33531,311},"Raven Rock docks");
    };
    if(std::string(argv[1])=="--profile"){
        Catalog db;
        db.dragonborn=0x04000800;
        std::ifstream manifest("build/profile.txt");
        std::string line;
        int skipped=0;
        while(std::getline(manifest,line)){
            auto tab=line.find('\t');
            Plugin src{std::filesystem::u8path(line.substr(tab+1))};
            std::istringstream in(line.substr(0,tab));
            unsigned index;
            while(in>>index)src.slots.push_back(index);
            try{db.add(std::move(src));}catch(...){skipped++;}
        }
        std::cout<<"plugins "<<db.sources.size()<<" failed "<<skipped<<" events "<<db.events.size()<<" meshes "<<db.meshes.size()<<" refs "<<db.refs.size()<<"\n";
        for(unsigned id:{0x162a4u,0x1e614u,0xdb889u,0x72879u,0x4fef2u,0x1628cu,0x1635eu})
            std::cout<<std::hex<<id<<" in "<<db.worldOf(id)<<std::dec<<"\n";
        CHECK(db.events.size()>=136&&db.worldOf(0xdb889)==60&&db.worldOf(0x1e614)==60);
        auto ignored=graph.load(db,60);
        std::cout<<"mainland "<<graph.size()<<" skipped "<<ignored<<"\n";
        for(unsigned ref:{0xe732cu,0xe732du,0xe732eu,0xe7330u,0xe7396u,
                          0x04018fe2u,0x04016fe4u,0x020110b5u,0x02008e42u,0x0200ba4eu})
            CHECK(db.worldOf(ref)==60);
        CHECK(db.worldOf(0x04018fe1)==db.dragonborn&&db.worldOf(0x02013f22)==0x02001db8);
        CHECK(db.worldOf(0xc44ac)==0x37edf&&db.worldOf(0x105f3b)==0x16bb4);
        Network city;
        city.load(db,0x37edf);
        CHECK(checkAccess(city,{-64943,104648,-8426},{-52370,101514,-8608},"Blue Palace"));
        city=Network{};
        city.load(db,0x16bb4);
        CHECK(checkAccess(city,{174292,-92644,11128},{176844,-98187,11140},"Thieves Guild"));
        Network coast;coast.load(db,db.dragonborn);
        bool connected=checkMainland()&&checkIsland(coast);
        CHECK(connected);
        std::vector<Trigger> events;
        for(auto& [id,e]:db.events)if(e.world==60)events.push_back({id,e.pos});
        int total=0;
        for(auto target:std::vector<Point>{{-33978,-89424,-3042},{135001,34101,-12575},{135013,26596,-12396}}){
            auto path=graph.route({19345,-46708,-143},target);CHECK(path);
            bindEvents(*path,events);
            int count=0;
            for(auto& step:path->steps)if(step.trigger)count++;
            std::cout<<"route WETrigger sites "<<count<<"\n";total+=count;
        }
        CHECK(total>0);
        // Replay a Stormcloak inspection on the Windhelm -> Whiterun approach.
        // Ownership and the provisional Imperial faction are game-thread inputs.
        auto inspection=graph.route({135001,34101,-12575},{18942,-7426,-3647});CHECK(inspection);
        bindEvents(*inspection,events);
        for(auto& step:inspection->steps)if(step.site.road)step.site.owner=2;
        Config neutral;neutral.bandits=neutral.vanilla=false;
        neutral.stories.war=neutral.stories.mainland=true;
        neutral.stories.side=civilWarSide({},{},true,false,1);
        neutral.stories.rates[numberOf(Tale::checkpoint)]=100;
        neutral.stories.allow[numberOf(Tale::checkpoint)]=true;
        Session inspect(*inspection,neutral,7);inspect.act(Action::accept);inspect.advance(30);
        CHECK(inspect.tales.active==Tale::checkpoint&&std::string(inspect.card().first.label)=="declareNeutral");
        auto& stop=inspect.route.steps[inspect.last];
        inspect.act(Action::accept);inspect.advance(10);
        CHECK(inspect.work.ending&&inspect.work.minutes==20);
        inspect.act(Action::accept);inspect.advance(30);
        auto passed=inspect.take();CHECK(passed&&passed->endpoint&&passed->count==0);
        std::cout<<"PASS Windhelm -> Whiterun at "<<stop.minutes<<" min node "<<stop.node
                 <<": neutral +20 min, 0 soldiers, reached destination\n";

        auto sample=graph.route({19345,-46708,-143},{-66471,103993,-8497});CHECK(sample);
        size_t whiterun=0,plants=0;
        for(const auto& step:sample->steps){
            if(!step.halt||step.trigger||step.minutes<5||sample->total()-step.minutes<5)continue;
            if(nearWhiterun(step.pos)&&sample->battleSite(step.node))++whiterun;
            for(auto point:terrain::nirnroots)if(distance(step.pos,point)<=3800){++plants;break;}
        }
        std::cout<<"Whiterun combat sites "<<whiterun<<", nirnroot stops "<<plants<<" on sample route\n";
        CHECK(plants>0);
        auto local=graph.route({19345,-46708,-143},{18942,-7426,-3647});CHECK(local);
        bindEvents(*local,events);
        Config duel;duel.bandits=false;duel.vanilla=false;
        duel.stories.mainland=duel.stories.nazeemAlive=true;
        duel.stories.allow[numberOf(Tale::nazeem)]=true;duel.stories.chance=100;
        for(auto& step:local->steps)step.site.whiterun=nearWhiterun(step.pos);
        Session trip(*local,duel,7);trip.act(Action::accept);trip.advance(30);
        CHECK(trip.tales.active==Tale::nazeem&&trip.route.steps[trip.last].site.whiterun);
        trip.act(Action::back);trip.act(Action::accept);
        auto fight=trip.take();CHECK(fight&&fight->ledger.meeting==Meeting::nazeem);
        CHECK(distance(fight->spots[0],fight->target.pos)>=670);
        std::cout<<"PASS Riverwood to Whiterun dialogue and duel location\n";
        Config rules;rules.bandits=rules.vanilla=false;rules.stories.start=9;rules.stories.chance=100;
        rules.stories.allow[numberOf(Tale::cart)]=true;
        rules.stories.stock[iron]=1;Session demo(*sample,rules,7);demo.act(Action::accept);demo.advance(30);
        CHECK(demo.state==Phase::scene&&demo.tales.active==Tale::cart);
        demo.act(Action::accept);CHECK(demo.state==Phase::activity);
        demo.advance(8);CHECK(demo.work.ending&&demo.work.fraction()==1);
        demo.advance(3);CHECK(demo.state==Phase::activity);demo.act(Action::accept);demo.advance(30);
        auto arrived=demo.take();CHECK(arrived&&arrived->endpoint&&arrived->ledger.delta[gold]==90&&arrived->ledger.delta[iron]==-1);
        std::cout<<"PASS road eligibility and single cart on installed profile\n";
        int checked=0;
        for(size_t i=1;i+1<sample->steps.size()&&checked<6;++i){
            auto& stop=sample->steps[i];
            if(!stop.halt||stop.minutes<5||sample->total()-stop.minutes<30)continue;
            Session detour(*sample,{},7);detour.last=i;detour.elapsed=stop.minutes;
            ++checked;
            planBridge(detour,graph,[](Plan&){});
            if(!detour.bypass)continue;
            auto& alt=*detour.bypass;CHECK(alt.total()>sample->total());
            CHECK(distance(alt.steps[i].pos,stop.pos)<1&&distance(alt.steps.back().pos,sample->steps.back().pos)<1);
            for(size_t j=1;j<alt.steps.size();j++)CHECK(alt.steps[j].minutes>alt.steps[j-1].minutes);
            std::cout<<"PASS dry bridge route "<<sample->total()<<" -> "<<alt.total()<<" min\n";
            break;
        }
        std::ifstream borders("build/border.points");
        unsigned marker;Point point;
        while(borders>>marker>>point.x>>point.y>>point.z){
            if((marker&0xffffff)!=0x7a7550)continue;
            CHECK(db.worldOf(marker)==60);
            auto route=graph.route({-25168,-67311,836},point);
            CHECK(route);
            std::cout<<"PASS mod border marker from log "<<route->total()<<" min\n";
        }
        std::ifstream custom("build/custom.points");unsigned world;
        CHECK(custom>>world);
        Network mod;mod.load(db,world);
        std::vector<Point> valid;unsigned id;Point pos;
        while(custom>>id>>pos.x>>pos.y>>pos.z)if(db.worldOf(id)==world)valid.push_back(pos);
        int ok=0;
        for(size_t i=0;i<valid.size();i++)if(mod.route(valid[i],valid[(i+7)%valid.size()]))++ok;
        std::cout<<"mod world "<<std::hex<<world<<std::dec<<" "<<ok<<"/"<<valid.size()<<" routes\n";
        CHECK(ok>0);
        if(argc>2)CHECK(coverage(graph,"build/Skyrim.points"));
        return 0;
    }
    auto start=std::chrono::steady_clock::now();
    auto elapsed=[&](){return std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();};
    graph.load(argv[1],60);
    std::cout<<graph.size()<<" mainland triangles in "<<elapsed()<<"s\n";
    CHECK(checkMainland());
    Point cities[]={road[river],road[gate],{-66471,103993,-8497},{174304,-91242,11090},{135001,34101,-12575},{-172538,5623,-3456},{109208,102864,-9013},{-38640,66734,-13244}};
    int generated=0;
    for(int i=0;i<8;i++){
        auto a=cities[i],b=cities[(i+1)%8];
        auto st=elapsed();
        auto path=graph.route(a,b);
        CHECK(path);
        std::cout<<i<<" -> "<<(i+1)%8<<": "<<path->steps.size()<<" steps "<<path->total()<<" min, "<<path->generated.size()<<" zones, "<<elapsed()-st<<"s\n";
        CHECK(distance(path->steps.back().pos,b)<1);
        for(auto& z:path->generated){
            generated++;
            Session s(*path,{0,0,z.node,6},7);
            s.act(Action::accept);s.advance(12);CHECK(s.state==Phase::choice);
            s.act(Action::back);auto ticket=s.take();CHECK(ticket&&ticket->count>=3&&ticket->count<=5&&!ticket->endpoint);
            CHECK(ticket->target.node==z.node);
            for(int j=0;j<5;j++){
                auto p=ticket->spots[j];
                CHECK(distance(p,ticket->target.pos)>=650&&distance(p,ticket->target.pos)<=1700);
                for(int k=0;k<j;k++)CHECK(distance(p,ticket->spots[k])>=160);
            }
            CHECK(!s.take());
        }
        Session s(*path,{0,0,0,6},1);s.act(Action::accept);s.advance(12);
        auto a1=s.take();CHECK(a1&&a1->endpoint&&a1->target.node==-2&&!s.take());
    }
    CHECK(generated>0);
    if(argc>3)CHECK(coverage(graph,"build/Skyrim.points"));
    if(argc>2){
        Network island;island.load(argv[2],0x02000800);
        std::cout<<"Solstheim triangles "<<island.size()<<"\n";
        CHECK(checkIsland(island));
        if(argc>3)CHECK(coverage(island,"build/Dragonborn.points"));
    }
}
