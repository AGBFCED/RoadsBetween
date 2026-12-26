#include "road.hpp"
#include "passages.hpp"
#include "projection.hpp"
#include "style.hpp"
#include "prompts.hpp"
#include "illustrations.hpp"
#include "mounted.hpp"
#include "runtime.hpp"
#include "combat.hpp"
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <memory>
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
    if(!r)std::fprintf(stderr,"no arrival state=%d story=%d link=%d minute=%.2f\n",int(s.state),numberOf(s.tales.active),int(s.tales.link),s.elapsed);
    CHECK(r.has_value());
    s.act(Action::accept);s.advance(120);CHECK(!s.take());
    return *r;
}
Session scene(Tale kind){
    Config c;c.bandits=c.vanilla=false;c.stories.sample=numberOf(kind);c.stories.stock.fill(20);
    auto s=begin(c);
    s.route.steps[1].site.camp=true;s.route.steps[1].site.crimeFaction=0x267ea;
    s.advance(20);
    CHECK(s.state==Phase::scene&&s.tales.active==kind&&s.encountersSeen==1);
    return s;
}
std::set<std::string> timedChoices;
void choose(Session& s,Action a){
    s.act(a);
    if(s.state!=Phase::activity)return;
    timedChoices.insert(s.work.label);
    auto delay=s.tales.delay;auto delta=s.tales.ledger.delta;
    auto minutes=s.work.minutes;
    CHECK(minutes>0&&s.work.fraction()==0&&!s.take());
    double before=s.elapsed,end=s.work.eta;
    auto first=s.work.line();
    s.advance(s.work.duration*.6);
    s.act(Action::accept);s.act(Action::back);s.act(Action::stop);
    CHECK(s.work.line()!=first&&s.state==Phase::activity&&eq(s.work.fraction(),.6));
    CHECK(s.tales.delay==delay&&delta==s.tales.ledger.delta&&before==s.elapsed&&!s.take());
    s.advance(s.work.duration);
    CHECK(s.state==Phase::activity&&s.work.fraction()==1&&s.work.ending&&s.work.line().size()&&!s.take());
    CHECK(eq(s.tales.arrival(s.route.total()),end));
    auto settled=s.tales.ledger.delta;
    s.advance(999);s.act(Action::stop);s.act(Action::back);
    CHECK(s.work.ending&&s.state==Phase::activity);
    s.act(Action::accept);CHECK(s.state!=Phase::activity&&settled==s.tales.ledger.delta&&before==s.elapsed);
}
void storiesTest(){
    for(int id=1;id<=numberOf(Tale::nirnroot);++id){
        for(auto action:{Action::accept,Action::stop,Action::back})for(bool secret:{false,true}){
            auto s=scene(Tale(id));s.tales.secret=secret;
            auto card=s.card();CHECK(card.title&&card.body&&card.first.label);
            choose(s,action);
            for(int i=0;i<10&&s.state!=Phase::ready;i++){
                if(s.state==Phase::scene){
                    CHECK(s.card().body&&s.card().first.available);
                    choose(s,Action::accept);
                }else{CHECK(s.state==Phase::running);s.advance(120);}
            }
            CHECK(s.encountersSeen==1&&s.state==Phase::ready);
            auto a=finish(s);
            CHECK(a.ledger.fits(s.cfg.stories.stock)&&a.target.minutes>=60&&!a.target.trigger);
        }
        Config c;c.stories.sample=id;c.bandits=c.vanilla=false;
        Plan shortPath;shortPath.steps={{road[4],0,-1},{road[5],1,-2}};
        prepareSample(shortPath,c.stories);
        Session demo(std::move(shortPath),c,42);
        demo.act(Action::accept);demo.advance(20);
        CHECK(demo.state==Phase::scene&&demo.tales.active==Tale(id)&&demo.card().body);
    }
    {
        auto s=scene(Tale::cart);
        s.cfg.stories.stock[iron]=0;
        CHECK(s.card().second.label&&s.card().first.minutes==60&&s.card().first.amount==22);
        choose(s,Action::accept);s.advance(20);
        auto a=finish(s);CHECK(a.target.minutes==210&&a.ledger.delta[iron]==0&&a.ledger.delta[gold]==22);
        s=scene(Tale::cart);s.cfg.stories.stock[iron]=1;
        CHECK(s.card().second.label&&s.card().first.minutes==30&&s.card().first.amount==90);
        choose(s,Action::accept);s.advance(20);
        a=finish(s);CHECK(a.target.minutes==180&&a.ledger.delta[iron]==-1&&a.ledger.delta[gold]==90);
        CHECK(!a.ledger.fits(Bag{}));
        auto cancel=scene(Tale::cart);choose(cancel,Action::accept);choose(cancel,Action::accept);
        choose(cancel,Action::back);CHECK(cancel.state==Phase::cancelled&&!cancel.take());
    }
    {
        auto s=scene(Tale::stranger);s.tales.secret=true;s.cfg.avoid=100;
        choose(s,Action::stop);CHECK(s.tales.beat==Beat::trap);choose(s,Action::accept);
        auto a=finish(s);CHECK(a.count>=3&&a.count<=5&&a.target.minutes==70);
        s=scene(Tale::stranger);s.tales.secret=false;choose(s,Action::accept);choose(s,Action::accept);
        CHECK(s.tales.warning&&s.tales.ledger.charity&&s.tales.ledger.delta[healing]==-1);
        s.cfg.bandits=true;s.cfg.chance=100;choose(s,Action::accept);s.advance(30);
        CHECK(finish(s).endpoint&&!s.tales.warning);
        s=scene(Tale::tracks);s.tales.secret=true;choose(s,Action::accept);
        a=finish(s);CHECK(a.threat==Threat::wolf&&a.count==3);
        s=scene(Tale::tracks);s.tales.secret=false;choose(s,Action::accept);
        CHECK(finish(s).ledger.meeting==Meeting::deer);
        s=scene(Tale::snow);choose(s,Action::accept);choose(s,Action::accept);
        choose(s,Action::accept);CHECK(s.tales.ledger.delta[torch]==1&&s.tales.ledger.delta[gold]==-10);
        s=scene(Tale::snow);choose(s,Action::accept);choose(s,Action::accept);choose(s,Action::stop);
        CHECK(finish(s).ledger.meeting==Meeting::hunter);
    }
    {
        auto s=scene(Tale::flood);
        CHECK(!s.card().second.label);choose(s,Action::stop);CHECK(s.tales.beat==Beat::opening);
        s.bypass=s.route;s.bypass->steps.back().minutes+=30;
        CHECK(s.card().second.minutes==30);choose(s,Action::stop);
        CHECK(s.tales.revision==1&&s.route.total()==180&&!s.bypass);
        choose(s,Action::accept);s.advance(20);CHECK(finish(s).target.minutes==180);
        s=scene(Tale::ash);s.tales.restAt=2;choose(s,Action::stop);
        CHECK(s.route.steps[2].halt&&s.tales.delay==15);
        s=scene(Tale::pilgrim);s.cfg.maxEncounters=1;
        choose(s,Action::accept);choose(s,Action::accept);s.advance(20);
        CHECK(s.tales.beat==Beat::reveal&&s.encountersSeen==1&&s.tales.ledger.delta[gold]==0);
        choose(s,Action::accept);choose(s,Action::accept);s.advance(20);
        CHECK(s.tales.allowance==-1&&finish(s).ledger.delta[gold]==0);
        s=scene(Tale::herbs);s.cfg.stories.alchemy=45;choose(s,Action::accept);
        CHECK(s.tales.ledger.delta[pod]==2&&s.tales.ledger.delta[flower]==2);
        s=scene(Tale::caravan);choose(s,Action::stop);
        CHECK(s.tales.extra(60)==0&&s.tales.extra(85)==6.5&&s.tales.extra(110)==13);
        s=scene(Tale::caravan);s.route.steps[1].site.merchant=17;choose(s,Action::accept);
        CHECK(finish(s).ledger.actor==17);
        s=scene(Tale::dragon);s.route.steps[1].site.dragon=123;choose(s,Action::back);
        CHECK(finish(s).ledger.actor==123);
    }
    {
        auto s=scene(Tale::prisoner);
        auto& r=s.cfg.stories;r.chance=100;r.war=true;r.side=2;r.escapeRisk=r.checkRisk=0;r.speech=45;r.allow[numberOf(Tale::checkpoint)]=true;
        auto& site=s.route.steps[2].site;site.owner=2;site.road=true;site.guard=42;
        choose(s,Action::accept);choose(s,Action::accept);s.advance(30);
        CHECK(s.tales.active==Tale::checkpoint&&s.speechOdds()==50&&s.encountersSeen==2);
        choose(s,Action::accept);CHECK(s.tales.beat==Beat::interview);
        choose(s,Action::stop);auto a=finish(s);
        CHECK(a.ledger.actor==42&&a.ledger.changed&&!a.ledger.memory);
    }
    {
        Tales t;Site site;JourneyRules r;r.allow.fill(true);
        auto eligible=[&](Tale kind,int hour){r.start=hour;return t.eligible(kind,r,site,true,0,50);};
        for(int i=1;i<=numberOf(Tale::nirnroot);i++)CHECK(!eligible(Tale(i),7));
        r.mainland=r.maiqAlive=r.nazeemAlive=site.rootBank=site.whiterun=true;
        r.war=r.storm=r.rain=r.clear=r.ash=true;
        site.road=site.forest=site.marsh=site.pass=site.army=site.isolated=site.grave=site.river=true;
        site.owner=1;site.dragon=23;site.merchant=12;
        for(int i=1;i<=numberOf(Tale::nirnroot);i++){
            auto kind=Tale(i);int h=kind==Tale::herbs?23:kind==Tale::pilgrim?18:7;
            CHECK(eligible(kind,h));r.allow[i]=false;CHECK(!eligible(kind,h));
            r.allow[i]=true;t.seen[i]=true;CHECK(!eligible(kind,h));t.seen[i]=false;
        }
        CHECK(!eligible(Tale::herbs,12)&&!eligible(Tale::cart,23)&&!eligible(Tale::tracks,9));
        Config c;c.stories=r;c.stories.start=11;c.stories.chance=100;c.stories.ash=false;
        c.chance=0;c.stories.allow.fill(false);c.stories.allow[numberOf(Tale::cart)]=true;
        auto s=begin(c);s.route.steps[1].site.road=s.route.steps[2].site.road=true;
        s.advance(30);CHECK(s.state==Phase::scene);choose(s,Action::back);s.advance(30);
        CHECK(finish(s).endpoint&&s.encountersSeen==1);
        c.maxEncounters=0;s=begin(c);s.route.steps[1].site=site;s.advance(30);CHECK(finish(s).endpoint);
        c.maxEncounters=3;c.vanillaChance=100;s=begin(c);s.route.steps[1].trigger=12345;
        s.route.steps[1].site=site;s.advance(30);CHECK(s.state==Phase::choice&&s.vanilla);
    }
    {
        auto s=scene(Tale::stranger);s.tales.secret=false;
        choose(s,Action::accept);choose(s,Action::stop);
        CHECK(s.tales.warning&&s.tales.delay==25&&!s.tales.ledger.charity&&s.tales.ledger.delta[healing]==0);
        s=scene(Tale::snow);choose(s,Action::accept);choose(s,Action::stop);
        CHECK(s.tales.warning&&s.tales.delay==10);
        s=scene(Tale::checkpoint);s.route.steps[1].site.bounty=100;s.route.steps[1].site.owner=1;s.cfg.stories.side=1;
        choose(s,Action::accept);choose(s,Action::accept);
        CHECK(s.tales.delay==45&&s.state==Phase::running);
        CHECK(timedChoices.size()==27);
    }
    for(int owner:{1,2}){
        auto army=armyFor(owner);
        CHECK(validGroup(army,Battle::checkpoint,2)&&!validGroup(army,Battle::ordinary,2));
        for(int side:{0,1,2}){
            Config cfg;cfg.allowed.fill(false);cfg.allowed[typeIndex(army)]=true;cfg.chance=100;
            cfg.stories.side=side;
            auto s=begin(cfg);CHECK(!s.chooseThreat());
            s.cfg.stories.mainland=true;
            CHECK(s.chooseThreat()==enemies(side,owner));
        }
        auto s=scene(Tale::prisoner);
        s.route.steps[1].site.owner=owner;s.cfg.stories.escapeRisk=100;
        CHECK(s.card().first.success==0);
        choose(s,Action::accept);auto a=finish(s);
        CHECK(a.ledger.battle==Battle::pursuit&&a.ledger.changed&&!a.ledger.memory);
        CHECK(a.threat==army&&validGroup(army,a.ledger.battle,a.count)&&a.target.minutes==70);
        s=scene(Tale::prisoner);s.route.steps[1].site.owner=owner;s.cfg.stories.escapeRisk=0;
        CHECK(s.card().first.success==10000);
        choose(s,Action::accept);s.advance(30);a=finish(s);
        CHECK(a.ledger.changed&&a.ledger.memory==-1&&a.endpoint);
        for(auto action:{Action::accept,Action::stop,Action::back}){
            Config cfg;cfg.stories.memory=a.ledger.memory;cfg.stories.checkRisk=100;
            cfg.stories.allow[numberOf(Tale::checkpoint)]=true;cfg.stories.chance=100;
            cfg.stories.war=true;cfg.bandits=false;
            s=begin(cfg);s.route.steps[1].site.owner=owner;s.route.steps[1].site.road=true;
            s.advance(30);CHECK(s.tales.active==Tale::checkpoint&&s.card().first.success==0&&s.card().second.success==0);
            choose(s,action);
            if(action==Action::back){CHECK(s.state==Phase::running&&s.tales.ledger.memory==-1);continue;}
            auto b=finish(s);CHECK(!b.ledger.memory&&b.ledger.changed&&b.ledger.battle==Battle::exposed);
            CHECK(b.threat==army&&validGroup(army,b.ledger.battle,b.count));
        }
    }
    {
        auto s=scene(Tale::cart);choose(s,Action::stop);auto a=finish(s);
        CHECK(a.count==3&&a.threat==Threat::caravanGuard&&a.ledger.delta==Bag{});
        s=scene(Tale::cart);s.route.steps[1].node=-456;CHECK(!s.card().second.label);
        s=scene(Tale::maiq);s.tales.secret=false;choose(s,Action::accept);
        CHECK(!s.tales.warning&&s.tales.shortcutFrom==60&&s.tales.delay==5);
        for(int odds:{0,100}){
            s=scene(Tale::maiq);s.tales.secret=true;s.cfg.avoid=odds;
            CHECK(s.card().second.success==odds*100);choose(s,Action::stop);
            if(odds){CHECK(s.state==Phase::running&&s.tales.delay==10);}
            else{a=finish(s);CHECK(a.count>=3&&a.count<=5&&a.threat==Threat::bandit);}
        }
        CHECK(nearWhiterun({18313,-10665,-4590})&&!nearWhiterun({19345,-46708,-143}));
        CHECK(!nearWhiterun({18313,-10665,5000}));
        s=scene(Tale::nazeem);choose(s,Action::back);CHECK(s.tales.beat==Beat::duel&&!s.take());
        choose(s,Action::back);s.advance(30);a=finish(s);
        CHECK(a.endpoint&&a.ledger.meeting==Meeting::none);
        s=scene(Tale::nazeem);choose(s,Action::back);choose(s,Action::accept);a=finish(s);
        CHECK(!a.endpoint&&!a.count&&a.ledger.meeting==Meeting::nazeem&&distance(a.spots[0],a.target.pos)>480);
        for(bool done:{true,false})for(int chance:{0,100}){
            s=scene(Tale::nirnroot);s.cfg.stories.redUnlocked=done;s.cfg.stories.redChance=chance;
            choose(s,Action::accept);s.advance(30);a=finish(s);
            CHECK(a.target.minutes==160&&a.ledger.delta[root]==1&&a.ledger.delta[redRoot]==int(done&&chance));
        }
    }
    std::puts("PASS faction gates, escape and next inspection, raid, charity, M'aiq, Nazeem and quest-gated nirnroot");
    std::puts("PASS 27 timed actions and follow-up choices");
    std::puts("PASS 15 roadside stories, 90 paths, short previews, conditions, contact, ledger and delays");
}
void combatTest(){
    struct Cell {bool attached=true;bool IsAttached(){return attached;}} cell;
    struct Actor {
        Cell* cell;
        int* world;
        bool loaded=false,dead=false,disabled=false,deleted=false,fighting=false;
        bool IsDeleted(){return deleted;}
        bool IsDead(){return dead;}
        bool Is3DLoaded(){return loaded;}
        bool IsDisabled(){return disabled;}
        bool IsInCombat(){return fighting;}
        Cell* GetParentCell(){return cell;}
        int* GetWorldspace(){return world;}
    };
    struct Handle {std::shared_ptr<Actor> ref;auto get(){return ref;}};
    int here=1,away=2;
    CombatGroup<Handle> group;
    for(auto& handle:group.placed)handle.ref=std::make_shared<Actor>(Actor{&cell,&here});
    std::array<int,5> calls{};
    auto send=[&](int i,Actor* actor){CHECK(actor&&actor->loaded);++calls[i];return i!=0;};
    auto a=group.placed[0].ref,b=group.placed[1].ref;
    a->loaded=true;
    for(int i=0;i<300;++i)CHECK(!group.start(2,&here,false,send));
    CHECK(!calls[0]&&!calls[1]);
    b->loaded=true;
    for(int i=0;i<300;++i)CHECK(group.start(2,&here,false,send));
    CHECK(group.status[0]==CombatStatus::rejected&&group.status[1]==CombatStatus::sent);
    CHECK(calls[0]==1&&calls[1]==1&&!a->deleted&&!a->disabled);
    CHECK(!safeToRetire(a.get()));
    a->loaded=false;CHECK(!safeToRetire(a.get()));
    cell.attached=false;a->fighting=true;CHECK(!safeToRetire(a.get()));
    a->fighting=false;CHECK(safeToRetire(a.get()));
    CombatGroup<Handle> mixed;
    mixed.placed=group.placed;
    mixed.placed[0].ref.reset();
    b->fighting=true;
    mixed.placed[2].ref->disabled=true;
    mixed.placed[3].ref->loaded=true;mixed.placed[3].ref->world=&away;
    mixed.placed[4].ref->loaded=true;
    CHECK(!mixed.start(5,&here,false,send));
    CHECK(mixed.start(5,&here,true,send));
    CHECK(mixed.status[0]==CombatStatus::missing&&mixed.status[1]==CombatStatus::fighting);
    CHECK(mixed.status[2]==CombatStatus::loading&&mixed.status[3]==CombatStatus::elsewhere);
    CHECK(calls[0]==1&&calls[1]==1&&!calls[2]&&!calls[3]&&calls[4]==1);
    CombatGroup<Handle> target;
    target.placed[1]=group.placed[1];
    CHECK(target.start(2,&here,true,send,true)&&calls[1]==2);
    CHECK(target.start(2,&here,true,send,true)&&calls[1]==2);
    std::puts("PASS delayed 3D, rejected combat, no duplicate dispatch, timeouts and unloaded-only retirement");
}
void eventTest(){
    auto s=scene(Tale::maiq);s.tales.secret=false;
    CHECK(s.card().first.success<0&&eq(s.card().first.saved,18));
    choose(s,Action::accept);
    CHECK(eq(s.tales.speed(),1.25)&&eq(s.tales.arrival(150),137));
    CHECK(eq(110+s.tales.extra(110),105));
    s.advance(1);CHECK(eq(s.elapsed,75.625));
    auto midway=s;midway.advance(2.5);
    midway.act(Action::stop);midway.act(Action::accept);
    CHECK(eq(finish(midway).target.minutes,105));
    s.advance(20);CHECK(eq(finish(s).target.minutes,137));
    s=scene(Tale::maiq);s.tales.secret=false;
    s.route.steps.back().minutes=85;s.route.steps.erase(s.route.steps.begin()+2);
    CHECK(!s.card().first.minutes&&eq(s.card().first.saved,5));
    choose(s,Action::accept);choose(s,Action::accept);s.advance(20);
    CHECK(eq(finish(s).target.minutes,80));
    s=begin(Config{});
    CHECK(s.tales.speed()==1&&s.tales.extra(150)==0);
    int maiq=numberOf(Tale::maiq),cart=numberOf(Tale::cart);
    auto rates=inheritedRates<taleNames.size()>();
    auto draw=[&]{return s.pickEncounter(rates,1,100,[&](int i){return i==maiq||i==cart;});};
    int visits=0,ambushes=0;
    for(int i=0;i<10000;++i){
        int event=draw();CHECK(event==maiq||event==cart);visits+=event==maiq;
    }
    CHECK(visits>1800&&visits<2200);
    rates[maiq]=100;CHECK(draw()==maiq);
    rates[maiq]=0;CHECK(draw()==cart);
    s.cfg.chance=100;s.last=1;
    for(int i=0;i<100;++i)CHECK(s.chooseThreat());
    s.tales.shortcutFrom=60;
    for(int i=0;i<10000;++i)ambushes+=s.chooseThreat();
    CHECK(ambushes>4750&&ambushes<5250);
    CHECK(raidBounty(Threat::caravanGuard)==40&&enemyFaction(Threat::caravanGuard));
    for(auto army:{Threat::imperial,Threat::stormcloak})CHECK(raidBounty(army)==0&&enemyFaction(army));
    s=scene(Tale::cart);s.route.steps[1].site.crimeFaction=0;
    CHECK(!s.card().second.label);
    s=scene(Tale::prisoner);CHECK(s.card().first.success==7000&&s.card().second.success<0);
    s=scene(Tale::checkpoint);s.tales.ledger.memory=-1;s.cfg.stories.speech=45;
    CHECK(s.card().first.success==7500&&s.card().second.success==3750&&s.card().third.success<0);
    CHECK(percentage(3750)=="37.5%"&&percentage(105)=="1.05%"&&percentage(7000)=="70%");
    s=scene(Tale::flood);CHECK(s.card().third.success==6000);
    std::printf("PASS one-trip shortcut, weighted stories (%d/10000), attacks (%d/10000), bounty and option odds\n",visits,ambushes);
}
#include "adventures.hpp"
#include "lessons.hpp"
void passageTest(){
    Portals portals{0x07000000,0x03000000};
    unsigned worlds[]={0x1a26f,0x1691d,0x16bb4,0x37edf,0x16d71};
    unsigned markers[]={0x162ce,0x38436,0x1c390,0x4d0f4,0x1c38a};
    unsigned gates[]={0xe732c,0xe732d,0xe732e,0xe7330,0xe7396};
    for(int i=0;i<5;i++){
        auto p=portals.select(60,worlds[i],markers[i]);
        CHECK(p.via==gates[i]&&p.landingWorld==worlds[i]&&p.roadWorld==60);
        CHECK(portals.select(worlds[i],60,0x162a4).start==gates[i]);
    }
    auto palace=portals.select(0x1a26f,0x37edf,0xc44ab);
    CHECK(palace.start==0xe732c&&palace.via==0xe7330&&palace.landing==0xc44ac);
    auto guild=portals.select(0x16bb4,0x16bb4,0x105f3a);
    CHECK(!guild.start&&!guild.via&&guild.landing==0x105f3b);
    auto mod=portals.select(60,0x37edf,0x141432f3);
    CHECK(mod.via==0xe7330&&!mod.landing&&mod.landingWorld==0x37edf);
    auto boat=portals.select(0x1691d,60,0x07016fe7);
    CHECK(boat.start==0xe732d&&boat.via==0x07018fe2&&boat.landing==0x07018fe1);
    CHECK(boat.roadWorld==60&&boat.landingWorld==0x07000800&&boat.crossing);
    auto back=portals.select(0x07000800,0x07000800,0x07016fe6);
    CHECK(back.via==0x07018fe1&&back.landing==0x07016fe4&&back.roadWorld==boat.landingWorld&&back.landingWorld==60);
    CHECK(!portals.select(60,60,0x04016fe7).via&&!Portals{}.select(60,60,0x16fe7).via);
    auto fort=portals.select(60,0x03001db8,0x03013f21);
    CHECK(fort.via==0x030110b5&&fort.landing==0x03013f22&&fort.landingWorld==0x03001db8);
    auto castle=portals.select(fort.landingWorld,60,0x0300ba4d);
    CHECK(castle.start==fort.via&&castle.via==0x03008e42&&castle.landing==0x0300ba4e);
    CHECK(!portals.select(60,60,0x03008e41).via);
    boat.destination={28933,33531,311};
    auto trip=begin({0,0,0,6});trip.advance(12);
    auto done=finish(trip);boat.finish(done);
    CHECK(done.endpoint&&distance(done.target.pos,boat.destination)==0&&done.target.minutes==150);
    CHECK(distance(trip.route.steps.back().pos,road[gate])==0);
    auto interrupted=begin({0,0,17,6});interrupted.advance(12);
    interrupted.act(Action::accept);
    auto fight=finish(interrupted);boat.finish(fight);
    CHECK(!fight.endpoint&&distance(fight.target.pos,road[17])==0&&fight.count>=3);
    auto halted=begin({0,0,0,6});halted.advance(3);
    halted.act(Action::stop);halted.act(Action::accept);
    auto stop=finish(halted);boat.finish(stop);
    CHECK(!stop.endpoint&&distance(stop.target.pos,road[17])==0);
    std::puts("PASS city gates, sub-markers, ship both ways, Dawnguard, Volkihar, stop and battle");
}
void linkedTravelTest(){
    Config c;c.maxEncounters=1;c.stories.allow.fill(true);c.bandits=c.vanilla=false;
    c.stories.rates[numberOf(Tale::sealedParcel)]=100;
    c.gapMinutes=120;
    auto s=begin(c);s.advance(100);
    CHECK(s.tales.active==Tale::sealedParcel);
    s.tales.secret=false;
    choose(s,Action::accept);choose(s,Action::accept);
    CHECK(s.tales.ledger.journal.has(Parcel)&&s.encountersSeen==1);
    s.advance(100);
    CHECK(s.tales.link==Link::parcel&&s.encountersSeen==1&&s.followCount==1&&s.elapsed==110);
    choose(s,Action::stop);choose(s,Action::accept);
    CHECK(s.encounterLimit()==2&&s.cfg.maxEncounters==1);
    s.advance(100);
    auto done=finish(s);
    CHECK(done.endpoint&&done.ledger.delivered&&done.ledger.delta[gold]==0&&done.ledger.count==2);
    CHECK(!done.ledger.journal.has(Parcel));
    c.stories.rates.fill(-1);c.maxEncounters=0;
    auto& m=c.stories.memoryAtStart;
    m.add(Family|Parcel|Contraband|Seal|Rematch|Ally|Revenge|Stone);m.purse=17;
    m.last.fill(1);m.sickUntil=2;c.stories.facts.day=1;c.stories.stock[gold]=17;
    c.stories.stock[cure]=1;c.stories.memory=-1;c.stories.suppressed=true;
    Plan shortPath;shortPath.steps={{road[4],0,-1},{road[5],1,-2}};
    Session chain(shortPath,c,19);chain.act(Action::accept);chain.tales.campLead=true;
    std::set<std::string> titles;
    for(int i=0;i<20;i++){
        chain.advance(100);
        if(chain.state==Phase::ready)break;
        CHECK(chain.state==Phase::scene&&chain.last==1&&!chain.group&&!chain.take());
        auto title=chain.card().title;
        CHECK(titles.insert(title).second);
        CHECK(chain.encountersSeen==0&&chain.encounterLimit()==0);
        if(chain.tales.active==Tale::shadeHunt)CHECK(!chain.card().third.label);
        if(chain.tales.active==Tale::diceAgain)CHECK(!chain.card().first.available);
        auto action=chain.tales.active==Tale::shadeHunt||!chain.card().first.available?Action::stop:Action::accept;
        choose(chain,action);
        if(chain.state==Phase::scene){
            CHECK(chain.tales.beat==Beat::receipt&&std::string(chain.card().title)==title);
            choose(chain,Action::accept);
        }
    }
    auto final=finish(chain);
    CHECK(titles.size()==13&&final.endpoint&&final.ledger.count==13&&!final.count);
    CHECK(!final.ledger.journal.flags&&!final.ledger.journal.purse&&!final.ledger.journal.sickUntil);
    CHECK(final.ledger.delta[gold]==-17&&final.ledger.delta[cure]==-1);
    c.stories.tuning.chains=false;
    auto silent=begin(c);silent.advance(40);CHECK(finish(silent).ledger.count==0);
    c.stories.tuning.chains=true;c.stories.memory=0;m={};m.add(Family);
    c.stories.rates[numberOf(Tale::kinRing)]=0;
    silent=begin(c);silent.advance(40);CHECK(finish(silent).ledger.journal.has(Family));
    c.stories.rates[numberOf(Tale::kinRing)]=1;
    auto carry=begin(c);carry.advance(40);CHECK(carry.tales.active==Tale::kinRing);
    choose(carry,Action::accept);carry.act(Action::back);
    CHECK(!carry.take()&&c.stories.memoryAtStart.has(Family));
    // An earned limit change affects the next real event and expires with the trip.
    c={};c.bandits=c.vanilla=false;c.maxEncounters=1;c.stories.allow.fill(true);
    auto id=numberOf(Tale::boaster);c.stories.rates[id]=100;
    auto lively=begin(c);lively.route.steps[1].site.road=true;lively.advance(20);CHECK(lively.tales.active==Tale::boaster);
    lively.tales.shiftLimit(1);lively.cfg.stories.rates[numberOf(Tale::skyVista)]=100;
    lively.cfg.stories.clear=true;
    choose(lively,Action::back);choose(lively,Action::accept);lively.advance(40);
    CHECK(lively.tales.active==Tale::skyVista&&lively.encountersSeen==2&&c.maxEncounters==1);
    c.maxEncounters=2;auto quiet=begin(c);quiet.route.steps[1].site.road=true;quiet.advance(20);quiet.tales.shiftLimit(-1);
    quiet.cfg.stories.rates[numberOf(Tale::skyVista)]=100;quiet.cfg.stories.clear=true;
    choose(quiet,Action::back);choose(quiet,Action::accept);quiet.advance(40);
    CHECK(finish(quiet).ledger.count==1&&c.maxEncounters==2);
    for(int minute=0;minute<2880;++minute){
        auto sun=screen::orbit(minute,false),moon=screen::orbit(minute,true);
        CHECK(std::abs(sun.light+moon.light-1)<.001);
        CHECK(eq(sun.x,screen::orbit(minute+1440,false).x)||sun.light==0);
        CHECK(std::abs(sun.height+moon.height)<.001);
        auto sky=screen::skyBlend(sun.height);
        CHECK(sky.night==(sun.height<0));
        CHECK(sky.twilight>=0&&sky.twilight<=1&&sky.foreground>=0&&sky.foreground<=1);
        CHECK(std::abs(sky.foreground+sky.twilight*(1-sky.foreground)-.8f)<.0001f);
        if(minute%720==360)CHECK(sky.twilight>.799f&&sky.foreground<.001f);
        if(minute%720==0)CHECK(sky.foreground>.799f&&sky.twilight<.001f);
    }
    CHECK(screen::orbit(720,false).height==1&&screen::orbit(0,true).height==1);
    CHECK(screen::orbit(540,false).x<0&&screen::orbit(900,false).x>0);
    auto repair=scene(Tale::cart);repair.act(Action::accept);
    CHECK(eq(repair.clockElapsed(),60));
    repair.advance(repair.work.duration*.5);CHECK(eq(repair.clockElapsed(),75));
    repair.advance(12);CHECK(eq(repair.clockElapsed(),90));
    TravelStyle style;std::istringstream input("ShowSky=0\n");
    CHECK(style.read(input)&&!style.sky&&style.skyScale==75);
    std::istringstream smallSky("SkyScale=18\nScale=130\n");
    CHECK(style.read(smallSky)&&style.skyScale==60&&eq(style.scale,1.3));
    std::istringstream largeSky("SkyScale=180\n");
    CHECK(style.read(largeSky)&&style.skyScale==100);
    style.skyScale=78;
    std::istringstream oldStyle("Scale=130\n");
    std::istringstream savedStyle(style.updated(oldStyle));
    TravelStyle restored;
    CHECK(restored.read(savedStyle)&&restored.skyScale==78&&eq(restored.scale,1.3));
    std::puts("PASS sky cycle, action clock, 13 linked scenes at zero limit, extra/fewer encounters, cancellation");
}
void artTest(){
    namespace art=rb::illustrations;
    std::set<int> seals;
    for(int id=1;id<=108;id++){
        auto p=art::resolve(id,id<=36||(id>=55&&id<=72));
        auto tile=art::tile(p.id);
        CHECK(tile.sheet==0||tile.sheet==1||tile.sheet==3);
        CHECK(tile.left>0&&tile.right<1&&tile.top>0&&tile.bottom<1);
        CHECK(art::resolve(id,true).id==id);
        if(p.seal>=0)seals.insert(p.seal);
    }
    CHECK(seals.size()==54&&*seals.rbegin()==53);
    CHECK(art::tile(145).sheet<0&&art::tile(0).sheet<0);
    auto trip=scene(Tale::stranger);
    trip.tales.secret=true;
    CHECK(art::select(trip)==1);
    trip.tales.beat=Beat::trap;CHECK(art::select(trip)==art::trap);
    trip.tales.beat=Beat::opening;
    for(int i=1;i<=80;i++){trip.tales.active=Tale(i);CHECK(art::select(trip)>0);}
    for(int i=81;i<=116;++i){
        trip.tales.active=Tale(i);CHECK(art::select(trip)==i+28);
        CHECK(art::resolve(i+28,false).id==0&&art::resolve(i+28,true).id==i+28);
    }
    for(int i=1;i<=9;i++){trip.tales.link=Link(i);CHECK(art::select(trip)==90+i);}
    trip.tales.link=Link::none;
    trip.state=Phase::choice;trip.vanilla=false;
    for(int i=0;i<9;i++){trip.threat=Threat(i);CHECK(art::select(trip)==81+i);}
    trip.vanilla=true;CHECK(art::select(trip)==90);
    trip.state=Phase::running;CHECK(!art::select(trip));
    trip.state=Phase::activity;trip.tales.active=Tale::cart;
    CHECK(art::select(trip)==4);
    trip.work.ending="paidFix";CHECK(art::select(trip)==108);
    TravelStyle style;std::istringstream pref("ShowArt=0\n");
    CHECK(style.read(pref)&&!style.pictures&&style.artScale==100);
    std::istringstream smallArt("ArtScale=-80\n"),largeArt("ArtScale=999\n");
    CHECK(style.read(smallArt)&&style.artScale==50);
    CHECK(style.read(largeArt)&&style.artScale==225);
    style.artScale=135;
    std::istringstream custom("Scale=115\nSkyScale=66\nArtScale=60\n");
    std::istringstream updated(style.updated(custom));
    TravelStyle restored;
    CHECK(restored.read(updated)&&restored.artScale==135&&eq(restored.scale,1.15));
    style=TravelStyle{};
    for(int i=1;i<=144;++i){
        auto tile=art::tile(i);
        CHECK(tile.nativeHeight==203);
        CHECK(std::abs((tile.right-tile.left)*1254-406)<.001);
        CHECK(std::abs((tile.bottom-tile.top)*1254-203)<.001);
        CHECK(std::abs(tile.left*1254-std::round(tile.left*1254))<.001);
        CHECK(std::abs(tile.top*1254-std::round(tile.top*1254))<.001);
        CHECK(art::tile(i,0,0).nativeHeight==203);
        CHECK(art::tile(i,2508,2508).nativeHeight==406);
    }
    for(float height:{720.f,1080.f,1440.f,2160.f}){
        auto native=art::bounds(style,{700,184},height*16/9,height,0);
        CHECK(native.w==406&&native.h==203);
    }
    for(int pct:{50,75,100,135,150,200,225}){
        style.artScale=pct;
        auto pic=art::bounds(style,{700,184},2560,1440,31);
        CHECK(pic.h==std::round(203.f*pct/100.f)&&pic.w==2*pic.h);
        CHECK(std::floor(pic.x)==pic.x&&std::floor(pic.y)==pic.y);
    }
    std::puts("PASS 144 integral UV crops, native 406x203 at HD to 4K, ArtScale 50-225%, INI roundtrip");
    for(int pct:{50,100,225})
    for(float width:{420.f,700.f,1060.f})for(float scale:{.6f,1.f,1.6f})for(float shift:{-800.f,0.f,800.f})
        for(float w:{960.f,1280.f,2560.f})for(float strip:{0.f,31.f,120.f,300.f}){
            style.artScale=pct;style.width=width;style.dx=shift;style.scale=scale;
            prompts::Layout keys{width,184};
            auto a=prompts::panelBox(style,keys,w,720);
            auto box=art::bounds(style,keys,w,720,strip);
            if(box.w==0)continue;
            CHECK(box.x>=0&&box.x+box.w<=w&&box.y>=(154*.75)*std::min(w/1280.f,1.f));
            CHECK(box.y+box.h+strip<a.top);
            CHECK(std::abs(box.x+box.w/2-(a.left+width*a.scale/2))<=.501f);
        }
    std::puts("PASS illustrations: 144 entries, 54 seals, hidden branches, HUD bounds");
}
int main(){
    passageTest();
    combatTest();
    eventTest();
    using namespace rb::runtime;
    CHECK(se.accepts(0x01050610,0x02000140,false)&&ae.accepts(0x01064920,0x02020060,false));
    CHECK(!ae.accepts(se.game,se.skse,false)&&!se.accepts(ae.game,ae.skse,false));
    CHECK(!ae.accepts(ae.game,ae.skse,true)&&!ae.accepts(0x01064921,ae.skse,false));
    for(auto target:{se,ae}){
        bool steamAE=target.game==ae.game;
        int travel=1,frame=1,wait=2;
        auto mock=[&](Call c){
            if(c.id==(steamAE?40445u:39373u)&&c.offset==(steamAE?0x268u:0x2B1u))return travel;
            if(c.id==(steamAE?36566u:35567u)&&c.offset==0x3A)return frame;
            if(c.id==(steamAE?40485u:39410u)&&c.offset==0x78)return wait;
            CHECK(false);return 0;
        };
        CHECK(target.clock(mock)==1);
        frame=2;CHECK(!target.clock(mock));
        wait=1;CHECK(target.clock(mock)==1);
        travel=0;CHECK(!target.clock(mock));
    }
    std::puts("PASS SE/AE runtime isolation and simulated calendar callers");
    storiesTest();
    linkedTravelTest();
    artTest();
    expansionTest();
    lessonTest();
    // CW puts an unpledged player in a faction. Reproduce Windhelm ->
    // Whiterun, checkpoint, identify, then wait for the neutral inspection.
    constexpr Enlistment sworn{200,true},lost{999,false};
    for(int owner:{1,2})for(int provisional:{1,2})for(auto pre:{Enlistment{},Enlistment{160,false},Enlistment{999,true},Enlistment{200,false}}){
        auto side=civilWarSide(pre,{},provisional==1,provisional==2,provisional);
        CHECK(!side&&!civilWarSide({},pre,provisional==1,provisional==2,provisional));
        auto s=scene(Tale::checkpoint);
        s.route.steps[1].site.owner=owner;s.cfg.stories.side=side;s.cfg.stories.mainland=true;
        CHECK(!patrolAllowed(armyFor(owner),s.cfg.stories));
        CHECK(std::string(s.card().first.label)=="declareNeutral"&&s.card().first.success<0);
        choose(s,Action::accept);CHECK(s.state==Phase::running&&s.tales.delay==20);
        s.advance(30);auto a=finish(s);CHECK(a.endpoint&&a.count==0);
        CHECK(!soldierBattleAllowed(Battle::ordinary,side,owner,owner));
        CHECK(!soldierBattleAllowed(Battle::checkpoint,side,owner,owner));
        CHECK(soldierBattleAllowed(Battle::exposed,side,owner,owner));
        CHECK(soldierBattleAllowed(Battle::pursuit,side,owner,owner));
        CHECK(!soldierBattleAllowed(Battle::pursuit,side,owner,3-owner));
    }
    CHECK(civilWarSide(sworn,lost,true,false,1)==1&&civilWarSide(lost,sworn,false,true,2)==2);
    CHECK(civilWarSide(sworn,lost,false,true,2)==2&&civilWarSide(lost,sworn,true,false,1)==1);
    CHECK(!civilWarSide(sworn,sworn,true,false,1)&&!civilWarSide(sworn,lost,true,true,1));
    CHECK(!civilWarSide(sworn,lost,true,false,2)&&!civilWarSide(sworn,lost,false,false,1));
    CHECK(!civilWarSide(sworn,lost,true,false,0));
    CHECK(soldierBattleAllowed(Battle::checkpoint,1,2,2)&&soldierBattleAllowed(Battle::ordinary,2,1,0));
    std::puts("PASS CW provisional factions, neutral inspection, oaths, defection and pre-spawn validation");
    for(int owner:{1,2})for(int side:{0,1,2}){
        auto s=scene(Tale::checkpoint);s.cfg.stories.side=side;
        auto& site=s.route.steps[1].site;site.owner=owner;site.road=true;
        JourneyRules rules;rules.war=true;rules.side=side;rules.allow[numberOf(Tale::checkpoint)]=true;
        CHECK(Tales{}.eligible(Tale::checkpoint,rules,site,false,60,90)==!enemies(side,owner));
        choose(s,Action::accept);
        if(enemies(side,owner)){
            CHECK(s.state==Phase::ready);
            auto a=finish(s);
            CHECK(a.count==2&&a.threat==(owner==1?Threat::imperial:Threat::stormcloak)&&a.target.minutes==60);
        }else{
            CHECK(s.tales.delay==(side?0:20));
            if(side)choose(s,Action::accept);
            CHECK(s.state==Phase::running);
        }
    }
    {
        Config c;c.chance=0;int troll=typeIndex(Threat::troll);c.rates[troll]=100;
        auto s=begin(c);s.advance(30);CHECK(finish(s).endpoint);
        c.allowed[troll]=true;s=begin(c);s.advance(30);CHECK(s.state==Phase::choice&&s.threat==Threat::troll);
        c.chance=100;
        s=begin(c);s.advance(30);CHECK(s.state==Phase::choice&&s.threat==Threat::troll);
        c.rates[0]=100;
        std::set<Threat> tied;
        for(unsigned seed=0;seed<64;++seed){
            auto both=begin(c,seed);both.advance(30);
            CHECK(both.state==Phase::choice);tied.insert(both.threat);
        }
        CHECK(tied.size()==2&&tied.contains(Threat::bandit)&&tied.contains(Threat::troll));
        c.rates[troll]=c.rates[0]=0;
        s=begin(c);s.advance(30);CHECK(finish(s).endpoint);
        c.rates[0]=-1;s=begin(c);s.advance(30);CHECK(s.state==Phase::choice&&s.threat==Threat::bandit);
        c.bandits=false;int cart=numberOf(Tale::cart);c.stories.start=9;c.stories.allow[cart]=true;
        c.stories.rates[cart]=100;CHECK(c.stories.hasStories());
        s=begin(c);s.route.steps[1].site.road=true;s.advance(30);CHECK(s.state==Phase::scene&&s.tales.active==Tale::cart);
        c.stories.suppressed=true;CHECK(!c.stories.hasStories());
        s=begin(c);s.route.steps[1].site.road=true;s.advance(30);CHECK(finish(s).endpoint);
        c.stories.suppressed=false;c.stories.chance=100;c.stories.rates[cart]=0;CHECK(!c.stories.hasStories());
        s=begin(c);s.route.steps[1].site.road=true;s.advance(30);CHECK(finish(s).endpoint);
    }
    std::puts("PASS checkpoint sides, patrols, repairs, individual odds and shared defaults");
    CHECK(workSeconds(5)<workSeconds(10)&&workSeconds(10)<workSeconds(30)&&workSeconds(30)<workSeconds(60));
    CHECK(workSeconds(60)<workSeconds(180)&&workSeconds(4000)<8.4);
    std::set<int> crossings;
    for(unsigned seed=0;seed<80;++seed){
        auto s=scene(Tale::flood);s.rng.seed(seed);s.act(Action::back);
        crossings.insert(s.work.minutes);
        int minutes=s.work.minutes;
        CHECK(s.work.eta==150+minutes);
        for(int i=0;i<1100&&s.state==Phase::activity;i++)s.advance(1./120);
        CHECK(s.work.ending);s.act(Action::accept);
        CHECK(s.state==Phase::running&&s.tales.delay==minutes);
        s.advance(30);CHECK(finish(s).target.minutes==150+minutes);
    }
    CHECK(crossings.size()==2&&crossings.contains(15)&&crossings.contains(40));
    for(int fps:{30,60,144}){
        auto s=scene(Tale::cart);s.act(Action::accept);
        int frames=0;
        while(s.state==Phase::activity&&!s.work.ending&&frames<fps*10){s.advance(1./fps);frames++;}
        CHECK(std::abs(double(frames)/fps-workSeconds(30))<.08&&s.tales.ledger.delta[gold]==90);
        CHECK(s.work.ending&&std::string(s.work.ending)=="paidFix");s.act(Action::accept);CHECK(s.state==Phase::running);
    }
    std::puts("PASS timed choices, held endings, flood branches, ETA, no repeated charges at 30/60/144 fps");
    {
        namespace ui=rb::prompts;
        ui::Device dev;
        CHECK(!dev.pad);
        dev.stick(.08f,-.1f);CHECK(!dev.pad);
        dev.key(true);dev.mouse(0,-1);CHECK(dev.pad);
        dev.mouse(-6,0);CHECK(!dev.pad);
        dev.stick(-.75f,0);CHECK(dev.pad);
        dev.key(false);CHECK(!dev.pad);
        CHECK(std::string(ui::art[0][ui::confirm].cap)=="E"&&std::string(ui::art[1][ui::cancel].cap)=="B");
        CHECK(std::string(ui::art[0][ui::cancel].file)=="KeyEsc"&&std::string(ui::art[1][ui::secondary].file)=="PadX");
        TravelStyle style;
        CHECK(trollBase(21)==0x23aba&&trollBase(22)==0x23abb);
        for(float w:{640.f,1280.f,1920.f,3440.f})for(float h:{480.f,720.f,1080.f,1440.f})
        for(float scale:{.6f,1.f,1.6f})for(float width:{420.f,700.f,1060.f})for(float dx:{-960.f,0.f,960.f}){
            style.width=width;style.scale=scale;style.dx=dx;
            Card c{"title","body",{"show"},{"offer",0,false},{"pass"}};
            for(auto state:{Phase::preview,Phase::running,Phase::stopPrompt,Phase::choice,Phase::scene}){
                auto p=ui::layout(style,state,true,c);auto box=ui::panelBox(style,p,w,h);
                CHECK(box.left>=-.01f&&box.top>=0&&box.left+p.w*box.scale<=w+.01f&&box.top+p.h*box.scale<=h+.01f);
                CHECK(p.slots[ui::cancel].used());
                CHECK(p.slots[ui::confirm].used()==(state!=Phase::running));
                CHECK(p.slots[ui::secondary].used()==(state==Phase::running||state==Phase::scene));
                if(state==Phase::scene)CHECK(!p.slots[ui::secondary].enabled);
                for(auto slot:p.slots)if(slot.used())CHECK(slot.y>=12&&slot.y+12<p.h);
            }
        }
        CHECK(ui::keyWidth(false,ui::cancel)==40&&ui::keyWidth(true,ui::cancel)==24);
        for(float panel:{420.f,700.f,1060.f})for(bool pad:{false,true})
        for(int first:{int(ui::confirm),int(ui::secondary),int(ui::count)})
        for(int second:{int(ui::cancel),int(ui::confirm),int(ui::count)})
        for(float a:{30.f,110.f,350.f,610.f})for(float b:{0.f,30.f,180.f,390.f}){
            ui::Column one{ui::keyWidth(pad,first),a},two{ui::keyWidth(pad,second),b};
            auto row=ui::centered(panel,one,two);
            float end=row.right+row.second.width();
            CHECK(std::abs(row.left+end-panel)<.001f);
            CHECK(row.left>=21.99f&&end<=panel-21.99f);
            CHECK(row.first.key==one.key&&row.second.key==two.key);
            CHECK(row.first.text>0&&row.first.text<=a&&row.second.text>=0&&row.second.text<=b);
            if(two.width()>0)CHECK(row.right-row.left-row.first.width()>=19.99f);
            if(one.width()+two.width()+64<=panel)CHECK(row.first.text==a&&row.second.text==b);
        }
        std::puts("PASS 864 centered rows, device key widths, single actions and long translations");
        CHECK(!ui::layout(style,Phase::running,false,{}).slots[ui::secondary].used());
        CHECK(!ui::layout(style,Phase::activity,false,{}).slots[ui::confirm].used());
        CHECK(ui::layout(style,Phase::activity,false,{},true).slots[ui::confirm].used());
        style.hints=false;
        for(auto slot:ui::layout(style,Phase::preview,true,{}).slots)CHECK(!slot.used());
        auto sparse=ui::layout(style,Phase::scene,true,{"title","body",{"yes"},{},{"no"}});
        CHECK(!sparse.slots[ui::secondary].used()&&sparse.slots[ui::cancel].y==116);
        std::puts("PASS prompt device changes, stick drift, mouse jitter, PNG keys and 2160 layouts");
    }
    {
        TravelStyle preset;
        std::ifstream file("Interface/RoadsBetween/Travel.ini");
        CHECK(preset.read(file)&&preset.width==700&&preset.accent==0xff81c6eb);
        std::istringstream custom("Scale=999\nWidth=-1\nAccent=#FF0022\nShowStops=0\n");
        CHECK(preset.read(custom)&&preset.scale<=1.61&&preset.width==420&&preset.accent==0xff2200ff&&!preset.stops);
        CHECK(preset.panelTop(720,105,1)==537&&preset.panelTop(1440,210,2)==1074);
        CHECK(TravelStyle::hex(preset.accent)=="#FF0022");
        for(unsigned n=0;n<256;n++){
            unsigned color=0xe5000000|(n<<16)|((255-n)<<8)|n;
            CHECK(TravelStyle::withRGB(color,TravelStyle::rgb(color))==color);
        }
        preset.panelTint=0x3355aa;preset.iconTint=0xff33ee11;preset.png=false;
        preset.setOpacity(53);
        std::istringstream prior("; skin\nScale=130\nPosition=1\nOffsetY=-540\n Text =#FF66FF\n");
        auto saved=preset.updated(prior);
        CHECK(saved.find("; skin")!=std::string::npos);
        std::istringstream fresh(saved);
        TravelStyle loaded;
        CHECK(loaded.read(fresh)&&loaded.panelTop(720,105,1)==537&&loaded.opacity()==53);
        CHECK(!loaded.png&&loaded.panelTint==preset.panelTint&&loaded.iconTint==preset.iconTint);
        CHECK(loaded.accent==preset.accent&&loaded.cream==preset.cream&&eq(loaded.scale,1.3));
        std::istringstream bad("Width=not_a_number\n");CHECK(!preset.read(bad));
        std::puts("PASS Interface preset, color conversion, limits and invalid values");
    }
    {
        using namespace rb::screen;
        // Reproduce the two visible icons at 00:04.5, including a destination near the panel.
        Plan route;
        route.steps={{{28250,-23669,-2355},0,-1},{{26802,-35543,-115},53.25,1},
                     {{19345,-46707,-133},95.85,-2}};
        Pins pins{XY{.50f,.50f},XY{.445f,.74f}};
        std::vector<XY> pts;
        CHECK(align(route,pins,pts)==Source::icons);
        CHECK(pts.size()==3&&pts.front().x==.50f&&pts.back().y==.74f);
        CHECK(pts[1].y>.5f&&pts[1].y<.74f&&pts[1].x>.477f);
        pts={{.51f,.48f},{.51f,.61f},{.46f,.76f}};
        CHECK(align(route,pins,pts)==Source::aligned);
        CHECK(pts.front().x==.50f&&pts.front().y==.50f&&pts.back().x==.445f&&pts.back().y==.74f);
        pts={{-1,.2f},{.22f,.3f},{1.2f,.8f}};
        CHECK(align(route,{},pts)==Source::camera&&pts.front().x==-1);
        float lo,hi;
        CHECK(clip({-1,.4f},{3,.4f},lo,hi)&&lo==.25f&&hi==.5f);
        CHECK(!clip({.4f,2},{.8f,3},lo,hi));
        CHECK(clip({.5f,2},{.5f,0},lo,hi)&&lo==.5f&&hi==1);
        CHECK(align(route,pins,pts)==Source::icons&&pts.back().x==.445f);
        pts.clear();CHECK(align(route,{},pts)==Source::none&&pts.empty());
        std::puts("PASS map pins, camera alignment, icon-only and clipped paths");
    }
    {
        using namespace rb::screen;
        // Mimic very long map travel while an endpoint crosses behind the camera.
        Plan path;
        std::vector<XY> raw;
        for(int i=0;i<1292;i++){
            path.steps.push_back({{double(405*i),0,0},double(i),-1});
            raw.push_back({(i-640)*.003f+.5f,.5f});
        }
        raw[0]=missing;raw[1]=missing;raw[1280]={99,99};raw[640]=missing;
        Tracking filter;
        auto frame=raw;
        CHECK(stabilize(path,{},frame,filter,.016,nullptr)==Source::partial);
        CHECK(frame.size()==1292&&eq(frame[640].x,.5)&&eq(frame[640].y,.5));
        CHECK(!usable(frame[0])&&usable(frame[1280]));
        float lo=0,hi=0;
        CHECK(!clip(frame[1],frame[2],lo,hi)&&clip(frame[640],frame[641],lo,hi));
        std::vector<XY> empty;
        CHECK(stabilize(path,{},empty,filter,.1,&frame)==Source::held&&empty.size()==1292);
        empty.clear();
        CHECK(stabilize(path,{},empty,filter,.3,&frame)==Source::none&&empty.empty());
        filter={};
        std::vector<XY> test{{.49f,.50f},{.55f,.6f},{.58f,.66f},{.6f,.7f}};
        auto base=fixture();
        auto first=test;
        CHECK(stabilize(base,{XY{.50f,.50f},{}},first,filter,.016,nullptr)==Source::aligned);
        auto shifted=test;
        CHECK(stabilize(base,{},shifted,filter,.016,&first)==Source::camera);
        CHECK(shifted[0].x>.497f&&shifted[0].x<.5f&&shifted[1].x==test[1].x);
        auto erroneous=test;
        CHECK(align(base,{XY{.05f,.01f},{}},erroneous)==Source::aligned&&erroneous.front().x==test.front().x);
        CHECK(distance(focus(base,0,12),base.steps.front().pos)==0);
        CHECK(distance(focus(base,60,12),base.at(60))<=320.01);
        CHECK(distance(focus(base,150,12),base.steps.back().pos)<.001);
        std::puts("PASS 1292-point partial projection, missing frames, pin filtering and camera tracking");
    }
    {
        RoadStory rules;
        CHECK(!rules.vampires()&&!rules.cultists());
        rules.enabled=true;rules.voiceStage=159;rules.miraakStage=0;
        rules.level=25;rules.cultistChance=100;
        CHECK(!rules.cultists());
        rules.voiceStage=160;CHECK(rules.cultists());
        rules.level=24;CHECK(!rules.cultists());
        rules.island=true;CHECK(rules.cultists());
        rules.miraakStage=550;CHECK(!rules.cultists());
        rules.miraakStage=549;rules.cultistChance=0;CHECK(!rules.cultists());
        rules.cultistChance=100;CHECK(rules.cultists());
        rules.today=200;rules.nextSpecial=199;rules.harkonAlive=true;
        CHECK(!rules.vampires());
        rules.hunter=true;CHECK(rules.vampires());
        rules.nextSpecial=200;CHECK(!rules.vampires());
        rules.today=200.01;CHECK(rules.vampires());
        rules.harkonAlive=false;CHECK(!rules.vampires());
        rules.enabled=false;CHECK(!rules.cultists()&&!rules.vampires());
        Config cfg;cfg.chance=100;cfg.allowed.fill(false);
        cfg.allowed[typeIndex(Threat::cultist)]=cfg.allowed[typeIndex(Threat::vampire)]=true;
        auto locked=cfg;locked.filterStory(rules);
        auto none=begin(locked);none.advance(60);CHECK(finish(none).endpoint);
        rules.enabled=true;auto cult=cfg;cult.filterStory(rules);
        auto one=begin(cult);one.advance(60);CHECK(one.state==Phase::choice&&one.threat==Threat::cultist);
        rules.harkonAlive=true;rules.miraakStage=550;cfg.filterStory(rules);
        auto two=begin(cfg);two.advance(60);CHECK(two.state==Phase::choice&&two.threat==Threat::vampire);
        std::puts("PASS DLC2WE09 and DLC1WE07 story gates, locked selection, and eligible pools");
    }
    {
        CHECK(horseRace(0x131fd,"")&&horseRace(0xde505,"")&&horseRace(123,"ModHorseRace"));
        CHECK(!horseRace(123,"DragonRace")&&!horseRace(123,""));
        MountedCooldown horse;
        CHECK(!horse.finish(10)&&horse.remaining(10,72)==0);
        CHECK(!horse.confirm(10,72)&&horse.waiting&&horse.arrival<0);
        horse.waiting=false; // interrupted trip, no end event
        CHECK(!horse.finish(10.1)&&!horse.remaining(10.25,72));
        CHECK(!horse.confirm(10.25,72)&&horse.finish(10.5));
        CHECK(!horse.finish(10.6)&&horse.arrival==10.5);
        CHECK(horse.confirm(10.5,72)==4320&&!horse.waiting);
        CHECK(horse.remaining(11.5,72)==2880&&horse.remaining(11.5,24)==0);
        CHECK(!horse.confirm(11.5,0)&&!horse.waiting);
        MountedCooldown loaded{horse.arrival};
        CHECK(!loaded.waiting&&loaded.confirm(13.5-1./1440,72)==1);
        CHECK(!loaded.confirm(13.5,72)&&loaded.finish(13.75));
        CHECK(loaded.remaining(13.75,72)==4320);
        std::puts("PASS mounted arrival, cancellation, save timestamp, 72h boundary and disabled setting");
    }
    {
        Plan p;
        p.steps={{road[river],0,river},{road[17],10,17},{road[30],12,30,true,true,11},
                 {road[30],25,30,true,true,12},{road[36],42,36},
                 {road[45],60,45,true,true,13},{road[gate],80,gate}};
        for(int cap:{0,1,2,3,10})for(int hz:{0,30,144}){
            Config c{100,100,0,6,100};c.maxEncounters=cap;
            Session s(p,c,42);s.act(Action::accept);
            int seen=0;
            const double expected[]={10,25,42,60};
            while(s.state==Phase::running){
                s.advance(hz?1./hz:60.);
                if(s.state!=Phase::choice)continue;
                CHECK(seen<4&&s.elapsed==expected[seen]&&s.encountersSeen==seen+1);
                CHECK(s.vanilla==(seen%2==1));
                CHECK(s.vanilla?s.group==0:s.group>=3);
                ++seen;s.act(Action::back);
            }
            auto ticket=finish(s);
            CHECK(seen==std::min(4,cap)&&ticket.endpoint&&!ticket.count&&!ticket.target.trigger);
        }
        Config c{100,100,0,6,100};c.gapMinutes=0;
        Session fight(p,c,42);fight.act(Action::accept);fight.advance(20);fight.act(Action::back);
        fight.advance(20);CHECK(fight.vanilla&&fight.elapsed==12);
        fight.cfg.avoid=0;fight.act(Action::back);auto event=finish(fight);
        CHECK(!event.endpoint&&!event.count&&event.target.trigger==11);
        c.force=2;
        Session ambush(p,c,42);ambush.act(Action::accept);ambush.advance(20);
        CHECK(ambush.vanilla&&ambush.elapsed==12&&ambush.cfg.force==0);
        ambush.act(Action::back);ambush.cfg.vanillaChance=0;ambush.advance(20);
        CHECK(!ambush.vanilla&&ambush.elapsed==42);
        ambush.act(Action::accept);auto ticket=finish(ambush);
        CHECK(ticket.count>=3&&!ticket.target.trigger&&ticket.target.node==36);
        c.force=1;c.bandits=false;c.vanilla=false;c.allowed.fill(false);
        Session once(p,c,42);once.act(Action::accept);once.advance(20);
        CHECK(once.group>=3&&once.elapsed==10);
        once.act(Action::back);once.advance(20);CHECK(finish(once).endpoint);
        std::puts("PASS mixed encounter limits, gap, evasion, failure, forced event and frame rates");
    }
    auto bound=fixture();
    bindEvents(bound,{{0xdc3bd,road[17]},{99,{0,0,0}}});
    CHECK(bound.steps[1].trigger==0xdc3bd&&bound.steps[2].trigger==0);
    for(int avoid:{0,100})for(auto action:{Action::accept,Action::back}){
        Session s(bound,{100,avoid,2,6},1);s.cfg.maxEncounters=1;
        s.act(Action::accept);s.advance(60);
        CHECK(s.state==Phase::choice&&s.vanilla&&!s.group);
        s.act(action);s.advance(60);
        auto a=finish(s);
        CHECK(!a.count);
        if(action==Action::accept||avoid==0)CHECK(a.target.trigger==0xdc3bd&&a.target.minutes==60);
        else CHECK(!a.target.trigger&&a.endpoint&&a.target.minutes==150);
    }
    CHECK(evasion(-20)==0&&evasion(31)==31&&evasion(94)==94&&evasion(95)==95&&evasion(100)==95&&evasion(125)==95);
    for(bool useVanilla:{false,true}){
        int avoided=0;
        for(unsigned i=0;i<10000;i++){
            Session s(bound,{100,evasion(100),useVanilla?2:1,6},i);
            s.act(Action::accept);s.advance(6);CHECK(s.state==Phase::choice);
            s.act(Action::back);
            if(s.state==Phase::running)avoided++;
        }
        CHECK(avoided>9350&&avoided<9650);
        std::printf("PASS Sneak 100, %s: %d/10000 evaded\n",useVanilla?"vanilla":"ambush",avoided);
    }
    for(int i=0;i<int(names.size());i++)for(unsigned seed=1;seed<=25;seed++){
        Config cfg{100,0,0,12};
        cfg.allowed.fill(false);cfg.allowed[i]=true;
        cfg.stories.mainland=true;cfg.stories.side=i==typeIndex(Threat::imperial)?2:1;
        auto s=begin(cfg,seed);s.advance(60);
        CHECK(s.state==Phase::choice&&typeIndex(s.threat)==i);
        s.act(Action::back);auto a=finish(s);
        CHECK(typeIndex(a.threat)==i&&a.count>=minGroup[i]&&a.count<=maxGroup[i]);
    }
    for(double minutes:{1.,30.,60.,120.,240.,600.}){
        auto path=fixture();
        for(auto& step:path.steps)step.minutes*=minutes/150;
        Config cfg;cfg.bandits=cfg.vanilla=false;
        cfg.seconds=animationSeconds(path.total(),12,15);
        CHECK(eq(cfg.seconds,std::clamp(minutes/20,1.5,12.)));
        Session s(path,cfg,42);s.act(Action::accept);s.advance(cfg.seconds/2);
        CHECK(eq(s.elapsed,minutes/2));
        s.advance(cfg.seconds/2);
        CHECK(eq(finish(s).target.minutes,minutes));
    }
    CHECK(eq(animationSeconds(1,6,25),2.5)&&eq(animationSeconds(120,6,10),3));
    {
        auto delta=screen::pan({.6f,.4f},{.61f,.4f},{.6f,.39f},.016);
        CHECK(delta.x>0&&delta.y>0);
        CHECK(screen::pan({.5f,.5f},{.55f,.5f},{.5f,.44f},.1).x==0);
        CHECK(screen::pan({0,0},{0,0},{0,0},.03).x==0);
        auto sample=[](double t,float clip){
            std::vector<float> starts;
            screen::dashes(0,100,t,10,clip,1,[&](float a,float b){
                CHECK(a<b&&a>=clip);
                if(a>.5f)starts.push_back(a);
            });
            return starts;
        };
        CHECK(sample(0,0).size()==4&&sample(0,0)==sample(28,.31f));
    }
    std::puts("PASS Sneak (vanilla and attacks), 9 enemy pools, distance-based playback, camera pan and fixed dashes");
    Session forced(bound,{0,50,1,6},1);
    forced.act(Action::accept);forced.advance(60);forced.act(Action::accept);
    auto f=finish(forced);CHECK(!f.target.trigger&&f.count>=3);
    Session off(bound,{100,0,0,6,100,false,false},1);
    off.act(Action::accept);off.advance(60);CHECK(finish(off).endpoint);
    double base=15*60+10;
    auto normal=begin({0,50,0,12});
    normal.advance(20);
    auto n=finish(normal);
    CHECK(n.count==0 && clockMinute(base+n.target.minutes)==17*60+40);
    for(int avoid:{0,100}){
        for(auto choice:{Action::accept,Action::back}){
            auto s=begin({100,avoid,17,6});s.cfg.maxEncounters=1;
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
    auto longTrip=later({201,11,31,22.},2*1440+180);
    CHECK(longTrip.year==202&&longTrip.month==0&&longTrip.day==3&&longTrip.hour==1);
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
