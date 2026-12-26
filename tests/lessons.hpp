#pragma once
void lessonTest(){
    LegacyRoadMemory old{};
    old.flags=Parcel|Family;old.purse=50;old.sickUntil=99;
    for(int i=1;i<=90;++i)old.last[i]=float(i);
    auto journal=migrate(old);
    CHECK(journal.valid()&&journal.flags==old.flags&&journal.purse==50&&journal.sickUntil==99);
    for(int i=1;i<=90;++i)CHECK(journal.last[menuIndex(i)]==i);
    CHECK(journal.last[firstAttack]==81&&journal.last[vanillaEvent]==90);
    CHECK(lessonExperience(50,200,5)==10&&lessonExperience(99,200,10)==20);
    CHECK(lessonExperience(100,200,5)==0&&lessonExperience(50,NAN,5)==0&&lessonExperience(50,200,0)==0);
    int endings=0,fights=0,timed=0,skills[19][11]{};
    for(int n=1;n<=36;++n){
        int id=menuIndex(n+90);
        CHECK(id==firstLesson+n-1&&!journal.last[id]);
        auto& event=adventures[id-16];
        CHECK(event.gate==Gate::lesson&&event.grade==(n>27));
        Config cfg;
        cfg.bandits=cfg.vanilla=false;
        auto& r=cfg.stories;
        r.tuning.chains=false;r.facts.day=10;r.facts.skill.fill(45);
        r.allow[id]=true;r.rates[id]=100;r.clear=true;
        r.facts.flameReady=r.facts.ghostReady=r.facts.banditReady=true;
        auto route=fixture();
        auto& site=route.steps[1].site;
        site.district=8;site.crimeFaction=0x267ea;
        site.forest=n!=4;site.town=site.woodMill=site.cold=site.water=site.docks=site.bridge=true;
        site.road=site.grave=site.army=site.camp=site.shelter=site.isolated=true;
        site.fort=site.mine=site.shrine=site.ruin=site.coast=site.dwemer=true;
        site.pass=n==13||n==29;
        int hour=0;
        while(hour<24&&!lessonSite(n,site,r.facts,hour,true,0))hour++;
        CHECK(hour<24);
        r.start=(hour+23)%24;
        auto sample=scene(Tale(id));choose(sample,Action::accept);
        for(int earned:sample.tales.ledger.earnedBasis)CHECK(!earned);
        if(event.combat)CHECK(!Tales{}.eligible(Tale(id),r,site,false,60,90));
        for(int k=0;k<3;k++){
            auto& opt=event.picks[k];
            CHECK(opt.label);
            timed+=opt.minutes>0;
            for(int bad=0;bad<=int(opt.no.text!=nullptr);++bad){
                bool tested=false;
                for(int seed=1;seed<200&&!tested;++seed){
                    Session s(route,cfg,seed);s.act(Action::accept);s.advance(20);
                    CHECK(s.state==Phase::scene&&s.tales.active==Tale(id));
                    CHECK(illustrations::select(s)==108+n);
                    s.tales.insight=true;
                    auto c=s.card();auto choice=k==0?c.first:k==1?c.second:c.third;
                    CHECK(choice.success==(opt.no.text?6500:-1));
                    choose(s,k==0?Action::accept:k==1?Action::stop:Action::back);
                    auto& out=bad?opt.no:opt.yes;
                    if(s.tales.message!=out.text)continue;
                    tested=true;++endings;
                    int minutes=opt.minutes,xp=0;
                    for(auto e:out.ops)if(e.op==Change::delayBy)minutes+=e.amount;
                    for(int i=1;i<int(Check::count);++i){
                        auto& ledger=s.tales.ledger;
                        CHECK(!ledger.training[i]);
                        if(int amount=ledger.earnedBasis[i]){
                            CHECK(!xp&&amount%100==0);
                            xp=amount/100;CHECK(xp<=10);skills[i][xp]++;
                        }
                    }
                    CHECK(xp==(bad||k==2?0:n>27?10:opt.no.text?5:3));
                    bool combat=bad&&event.combat;
                    if(combat){CHECK(s.state==Phase::ready);++fights;}
                    else{CHECK(s.state==Phase::running);s.advance(100);}
                    auto a=finish(s);
                    CHECK(a.endpoint==!combat&&a.ledger.journal.last[id]>0&&s.tales.delay==minutes);
                    CHECK(a.ledger.fine[8]==((n==8||n==33)&&!k&&bad?40:0));
                    CHECK(!a.ledger.delta[gold]);
                    CHECK(a.ledger.delta[amethyst]==(n==8&&!k&&!bad));
                    CHECK(a.ledger.delta[bloom]==(n==36&&!k&&!bad?2:0));
                    if(combat){
                        CHECK(validGroup(a.threat,a.ledger.battle,a.count));
                        CHECK(a.threat==(n==14?Threat::flame:n==7||n==28?Threat::bandit:Threat::ghost));
                    }
                }
                CHECK(tested);
            }
        }
    }
    for(int i=1;i<int(Check::count);++i)CHECK(skills[i][3]==1&&skills[i][5]==2&&skills[i][10]==1);
    CHECK(endings==162&&fights==10&&timed==78);
    for(int rate:{-1,0,50,100,200}){
        Config c;c.bandits=c.vanilla=false;
        auto& r=c.stories;r.tuning.lessonXP=rate>=0;r.tuning.lessonRate=rate<0?100:rate;
        r.start=9;r.allow[firstLesson]=true;r.rates[firstLesson]=100;
        auto s=begin(c);s.route.steps[1].site.army=true;s.advance(20);
        choose(s,Action::accept);CHECK(s.state==Phase::running);
        CHECK(s.tales.ledger.earnedBasis[int(Check::light)]==3*std::max(0,rate));
        auto cancel=s;cancel.act(Action::back);CHECK(!cancel.take());
        s.act(Action::stop);s.act(Action::accept);auto a=finish(s);
        CHECK(!a.endpoint&&a.ledger.earnedBasis[int(Check::light)]==3*std::max(0,rate));
    }
    std::puts("PASS 36 lessons at live selection gates, 108 choices, 78 timers, 162 endings, 10 fights, 18 skill payouts, XP toggle, cancellation, migration");
}
