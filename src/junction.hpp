// Included in Session. Only the copied ledger is mutated before a landing.
int localFine()const{
    auto& s=route.steps[last].site;
    return std::max(0,s.bounty+(s.district>=0&&s.district<10?tales.ledger.fine[s.district]:0));
}
void markStory(int n){
    auto& r=cfg.stories;
    tales.ledger.journal.last[n]=float(std::max(.00001,r.facts.day+(elapsed+tales.extra(elapsed))/1440.));
}
bool canChoose(const Outcome& branch)const{
    for(auto e:branch.ops){
        if(e.op==Change::item&&e.amount<0&&stock(Supply(e.item))<-e.amount)return false;
        if(e.op==Change::pay&&(localFine()<=0||stock(gold)<localFine()))return false;
        if(e.op==Change::refund&&stock(gold)<tales.ledger.journal.purse)return false;
        if(e.op==Change::cleanse&&tales.active==Tale::wayShrine&&!tales.ledger.journal.has(Stone|Haunted|DarkGift))return false;
        if(e.op==Change::reroute&&!bypass)return false;
    }
    return true;
}
bool fever()const{
    return tales.ledger.journal.sickUntil>cfg.stories.facts.day+(elapsed+tales.extra(elapsed))/1440.;
}
Card adventureCard()const{
    int id=numberOf(tales.active);
    auto& entry=adventures[id-16];
    auto option=[&](int i){
        auto& p=entry.picks[i];
        Option opt{p.label,p.minutes};
        if(!p.label)return opt;
        if(tales.active==Tale::shadeHunt&&i==2&&!showcase&&
           (last+1==route.steps.size()||!route.battleSite(route.steps[last].node)))return Option{};
        opt.available=canChoose(p.yes)&&canChoose(p.no);
        if(p.skill!=Check::none)opt.success=100*std::clamp(cfg.stories.facts.skill[int(p.skill)]+20-(fever()?10:0),5,95);
        else if(p.fixed>=0)opt.success=p.fixed*100;
        // Quote only a guaranteed pace change. Never reveal a pending roll.
        auto factor=[&](const Outcome& branch){
            auto after=tales;
            after.applyPace(branch,elapsed);
            return after.timeFactor();
        };
        double yes=factor(p.yes);
        if(!p.no.text||yes==factor(p.no))
            opt.saved=(route.total()-elapsed)*(tales.timeFactor()-yes);
        for(auto e:p.yes.ops){
            if(e.op==Change::reroute&&bypass)
                opt.minutes=std::max(1,int(std::ceil(tales.arrival(bypass->total())-tales.arrival(route.total()))));
        }
        return opt;
    };
    if(tales.active==Tale::wayShrine){
        if(tales.beat==Beat::more)return {taleNames[id],entry.body,option(0),option(1),{"roadReturn"}};
        return {taleNames[id],entry.body,{"roadPray"},option(2),option(3)};
    }
    if(tales.beat==Beat::more)return {taleNames[id],entry.body,option(2),option(3),{"roadReturn"}};
    return {taleNames[id],entry.body,option(0),option(1),entry.picks[3].label?Option{"moreRoad"}:option(2)};
}
void adventureSelect(Action a,const Option& pick){
    auto& t=tales;
    auto& entry=adventures[numberOf(t.active)-16];
    int k=a==Action::accept?0:a==Action::stop?1:2;
    if(t.active==Tale::wayShrine){
        if(t.beat==Beat::opening&&k==0){t.beat=Beat::more;return;}
        if(t.beat==Beat::more&&k==2){t.beat=Beat::opening;return;}
        t.chosen=t.beat==Beat::more?k:k+1;
    }else{
        if(k==2&&entry.picks[3].label){
            t.beat=t.beat==Beat::more?Beat::opening:Beat::more;
            return;
        }
        t.chosen=k+(t.beat==Beat::more?2:0);
    }
    auto& p=entry.picks[t.chosen];
    if(entry.gate==Gate::lesson&&!pick.minutes){
        t.outcome=nullptr;t.message=nullptr;t.active=Tale::none;state=Phase::running;bypass.reset();return;
    }
    t.outcome=pick.success<0||roll(10000)<=pick.success?&p.yes:&p.no;
    int minutes=pick.minutes;
    auto forecast=t;
    forecast.applyPace(*t.outcome,elapsed);
    double eta=forecast.arrival(route.total())+pick.minutes;
    for(auto e:t.outcome->ops){
        if(e.op==Change::delayBy){minutes+=e.amount;eta+=e.amount;}
        if(e.op==Change::slow){minutes+=25;eta+=25;}
        if(e.op==Change::reroute)eta=forecast.arrival(bypass->total());
    }
    if(!minutes){adventureResolve();return;}
    work={};work.choice=a;work.label=p.label;work.title=taleNames[numberOf(t.active)];
    work.minutes=minutes;work.duration=workSeconds(minutes);work.eta=eta;state=Phase::activity;
}
void useBypass(){
    route=std::move(*bypass);bypass.reset();++tales.revision;
    if(tales.escort){tales.revealAt=nextStop(6,true);if(!tales.revealAt)tales.escort=false;}
}
void adventureResolve(){
    auto& t=tales;auto& b=t.ledger;auto& j=b.journal;
    auto& pick=adventures[numberOf(t.active)-16].picks[t.chosen];
    auto& site=route.steps[last].site;
    int district=site.district;
    auto addFine=[&](int sum){if(district>=0&&district<10)b.fine[district]+=sum;};
    auto fight=[&](Threat kind){threat=kind;int i=typeIndex(kind);group=minGroup[i]+roll(maxGroup[i]-minGroup[i]+1)-1;state=Phase::ready;};
    if(numberOf(t.active)<firstLesson&&pick.skill!=Check::none&&t.outcome==&pick.yes)b.training[int(pick.skill)]+=t.insight?2:1;
    t.delay+=pick.minutes;
    t.applyPace(*t.outcome,elapsed);
    t.message=t.outcome->text;t.beat=Beat::receipt;
    if(t.active==Tale::tradeDebt)j.drop(Revenge);
    if(t.active==Tale::oldFriend)j.drop(Ally);
    if(t.active==Tale::diceAgain)j.drop(Rematch);
    if(t.active==Tale::kinRing&&t.chosen!=2)j.drop(Family|KinReady);
    for(auto e:t.outcome->ops){
        using enum Change;
        switch(e.op){
        case delayBy:t.delay+=e.amount;break;
        case fireSpirit:fight(Threat::flame);break;
        case practice:
            if(!showcase&&cfg.stories.tuning.lessonXP)b.earnedBasis[e.item]+=e.amount*cfg.stories.tuning.lessonRate;
            break;
        case item:b.delta[e.item]+=e.amount;break;
        case escort:j.add(Ally);t.shiftLimit(-1);break;
        case quiet:t.shiftLimit(-1);break;
        case lively:t.shiftLimit(1);break;
        case loot:{
            constexpr Supply pool[]={bread,healing,soul,ingot};
            auto v=pool[roll(4)-1];b.delta[v]+=v==soul?1:2;break;
        }
        case stone:if(!j.has(Haunted|DarkGift))j.add(Stone);break;
        case bandits:fight(Threat::bandit);break;
        case stolen:t.shiftLimit(-1);break;
        case purse:j.purse=(29+roll(121))/2;b.delta[gold]+=j.purse;break;
        case charity:b.charity=true;break;
        case arkay:b.blessing=0xfb994;break;
        case gem:++b.delta[soul];break;
        case ghost:fight(Threat::ghost);break;
        case slow:t.delay+=25;break;
        case warn:t.warning=true;break;
        case insight:t.insight=true;break;
        case danger:t.nextRisk=1;break;
        case safe:t.nextRisk=-1;break;
        case duel:fight(Threat::duelist);break;
        case reroute:useBypass();break;
        case drenched:t.wet=true;break;
        case campLead:t.campLead=true;break;
        case land:state=Phase::ready;break;
        case pay:{int sum=localFine();addFine(-sum);b.delta[gold]-=sum;break;}
        case discount:addFine(-std::min(50,localFine()));break;
        case hunters:fight(Threat::mercenary);break;
        case fine:addFine(40);break;
        case parcel:j.add(Parcel);if(t.secret)j.add(Contraband);break;
        case forged:j.add(Forged);break;
        case talos:b.blessing=0xfb99a;break;
        case thalmor:fight(Threat::thalmor);break;
        case clue:b.clue=true;t.warning=true;break;
        case kyne:b.blessing=0xfb997;break;
        case zenithar:b.blessing=0xfb99b;break;
        case infection:
            b.exposure=true;
            j.sickUntil=float(cfg.stories.facts.day+(elapsed+t.extra(elapsed))/1440.+.5);
            break;
        case inspect:if(cfg.stories.facts.beast)fight(Threat::silver);break;
        case spider:fight(Threat::spider);break;
        case bear:fight(Threat::bear);break;
        case passSeal:j.add(Seal);break;
        case dawn:fight(Threat::dawn);break;
        case silver:fight(Threat::silver);break;
        case refund:b.delta[gold]-=j.purse;j.purse=0;break;
        case keep:j.purse=0;break;
        case curse:j.drop(Stone);j.add(Haunted);break;
        case rematch:j.add(Rematch);break;
        case ring:j.add(Family);break;
        default:break; // Narrative outcomes without a resource or state change.
        }
    }
    if(b.blessing&&t.active==Tale::wayShrine&&t.chosen<2)j.sickUntil=0;
    t.outcome=nullptr;
}
