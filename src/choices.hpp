// Session methods. Encounter choices change only the session until an arrival is consumed.
Tales tales;
std::optional<Plan> bypass;
int speechOdds()const{
    int penalty=route.steps[last].site.bounty>0?20:0;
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
bool offer(){
    auto& rules=cfg.stories;
    const auto& step=route.steps[last];
    if(cfg.force||last+1>=route.steps.size()||step.trigger||(!rules.sample&&(step.minutes<5||route.total()-step.minutes<5)))return false;
    bool zone=route.encounter(step.node)!=nullptr;
    Tale kind=Tale::none;
    bool demo=rules.sample!=0;
    if(demo){
        if(rules.sample<1||rules.sample>12)return false;
        kind=Tale(rules.sample);
        if((kind==Tale::stranger||kind==Tale::tracks||kind==Tale::snow)&&!zone)return false;
        rules.sample=0;
    }else{
        if(!rules.hasStories())return false;
        int picked=pickEncounter(rules.rates,1,rules.chance,[&](int i){
            return tales.eligible(Tale(i),rules,step.site,zone,step.minutes,route.total()-step.minutes);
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
    prompt(step.minutes,false);
    state=Phase::scene;
    tales.active=kind;tales.seen[numberOf(kind)]=true;
    tales.beat=Beat::opening;tales.secret=roll(100)<=40;
    if(!demo&&(kind==Tale::stranger||kind==Tale::tracks)){
        auto enemy=kind==Tale::stranger?Threat::bandit:Threat::wolf;
        if(!cfg.bandits||!cfg.allowed[typeIndex(enemy)]||cfg.rates[typeIndex(enemy)]==0)tales.secret=false;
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
    auto pay=[&](const char* key,int minutes,Supply item,int amount=1){
        return Option{key,minutes,stock(item)>=amount,-amount,item};
    };
    if(t.beat==Beat::receipt)return {title,t.message,{"resumeRoad"}};
    if(t.beat==Beat::trap)return {title,"trapFound",{"challenge"},{},around};
    if(t.beat==Beat::aid)return {title,"wounded",pay("givePotion",0,healing),{"bindWound",25},pass};
    if(t.beat==Beat::interview)return {title,"suspicion",{"questioning",45},site.guard?Option{"guardStop"}:Option{},{"detourRoad",30}};
    if(t.beat==Beat::camp)return {title,"hunterOffers",{"tradeHunter"},{"directions",10},pass};
    if(t.beat==Beat::shop)return {title,"hunterOffers",pay("buyTorch",0,gold,10),{"meetHunter"},pass};
    if(t.beat==Beat::reveal)return {title,t.secret?"coffinAlive":"coffinAsh",{"finishEscort",0,true,60}, {}, {"leaveEscort"}};
    switch(t.active){
    case Tale::stranger:return {title,"strangerBody",{"approach"},{"observe",10},around,cfg.avoid};
    case Tale::snow:return {title,"snowBody",{"light"},pay("burn",0,torch),{"waitSnow",60}};
    case Tale::checkpoint:{
        bool friendSide=site.owner&&r.side==site.owner;
        auto words=t.ledger.memory<0?"wanted":t.ledger.memory>0?"vouched":site.bounty?"bounty":
            friendSide?"friendly":r.side?"opposing":"traveller";
        Option identify{"declare"};
        if(!r.side)identify={"declareNeutral",20};
        else if(enemies(r.side,site.owner))identify={"declareEnemy"};
        return {site.owner==2?"sonsGate":"empireGate",words,identify,{"persuade"},{"detourRoad",30},speechOdds()};
    }
    case Tale::cart:
        if(stock(iron)>0)return {title,"cartBody",{"fix",30,true,45+r.ironValue},{},pass};
        return {title,"cartWood",{"fixWood",60,true,45},{},pass};
    case Tale::caravan:return {title,"caravanBody",{"trade"},{"accompany",companyMinutes()},pass};
    case Tale::tracks:return {title,"tracksBody",{"track",10},site.camp?Option{"sellInfo",5,true,15}:Option{},pass};
    case Tale::flood:return {title,"floodBody",{"waitWater",60},bypass?Option{"bridge",int(std::ceil(bypass->total()-route.total()))}:Option{},{"wade",15}};
    case Tale::pilgrim:return {title,"pilgrimBody",{"protect",10},{"inspect",5},pass};
    case Tale::dragon:return {title,"dragonBody",{"shelter",25},{"rush"},stay};
    case Tale::prisoner:return {title,"prisonerBody",{"hideMan",10},{"turnIn",0,true,30},pass};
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
    if(!pick.minutes){resolve(a);return;}
    // Freeze the risky crossing roll and the quoted time before playback.
    work={};
    work.choice=a;work.label=pick.label;work.title=c.title;
    work.reward=std::max(0,pick.amount);
    work.soaked=tales.active==Tale::flood&&a==Action::back&&roll(100)<=40;
    work.minutes=pick.minutes+(work.soaked?25:0);
    work.duration=workSeconds(work.minutes);
    work.eta=(tales.active==Tale::flood&&a==Action::stop&&bypass)?
        bypass->total()+tales.delay:route.total()+tales.delay+work.minutes;
    state=Phase::activity;
}
void advanceWork(double seconds){
    if(work.ending)return;
    work.played=std::min(work.duration,work.played+seconds);
    if(work.played<work.duration)return;
    // Apply this choice exactly once. Even a landing must show the closing line.
    state=Phase::scene;
    resolve(work.choice);
    work.after=state;
    if(state==Phase::ready){
        work.ending=group?(threat==Threat::wolf?"wolvesClose":"banditsClose"):"deerClose";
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
        state=Phase::running;t.active=Tale::none;bypass.reset();
    };
    auto result=[&](const char* text){t.beat=Beat::receipt;t.message=text;};
    auto land=[&](Meeting meet,unsigned id=0){
        bag.meeting=meet;bag.actor=id;state=Phase::ready;
    };
    auto attack=[&](Threat type,int size){
        group=size;threat=type;state=Phase::ready;
    };
    if(t.beat==Beat::receipt){finish();return;}
    if(k==2&&t.beat!=Beat::trap&&t.beat!=Beat::interview&&t.beat!=Beat::reveal&&
       (t.active==Tale::cart||t.active==Tale::caravan||t.active==Tale::tracks||
        t.active==Tale::pilgrim||t.active==Tale::prisoner||t.active==Tale::herbs||
        t.beat==Beat::aid||t.beat==Beat::camp||t.beat==Beat::shop)){finish();return;}
    if(t.active!=Tale::flood||k!=1)t.delay+=pick.minutes;
    bag.delta[pick.item]+=pick.amount;
    if(t.beat==Beat::trap){if(k==0)attack(Threat::bandit,roll(3)+2);else result("escaped");return;}
    if(t.beat==Beat::aid){t.warning=true;result("warned");return;}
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
    if(t.beat==Beat::reveal){result(k?"partWays":"farewell");return;}
    switch(t.active){
    case Tale::stranger:
        if(k==2)result("escaped");
        else if(k==1&&roll(100)<=cfg.avoid)t.beat=t.secret?Beat::trap:Beat::aid;
        else if(t.secret)attack(Threat::bandit,roll(3)+2);
        else t.beat=Beat::aid;
        break;
    case Tale::snow:
        if(!k)t.beat=Beat::camp;
        else result(k==1?"torchLit":"stormOver");
        break;
    case Tale::checkpoint:{
        if(k==2){result("escaped");break;}
        bool wanted=site.bounty>0||bag.memory<0;
        bool passSpeech=k==1&&roll(100)<=speechOdds();
        bag.changed=true;bag.memory=0;
        if(k==1){
            if(passSpeech)result("cleared");
            else t.beat=Beat::interview;
        }else if(enemies(cfg.stories.side,site.owner)){
            attack(site.owner==1?Threat::imperial:Threat::stormcloak,2);
        }else if(!cfg.stories.side)result("neutralCleared");
        else if(wanted)t.beat=Beat::interview;
        else result("cleared");
        break;
    }
    case Tale::cart:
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
        if(k==1)result("hunterPaid");
        else if(t.secret)attack(Threat::wolf,3);
        else land(Meeting::deer);
        break;
    case Tale::flood:
        if(k==1){
            route=std::move(*bypass);bypass.reset();++t.revision;
            if(t.escort){t.revealAt=nextStop(6,true);if(!t.revealAt)t.escort=false;}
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
        if(k==2||(k==1&&roll(100)>cfg.avoid))land(Meeting::dragon,site.dragon);
        else result("dragonGone");
        break;
    case Tale::prisoner:
        bag.changed=true;bag.memory=k?1:-1;result(k?"caught":"hiddenMan");break;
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
