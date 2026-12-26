#pragma once
void expansionTest(){
    struct FakeMap {
        std::uint32_t count=1;
        float x=200,y=400;
        int changes=0;
        unsigned GetMouseCursorCount(){return count;}
        void SetMouseCursorCount(unsigned n){count=n;}
        void GetMouseState(int,float* u,float* v,unsigned* buttons){*u=x;*v=y;*buttons=1;}
        void NotifyMouseState(float u,float v,unsigned buttons){CHECK(!buttons);x=u;y=v;changes++;}
    } map;
    prompts::MapPointer mouse;
    mouse.suspend(&map);mouse.suspend(&map);
    CHECK(!map.count&&map.x<0&&map.y<0&&map.changes==1);
    map.count=1;map.x=30;mouse.suspend(&map);
    CHECK(!map.count&&map.x<0);
    mouse.restore(&map);mouse.restore(&map);
    CHECK(map.count==1&&map.x==200&&map.y==400&&map.changes==3);
    map.count=0;mouse.suspend(&map);mouse.restore(&map);CHECK(map.count==0);
    for(unsigned i=0;i<12;++i)CHECK(prompts::mouseAction(Phase::running,i)==Action::none);
    CHECK(prompts::mouseAction(Phase::scene,2)==Action::stop);
    CHECK(prompts::mouseAction(Phase::choice,1)==Action::back);
    std::puts("PASS map pointer suspension, hover release, running input filter and restoration");
    auto demo=[](Tale kind){
        Session s=scene(kind);
        s.route.steps[1].site.district=8;s.route.steps[1].site.bounty=80;
        auto& r=s.cfg.stories;r.stock[gold]=400;r.facts.skill.fill(45);
        s.tales.ledger.journal.purse=50;s.tales.ledger.journal.add(Haunted);
        if(kind==Tale::rockfall){s.bypass=s.route;s.bypass->steps.back().minutes+=10;}
        return s;
    };
    int choices=0,branches=0;
    for(int id=16;id<firstLesson;id++){
        const auto& e=adventures[id-16];
        Config c;c.stories.sample=id;c.bandits=c.vanilla=false;
        Plan tiny;tiny.steps={{road[4],0,-1},{road[5],1,-2}};
        prepareSample(tiny,c.stories);
        Session sample(std::move(tiny),c,42);sample.act(Action::accept);sample.advance(20);
        CHECK(sample.state==Phase::scene&&sample.tales.active==Tale(id)&&sample.card().body);
        for(int j=0;j<4;j++){
            auto& p=e.picks[j];if(!p.label)continue;
            ++choices;bool yes=false,no=false;
            for(int seed=1;seed<=400&&(!yes||(p.no.text&&!no));++seed){
                auto s=demo(Tale(id));s.rng.seed(seed);
                bool shrine=Tale(id)==Tale::wayShrine;
                if(shrine&&j<2){
                    choose(s,Action::accept);CHECK(s.tales.beat==Beat::more);
                    choose(s,Action::back);CHECK(s.tales.beat==Beat::opening);
                    choose(s,Action::accept);
                }else if(!shrine&&j>=2&&e.picks[3].label){
                    choose(s,Action::back);CHECK(s.tales.beat==Beat::more);
                    choose(s,Action::back);CHECK(s.tales.beat==Beat::opening);
                    choose(s,Action::back);
                }
                int k=shrine?(j<2?j:j-1):(j>=2&&e.picks[3].label?j-2:j);
                auto card=s.card();auto opt=k==0?card.first:k==1?card.second:card.third;
                CHECK(opt.label==p.label&&opt.available);
                CHECK((opt.success>=0)==bool(p.no.text));
                if(p.skill!=Check::none)CHECK(opt.success==6500);
                choose(s,k==0?Action::accept:k==1?Action::stop:Action::back);
                if(s.tales.message==p.yes.text)yes=true;
                else {CHECK(p.no.text&&s.tales.message==p.no.text);no=true;}
                if(s.state==Phase::scene)choose(s,Action::accept);
                if(s.state==Phase::running)s.advance(60);
                CHECK(s.state==Phase::ready);
                auto a=finish(s);
                CHECK(!a.count||(!a.endpoint&&validGroup(a.threat,a.ledger.battle,a.count)));
                CHECK(a.ledger.fits(s.cfg.stories.stock)&&a.ledger.journal.valid());
                CHECK(a.ledger.journal.last[id]>0&&a.ledger.count==1);
            }
            CHECK(yes&&(!p.no.text||no));branches+=1+int(no);
        }
    }
    auto s=demo(Tale::lockbox);s.cfg.stories.stock[lockpick]=0;
    CHECK(!s.card().first.available);s.act(Action::accept);CHECK(s.state==Phase::scene&&!s.tales.ledger.delta[lockpick]);
    CHECK(choices==201&&branches==257);
    s=demo(Tale::addict);s.cfg.stories.stock.fill(0);
    CHECK(!s.card().first.available&&!s.card().second.available&&s.card().third.available);
    choose(s,Action::back);choose(s,Action::accept);s.advance(60);
    auto skipped=finish(s);CHECK(skipped.ledger.delta==Bag{}&&eq(skipped.target.minutes,150));
    s=demo(Tale::addict);s.cfg.stories.stock[healing]=0;
    choose(s,Action::accept);choose(s,Action::accept);s.advance(60);
    auto given=finish(s);Bag cost{};cost[skooma]=-1;
    CHECK(given.ledger.delta==cost&&!given.ledger.charity&&eq(given.target.minutes,150));
    s=demo(Tale::wayShrine);s.tales.ledger.journal.flags=0;
    CHECK(!s.card().second.available&&s.card().third.available);
    choose(s,Action::back);choose(s,Action::accept);s.advance(60);
    auto passed=finish(s);CHECK(!passed.ledger.blessing&&eq(passed.target.minutes,150));
    s=demo(Tale::wayShrine);s.tales.ledger.journal.sickUntil=4;
    choose(s,Action::accept);choose(s,Action::stop);
    CHECK(s.tales.ledger.blessing==0xfb99b&&!s.tales.ledger.journal.sickUntil);
    s=demo(Tale::cloudburst);CHECK(eq(s.card().second.saved,-22.5));choose(s,Action::stop);choose(s,Action::accept);
    CHECK(s.tales.wet&&eq(s.tales.speed(),.8)&&eq(s.tales.arrival(150),172.5));
    s.advance(1.25);CHECK(eq(s.elapsed,72.5));
    auto early=s;early.advance(4);early.act(Action::stop);early.act(Action::accept);
    CHECK(eq(finish(early).target.minutes,122.5));
    s.advance(60);CHECK(eq(finish(s).target.minutes,172.5));
    s=demo(Tale::admirer);CHECK(eq(s.card().second.saved,15));choose(s,Action::stop);choose(s,Action::accept);
    CHECK(eq(s.tales.speed(),1.2)&&eq(s.tales.arrival(150),135));
    s.advance(1./1.2);CHECK(eq(s.elapsed,72.5));
    s.advance(60);auto fast=finish(s);CHECK(eq(fast.target.minutes,135)&&fast.ledger.delay==-15);
    s=demo(Tale::fieldMedic);CHECK(s.card().first.available&&eq(s.card().first.saved,-22.5));choose(s,Action::accept);
    CHECK(eq(s.tales.speed(),.8));
    s=demo(Tale::runeCircle);CHECK(eq(s.card().first.saved,0));
    s=demo(Tale::coldCamp);choose(s,Action::stop);
    CHECK(s.tales.timeSteps()==-1&&eq(s.tales.arrival(150),195));
    s=demo(Tale::lowHealer);
    CHECK(eq(s.card().first.saved,90-90/1.4)&&eq(s.card().second.saved,15));
    auto freeCare=s,skipCare=s;
    freeCare.cfg.stories.stock[gold]=0;
    CHECK(!freeCare.card().first.available&&freeCare.card().second.available);
    choose(freeCare,Action::stop);
    CHECK(eq(freeCare.tales.speed(),1.2)&&eq(freeCare.tales.arrival(150),140));
    freeCare.advance(60);CHECK(finish(freeCare).ledger.delta[gold]==0);
    choose(s,Action::accept);
    CHECK(eq(s.tales.speed(),1.4)&&eq(s.tales.arrival(150),70+90/1.4));
    s.advance(60);auto treated=finish(s);
    CHECK(treated.ledger.delta[gold]==-25&&eq(treated.target.minutes,70+90/1.4));
    choose(skipCare,Action::back);choose(skipCare,Action::accept);
    CHECK(eq(skipCare.tales.speed(),1.)&&skipCare.tales.delay==0);
    std::puts("PASS camp rest, paid treatment, first aid and travel without treatment");
    s=demo(Tale::maiq);s.tales.secret=false;
    s.tales.ledger.journal.add(DarkGift);
    CHECK(eq(s.card().first.saved,22.5));choose(s,Action::accept);
    CHECK(eq(s.tales.arrival(150),75+5+90));
    const auto& up=adventures[numberOf(Tale::admirer)-16].picks[1].yes;
    const auto& down=adventures[numberOf(Tale::cloudburst)-16].picks[1].yes;
    Tales pace;pace.applyPace(up,60);pace.applyPace(down,110);
    CHECK(eq(pace.extra(110),-50./6)&&eq(pace.speed(),1.)&&eq(pace.arrival(150),150-50./6));
    for(int i=0;i<6;i++)pace.applyPace(down,110);
    CHECK(eq(pace.timeFactor(),2.5)&&eq(pace.arrival(150),210-50./6));
    pace={};for(int i=0;i<6;i++)pace.applyPace(up,60);
    CHECK(eq(pace.timeFactor(),.625)&&eq(pace.arrival(150),116.25));
    std::puts("PASS free skips, shrine navigation, skooma, pace, mid-route stop, ETA and shortcuts");
    s=demo(Tale::bountyMan);s.cfg.stories.stock[gold]=79;CHECK(!s.card().first.available);
    s.cfg.stories.stock[gold]=80;choose(s,Action::accept);CHECK(s.tales.ledger.delta[gold]==-80&&s.tales.ledger.fine[8]==-80);
    s=demo(Tale::loosePurse);s.tales.ledger.journal.purse=0;
    choose(s,Action::accept);choose(s,Action::accept);
    auto amount=s.tales.ledger.journal.purse;CHECK(amount>=15&&amount<=75);
    s.act(Action::back);CHECK(!s.take()&&s.cfg.stories.memoryAtStart.purse==0);
    s=demo(Tale::sealedParcel);s.tales.secret=true;
    choose(s,Action::accept);choose(s,Action::accept);auto mid=s;
    s.advance(40);auto a=finish(s);CHECK(a.ledger.delivered&&a.ledger.delta[gold]==0&&!a.ledger.journal.has(Parcel));
    mid.act(Action::stop);mid.act(Action::accept);a=finish(mid);CHECK(a.ledger.journal.has(Contraband)&&a.ledger.delta[gold]==0);
    s=demo(Tale::checkpoint);s.tales.ledger.journal=a.ledger.journal;
    choose(s,Action::accept);CHECK(s.tales.ledger.confiscated&&s.tales.ledger.fine[8]==40&&!s.tales.ledger.journal.has(Parcel));
    s=demo(Tale::checkpoint);s.tales.ledger.journal.add(Seal);choose(s,Action::accept);
    CHECK(!s.tales.ledger.journal.has(Seal)&&s.tales.ledger.delay==0);
    s=demo(Tale::lostHiker);choose(s,Action::accept);s.advance(40);a=finish(s);
    CHECK(a.ledger.journal.has(Ally)&&a.ledger.delta[gold]==0&&s.tales.allowance==-1);
    Config c;c.chance=100;c.stories.memoryAtStart=a.ledger.journal;
    c.stories.allow[73]=true;c.stories.rates[73]=100;c.stories.facts.day=15;
    s=begin(c);s.advance(30);CHECK(s.tales.active==Tale::oldFriend);
    choose(s,Action::accept);CHECK(!s.tales.ledger.journal.has(Ally)&&!s.group);
    s=demo(Tale::cart);choose(s,Action::stop);a=finish(s);CHECK(a.ledger.journal.has(Revenge));
    s=demo(Tale::tradeDebt);s.tales.ledger.journal=a.ledger.journal;
    choose(s,Action::back);a=finish(s);CHECK(!a.ledger.journal.has(Revenge)&&a.threat==Threat::mercenary);
    s=demo(Tale::kinRing);s.tales.ledger.journal.add(Family);choose(s,Action::accept);
    CHECK(!s.tales.ledger.journal.has(Family)&&s.tales.ledger.charity);
    s=demo(Tale::fieldMedic);
    s.tales.ledger.journal.sickUntil=.5f;CHECK(s.card().first.success==5500);
    s.cfg.stories.facts.day=1;CHECK(s.card().first.success==6500);
    s=demo(Tale::whispers);s.tales.ledger.journal.flags=Stone;
    choose(s,Action::stop);CHECK(s.tales.ledger.journal.flags==Haunted);
    s=demo(Tale::shadeHunt);choose(s,Action::stop);CHECK(s.tales.ledger.journal.flags==DarkGift);
    s=demo(Tale::wayShrine);s.tales.ledger.journal.flags=DarkGift;
    CHECK(eq(s.tales.speed(),.8)&&eq(s.tales.arrival(150),187.5));
    choose(s,Action::stop);CHECK(!s.tales.ledger.journal.flags);
    CHECK(eq(s.tales.speed(),1.)&&eq(s.tales.arrival(150),180));
    RoadMemory m;m.last[18]=10;
    Tuning tuning;CHECK(!ready(18,tuning,m,12.99)&&ready(18,tuning,m,13));
    CHECK(weight(18,tuning,m,13)*2==weight(18,tuning,m,18));
    tuning.hours[18]=0;CHECK(ready(18,tuning,m,10));
    tuning.chains=false;CHECK(!ready(76,tuning,m,90));
    tuning.weights[3]=0;CHECK(!weight(18,tuning,m,13));
    Config locks;locks.chance=100;locks.stories.facts.day=12;
    locks.stories.memoryAtStart.last[firstAttack]=10;
    auto blocked=begin(locks);blocked.advance(30);CHECK(blocked.state==Phase::ready);
    locks.stories.facts.day=13;
    auto released=begin(locks);released.advance(30);CHECK(released.state==Phase::choice);
    locks.stories.facts.day=11;locks.vanillaChance=100;
    locks.stories.memoryAtStart.last[vanillaEvent]=10;
    auto we=begin(locks);we.route.steps[1].trigger=42;we.advance(30);CHECK(we.state==Phase::ready);
    locks.stories.tuning.hours[vanillaEvent]=0;
    we=begin(locks);we.route.steps[1].trigger=42;we.advance(30);CHECK(we.state==Phase::choice&&we.vanilla);
    m.last[30]=NAN;CHECK(!m.valid());
    auto r=JourneyRules{};r.allow.fill(true);Site site{};
    Tales t;CHECK(!t.eligible(Tale::richMark,r,site,true,6,50));
    r.stock[gold]=10000;CHECK(t.eligible(Tale::richMark,r,site,true,6,50));
    CHECK(!t.eligible(Tale::richMark,r,site,false,6,50));
    r.facts.vampire=true;CHECK(!t.eligible(Tale::sunHunters,r,site,true,6,50));
    r.facts.dawn=true;CHECK(t.eligible(Tale::sunHunters,r,site,true,6,50));
    std::printf("PASS 65 new stories, %d choices, %d outcomes, fees, cooldowns, chaining and cancellation\n",choices,branches);
}
