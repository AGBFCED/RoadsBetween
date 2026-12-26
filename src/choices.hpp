// Session methods. Encounter choices change only the session until an arrival is consumed.
Tales tales;
std::optional<Plan> bypass;
int speechOdds()const{
    int penalty=localFine()>0?20:0;
    if(tales.ledger.memory<0)penalty+=15;
    if(tales.ledger.memory>0)penalty-=15;
    return std::clamp(cfg.stories.speech+20-penalty,5,95);
}
int stock(Supply item)const{return cfg.stories.stock[item]+tales.ledger.delta[item];}
size_t nextStop(double minTravel,bool fork=false)const{
    size_t fallback=0;
    for(size_t i=last+1;i+1<route.steps.size();i++){
        auto& s=route.steps[i];
        if(s.trigger||s.minutes<elapsed+minTravel||(!s.halt&&!s.walkable&&!safe(s.node)))continue;
        fallback=i;
        if(!fork)return i;
        if(s.site.fork&&s.minutes>=elapsed+.55*(route.total()-elapsed))return i;
    }
    return fallback;
}
#include "junction.hpp"
#include "follow.hpp"
bool offer(){
    auto& rules=cfg.stories;
    const auto& step=route.steps[last];
    if(cfg.force||last+1>=route.steps.size()||step.trigger||(!rules.sample&&(step.minutes<5||route.total()-step.minutes<5)))return false;
    bool zone=route.encounter(step.node)!=nullptr;
    bool placement=route.battleSite(step.node)!=nullptr;
    Tale kind=Tale::none;
    bool demo=rules.sample!=0;
    if(demo){
        if(rules.sample<1||rules.sample>lastStory)return false;
        kind=Tale(rules.sample);
        if((kind==Tale::stranger||kind==Tale::tracks||kind==Tale::snow)&&!zone)return false;
        rules.sample=0;
    }else{
        if(!rules.hasStories())return false;
        int picked=pickEncounter(rules.rates,1,rules.chance,[&](int i){
            // State-dependent scenes are scheduled separately, never rolled twice.
            if(i>=72&&i<firstLesson&&i!=77&&i!=79)return false;
            auto candidate=Tale(i);
            bool expanded=i>=16||candidate==Tale::prisoner||candidate==Tale::checkpoint||candidate==Tale::nazeem;
            auto current=step.site;current.bounty=localFine();
            return tales.eligible(candidate,rules,current,expanded?placement:zone,step.minutes,route.total()-step.minutes);
        });
        if(picked<0)return false;
        kind=Tale(picked);
    }
    if(kind==Tale::pilgrim){
        tales.revealAt=0;
        for(size_t i=last+1;i+1<route.steps.size();i++){
            auto& nextStep=route.steps[i];
            if(nextStep.trigger||(!nextStep.walkable&&!nextStep.halt&&!safe(nextStep.node)))continue;
            if(!demo&&nextStep.minutes<step.minutes+6)continue;
            tales.revealAt=i;
            if(nextStep.site.fork&&nextStep.minutes>=step.minutes+.55*(route.total()-step.minutes))break;
        }
        if(!tales.revealAt)return false;
    }
    if(kind==Tale::coldCamp)tales.campLead=false;
    prompt(step.minutes,false);
    markStory(numberOf(kind));
    state=Phase::scene;
    tales.active=kind;tales.seen[numberOf(kind)]=true;
    tales.beat=Beat::opening;tales.secret=roll(100)<=40;
    if(kind==Tale::maiq||kind==Tale::stranger||kind==Tale::tracks){
        int enemy=typeIndex(kind==Tale::tracks?Threat::wolf:Threat::bandit);
        tales.canAmbush=placement&&(demo||(cfg.bandits&&cfg.allowed[enemy]&&cfg.rates[enemy]!=0));
        tales.secret=tales.canAmbush&&(kind==Tale::maiq?roll(100)<=rules.maiqDanger:tales.secret);
    }
    if(kind==Tale::ash){
        for(size_t i=last+1;i+1<route.steps.size();i++){
            const auto& s=route.steps[i];
            if(s.site.shelter&&s.walkable&&(demo||s.minutes-elapsed>=3)){tales.restAt=i;break;}
        }
    }
    return true;
}
Card card()const{
    const auto& t=tales;const auto& r=cfg.stories;const auto& site=route.steps[last].site;
    auto title=taleNames[numberOf(t.active)];
    Option pass{"moveOn"},around{"around",20},stay{"landHere"},skip{"keepGoing"};
    auto check=[](Option option,int percent){option.success=percent*100;return option;};
    if(t.beat==Beat::duel)return {title,"duelConfirm",{"duelStart"},{},{"leaveNazeem"}};
    auto pay=[&](const char* key,int minutes,Supply item,int amount=1){
        return Option{key,minutes,stock(item)>=amount,-amount,item};
    };
    if(t.beat==Beat::receipt)return {t.link==Link::none?title:linkCard().title,t.message,{"resumeRoad"}};
    if(t.link!=Link::none)return linkCard();
    if(numberOf(t.active)>=16)return adventureCard();
    if(t.beat==Beat::trap)return {title,"trapFound",{"challenge"},{},around};
    if(t.beat==Beat::aid)return {title,"wounded",pay("givePotion",0,healing),{"bindWound",25},pass};
    if(t.beat==Beat::interview)return {title,"suspicion",{"questioning",45},site.guard?Option{"guardStop"}:Option{},{"detourRoad",30}};
    if(t.beat==Beat::camp)return {title,"hunterOffers",{"tradeHunter"},{"directions",10},pass};
    if(t.beat==Beat::shop)return {title,"hunterOffers",pay("buyTorch",0,gold,10),{"meetHunter"},pass};
    if(t.beat==Beat::reveal)return {title,t.secret?"coffinAlive":"coffinAsh",{"finishEscort"}, {}, {"leaveEscort"}};
    switch(t.active){
    case Tale::stranger:return {title,"strangerBody",{"approach"},t.canAmbush?check({"observe",10},cfg.avoid):Option{"observe",10},around};
    case Tale::snow:return {title,"snowBody",{"light"},pay("burn",0,torch),{"waitSnow",60}};
    case Tale::checkpoint:{
        bool friendSide=site.owner&&r.side==site.owner;
        auto words=t.ledger.memory<0?"wanted":t.ledger.memory>0?"vouched":localFine()?"bounty":
            friendSide?"friendly":r.side?"opposing":"traveller";
        Option identify{"declare"};
        if(!r.side)identify={"declareNeutral",20};
        else if(enemies(r.side,site.owner))identify={"declareEnemy"};
        int passInspection=t.ledger.memory<0?100-r.checkRisk:100;
        if(passInspection<100&&!enemies(r.side,site.owner))identify=check(identify,passInspection);
        if(t.ledger.memory>=0&&!enemies(r.side,site.owner)&&t.ledger.journal.has(Seal|Forged))
            identify=t.ledger.journal.has(Seal)?Option{"roadPermit"}:check({"roadPermit"},speechOdds());
        Option persuade{"persuade"};
        persuade.success=passInspection*speechOdds();
        return {site.owner==2?"sonsGate":"empireGate",words,identify,persuade,{"detourRoad",30}};
    }
    case Tale::cart:{
        Option raid=site.crimeFaction&&route.battleSite(route.steps[last].node)?Option{"raidCart"}:Option{};
        if(stock(iron)>0)return {title,"cartBody",{"fix",30,true,90},raid,pass};
        return {title,"cartWood",{"fixWood",60,true,22},raid,pass};
    }
    case Tale::maiq:{
        if(t.secret)return {title,"maiqAttack",{"saveMaiq"},check({"maiqDistract",10},cfg.avoid),pass};
        Option listen{"listenMaiq",route.total()-elapsed>30?5:0};
        if(t.shortcutFrom<0)listen.saved=t.shortcutSaving(route.total()-elapsed);
        return {title,"maiqApproach",listen,{"askMaiq"},pass};
    }
    case Tale::nazeem:return {title,"cloudDistrict",{"sayYes"},{"sayNo"},{"duelOffer"}};
    case Tale::nirnroot:return {title,r.redUnlocked?"rootKnown":"rootSound",r.redUnlocked?check({"pickRoot",10},r.redChance):Option{"pickRoot",10},{},pass};
    case Tale::caravan:return {title,"caravanBody",{"trade"},{"accompany",companyMinutes()},pass};
    case Tale::tracks:return {title,"tracksBody",{"track",10},site.camp?Option{"sellInfo",5}:Option{},pass};
    case Tale::flood:return {title,"floodBody",{"waitWater",60},bypass?Option{"bridge",int(std::ceil(t.arrival(bypass->total())-t.arrival(route.total())))}:Option{},check({"wade",15},60)};
    case Tale::pilgrim:return {title,"pilgrimBody",{"protect",10},{"inspect",5},pass};
    case Tale::dragon:return {title,"dragonBody",{"shelter",25},check({"rush"},cfg.avoid),stay};
    case Tale::prisoner:return {title,site.owner==2?"prisonerStorm":"prisonerBody",check({"hideMan",10},100-r.escapeRisk),{"turnIn"},pass};
    case Tale::herbs:return {title,r.alchemy>=45?"knownHerb":"herbsBody",{"harvest",15},{"gather",5},pass};
    case Tale::ash:return {title,"ashBody",pay("askGuide",0,gold,10),{"wipe",15},{"blindWalk",30}};
    default:return {title,"moveOn",skip};
    }
}
double companyEnd()const{
    size_t stop=nextStop(12);
    return std::min(elapsed+90.,stop?route.steps[stop].minutes:route.total());
}
int companyMinutes()const{return int(std::ceil((companyEnd()-elapsed)*.25));}
Activity work;
void selectOption(Action a){
    auto c=card();
    if(tales.beat==Beat::receipt){resolve(a);return;}
    auto pick=a==Action::accept?c.first:a==Action::stop?c.second:c.third;
    if(!pick.label||!pick.available)return;
    if(tales.link!=Link::none){resolveLink(a);return;}
    if(numberOf(tales.active)>=16){adventureSelect(a,pick);return;}
    if(!pick.minutes){resolve(a);return;}
    // Freeze the risky crossing roll and the quoted time before playback.
    work={};
    work.choice=a;work.label=pick.label;work.title=c.title;
    work.soaked=tales.active==Tale::flood&&a==Action::back&&roll(100)<=100-pick.success/100;
    work.minutes=pick.minutes+(work.soaked?25:0);
    work.duration=workSeconds(work.minutes);
    work.eta=(tales.active==Tale::flood&&a==Action::stop&&bypass)?
        tales.arrival(bypass->total()):tales.arrival(route.total())+work.minutes-pick.saved;
    state=Phase::activity;
}
void advanceWork(double seconds){
    if(work.ending)return;
    work.played=std::min(work.duration,work.played+seconds);
    if(work.played<work.duration)return;
    // Apply this choice exactly once. Even a landing must show the closing line.
    state=Phase::scene;
    if(numberOf(tales.active)>=16){
        adventureResolve();work.after=state;work.ending=tales.message;state=Phase::activity;return;
    }
    resolve(work.choice);
    work.after=state;
    if(state==Phase::ready){
        if(tales.ledger.battle==Battle::pursuit)work.ending="pursuersClose";
        else if(tales.ledger.battle==Battle::exposed)work.ending="checkpointClose";
        else if(tales.active==Tale::maiq)work.ending="maiqClose";
        else work.ending=group?(threat==Threat::wolf?"wolvesClose":"banditsClose"):"deerClose";
    }else if(tales.beat==Beat::receipt)work.ending=tales.message;
    else work.ending=tales.beat==Beat::trap?"trapSeen":"woundSeen";
    state=Phase::activity;
}
void resolve(Action a){
    if(a==Action::none)return;
    auto c=card();
    int k=a==Action::accept?0:a==Action::stop?1:2;
    if(tales.beat==Beat::receipt)k=0;
    auto pick=k==0?c.first:k==1?c.second:c.third;
    if(!pick.label||!pick.available)return;
    auto& t=tales;auto& bag=t.ledger;
    auto site=route.steps[last].site;
    auto finish=[&](){
        state=Phase::running;t.active=Tale::none;t.link=Link::none;bypass.reset();
    };
    auto result=[&](const char* text){t.beat=Beat::receipt;t.message=text;};
    auto land=[&](Meeting meet,unsigned id=0){
        bag.meeting=meet;bag.actor=id;state=Phase::ready;
    };
    auto attack=[&](Threat type,int size){
        group=size;threat=type;state=Phase::ready;
    };
    if(t.beat==Beat::receipt){finish();return;}
    if(t.beat==Beat::duel){
        if(k==0)land(Meeting::nazeem);
        else finish();
        return;
    }
    if(k==2&&(t.active==Tale::maiq||t.active==Tale::nirnroot)){finish();return;}
    if(k==2&&t.beat!=Beat::trap&&t.beat!=Beat::interview&&t.beat!=Beat::reveal&&
       (t.active==Tale::cart||t.active==Tale::caravan||t.active==Tale::tracks||
        t.active==Tale::pilgrim||t.active==Tale::prisoner||t.active==Tale::herbs||
        t.beat==Beat::aid||t.beat==Beat::camp||t.beat==Beat::shop)){finish();return;}
    if(t.active!=Tale::flood||k!=1)t.delay+=pick.minutes;
    bag.delta[pick.item]+=pick.amount;
    if(t.beat==Beat::trap){if(k==0)attack(Threat::bandit,roll(3)+2);else result("escaped");return;}
    if(t.beat==Beat::aid){
        t.warning=true;
        if(!k)bag.charity=true;
        result(k?"warned":"charity");return;
    }
    if(t.beat==Beat::interview){
        if(k==1)land(Meeting::guard,site.guard);
        else result(k?"escaped":"cleared");
        return;
    }
    if(t.beat==Beat::camp){
        if(!k)t.beat=Beat::shop;
        else{t.warning=true;result("warned");}
        return;
    }
    if(t.beat==Beat::shop){
        if(!k){++bag.delta[torch];result("boughtTorch");}
        else land(Meeting::hunter);
        return;
    }
    if(t.beat==Beat::reveal){if(!k)t.shiftLimit(-1);result(k?"partWays":"farewell");return;}
    switch(t.active){
    case Tale::stranger:
        if(k==2)result("escaped");
        else if(k==1&&t.canAmbush&&roll(100)<=pick.success/100)t.beat=t.secret?Beat::trap:Beat::aid;
        else if(t.secret)attack(Threat::bandit,roll(3)+2);
        else t.beat=Beat::aid;
        break;
    case Tale::snow:
        if(!k)t.beat=Beat::camp;
        else result(k==1?"torchLit":"stormOver");
        break;
    case Tale::checkpoint:{
        if(k==2){result("escaped");break;}
        if(k==0&&bag.memory>=0&&!enemies(cfg.stories.side,site.owner)&&bag.journal.has(Seal|Forged)){
            bool seal=bag.journal.has(Seal);bag.journal.drop(seal?Seal:Forged);
            if(seal||roll(100)<=speechOdds()){result("roadStamp");break;}
            if(site.district>=0&&site.district<10)bag.fine[site.district]+=40;
            result("roadFake");break;
        }
        if(bag.journal.has(Contraband)&&site.district>=0&&site.district<10){
            bag.journal.drop(Parcel|Contraband);bag.fine[site.district]+=40;bag.confiscated=true;
        }
        bool wanted=localFine()>0||bag.memory<0;
        bool hostile=k==0&&enemies(cfg.stories.side,site.owner);
        bool exposed=!hostile&&bag.memory<0&&roll(100)<=cfg.stories.checkRisk;
        bool passSpeech=k==1&&!exposed&&roll(100)<=speechOdds();
        bag.changed=true;bag.memory=0;
        if(exposed){
            bag.battle=Battle::exposed;
            attack(armyFor(site.owner),roll(3)+2);
        }else if(k==1){
            if(passSpeech)result("cleared");
            else t.beat=Beat::interview;
        }else if(hostile){
            bag.battle=Battle::checkpoint;
            attack(armyFor(site.owner),2);
        }else if(!cfg.stories.side)result("neutralCleared");
        else if(wanted)t.beat=Beat::interview;
        else result("cleared");
        break;
    }
    case Tale::maiq:
        if(!t.secret){
            if(!k)t.startShortcut(elapsed);
            result(k?"maiqReply":"maiqStory");
        }else if(k==1&&roll(100)<=pick.success/100)result("maiqSafe");
        else attack(Threat::bandit,roll(3)+2);
        break;
    case Tale::nazeem:
        if(k==2)t.beat=Beat::duel;
        else result(k?"nazeemNo":"nazeemYes");
        break;
    case Tale::nirnroot:{
        ++bag.delta[root];
        bool crimson=cfg.stories.redUnlocked&&roll(100)<=pick.success/100;
        if(crimson)++bag.delta[redRoot];
        result(crimson?"foundRed":"foundRoot");break;
    }
    case Tale::cart:
        if(k==1){attack(Threat::caravanGuard,3);break;}
        if(stock(iron)>0){--bag.delta[iron];result("paidFix");}
        else result("paidWood");
        break;
    case Tale::caravan:
        if(!k)land(Meeting::merchant,site.merchant);
        else{
            t.companyFrom=elapsed;t.companyUntil=companyEnd();t.companyDelay=pick.minutes;
            result("convoy");
        }
        break;
    case Tale::tracks:
        if(k==1){t.shiftLimit(-1);result("hunterPaid");}
        else if(t.secret)attack(Threat::wolf,3);
        else land(Meeting::deer);
        break;
    case Tale::flood:
        if(k==1){
            useBypass();
            result("dryBridge");
        }else if(!k)result("waterDown");
        else if(work.soaked){t.delay+=25;result("soaked");}
        else result("crossed");
        break;
    case Tale::pilgrim:
        if(!k&&t.revealAt>last){t.escort=true;result("walking");}
        else if(k==1)result(t.secret?"coffinAlive":"coffinAsh");
        else result("partWays");
        break;
    case Tale::dragon:
        if(k==2||(k==1&&roll(100)>pick.success/100))land(Meeting::dragon,site.dragon);
        else result("dragonGone");
        break;
    case Tale::prisoner:
        bag.changed=true;
        if(k){bag.memory=1;t.shiftLimit(1);result("caught");}
        else if(roll(100)<=100-pick.success/100){
            bag.memory=0;
            bag.battle=Battle::pursuit;
            attack(armyFor(site.owner),roll(3)+2);
        }else{bag.memory=-1;result("hiddenMan");}
        break;
    case Tale::herbs:
        bag.delta[flower]+=k?1:2;
        if(!k&&cfg.stories.alchemy>=45)bag.delta[pod]+=2;
        result(k?"oneBloom":cfg.stories.alchemy>=45?"herbBoth":"twoBloom");break;
    case Tale::ash:
        if(k==2)result("lost");
        else if(t.restAt){
            route.steps[t.restAt].halt=true;++t.revision;result("hut");
        }else{t.warning=true;result("warned");}
        break;
    default:finish();break;
    }
}
