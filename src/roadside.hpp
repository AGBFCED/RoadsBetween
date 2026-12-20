// Runtime inputs are sampled on the game thread; the map renderer never reads actors.
RE::TESBoundObject* objectFor(int index){
    auto form=RE::TESForm::LookupByID(itemIDs[index]);
    return form?form->As<RE::TESBoundObject>():nullptr;
}
Bag supplies(Player* p){
    Bag b{};
    for(int i=0;i<supplyCount;++i)if(auto item=objectFor(i))b[i]=std::max(0,p->GetItemCount(item));
    return b;
}
bool canPay(Player* p,const Ledger& ledger){
    for(int i=0;i<supplyCount;++i)if(int n=ledger.delta[i]){
        auto item=objectFor(i);
        if(!item||(n<0&&p->GetItemCount(item)<-n))return false;
    }
    return true;
}
void settle(Player* p,Ledger& ledger){
    if(ledger.changed)prisonerMemory=ledger.memory;
    for(int i=0;i<supplyCount;++i)if(int n=std::exchange(ledger.delta[i],0)){
        auto item=objectFor(i);
        if(!item)continue;
        if(n<0)p->RemoveItem(item,-n,RE::ITEM_REMOVE_REASON::kRemove,nullptr,nullptr);
        else p->AddObjectToContainer(item,nullptr,n,nullptr);
        spdlog::info("session {} road supplies {:X} {:+}",serial,itemIDs[i],n);
    }
}
template<size_t N>
bool closeTo(Point p,const Point (&sites)[N],double radius,bool flat=false){
    for(const auto& q:sites){
        if(std::abs(q.x-p.x)>radius||std::abs(q.y-p.y)>radius)continue;
        if(flat?std::hypot(q.x-p.x,q.y-p.y)<=radius:distance(p,q)<=radius)return true;
    }
    return false;
}
int holdFor(Point p){
    double best=4.01;int index=-1;
    for(auto& cell:terrain::holds){
        double dx=cell.x+.5-p.x/4096.,dy=cell.y+.5-p.y/4096.;
        double d=dx*dx+dy*dy;
        if(d<best){best=d;index=cell.index;}
    }
    return index;
}
struct District {int owner=0,bounty=0;};
District district(int which){
    constexpr unsigned holds[]={0x16769,0x1676a,0x1676b,0x1676c,0x1676d,0x1676e,0x1676f,0x16770,0x16772};
    constexpr unsigned crime[]={0x2816c,0x267e3,0x2816f,0x2816b,0x2816e,0x2816d,0x28170,0x29db0,0x267ea};
    District d;
    if(which<0||which>=9)return d;
    auto loc=RE::TESForm::LookupByID<RE::BGSLocation>(holds[which]);
    auto faction=RE::TESForm::LookupByID<RE::TESFaction>(crime[which]);
    if(loc&&faction){
        for(auto& k:loc->keywordData)if(k.keyword&&k.keyword->GetFormID()==0x2a456&&(k.data==1||k.data==2))d.owner=int(k.data);
        d.bounty=faction->GetCrimeGold();
    }
    return d;
}
bool isDragonActor(RE::Actor* a){
    auto race=a->GetRace();
    return race&&(race->GetFormID()==0x12e82||race->GetFormID()==0x1052a3||
        std::string_view(race->formEditorID.c_str()).find("DragonRace")!=std::string_view::npos);
}
void tagRoad(Plan& road,const JourneyRules& r,size_t first=1){
    const bool mainlandRoad=travelWorld==60;
    std::array<District,9> holds{};
    if(r.war&&mainlandRoad)for(int i=0;i<9;i++)holds[i]=district(i);
    for(size_t i=first;i+1<road.steps.size();i++){
        auto& step=road.steps[i];auto& s=step.site;auto p=step.pos;
        if(r.rain&&s.river&&step.walkable)step.halt=true;
        if(!step.walkable&&!step.halt&&!safe(step.node))continue;
        if(solstheim&&travelWorld==solstheim)s.shelter=closeTo(p,terrain::shelters,3500);
        if(!step.halt&&!safe(step.node))continue;
        s.isolated=!mainlandRoad||!closeTo(p,terrain::town,5200);
        if(!mainlandRoad)continue;
        int hold=holdFor(p);
        s.forest=closeTo(p,terrain::wood,4600,true);
        s.grave=closeTo(p,terrain::graves,8500);
        s.army=closeTo(p,terrain::army,16000);
        s.marsh=closeTo(p,terrain::marsh,7000);
        s.camp=closeTo(p,terrain::camps,11000);
        s.pass=(hold==2||hold==4||(p.y>50000&&p.x>8000&&p.x<125000))&&p.z>-10800;
        if(hold>=0){s.owner=holds[hold].owner;s.bounty=holds[hold].bounty;}
        // A bridge marks a crossing even when there are no submerged triangles.
        if(r.rain&&s.road&&closeTo(p,terrain::bridges,4600)){
            for(size_t j=i+1;j<road.steps.size()&&road.steps[j].minutes-step.minutes<14;j++){
                if(closeTo(road.steps[j].pos,terrain::bridges,1200)){s.river=true;s.crossing=road.steps[j].pos;break;}
            }
        }
    }
    auto nearest=[&](RE::Actor* actor,double radius,unsigned Site::* field){
        if(!actor||actor->IsDead()||!active(actor)||worldOf(actor)!=travelWorld)return;
        auto p=position(actor);Step* candidate=nullptr;
        for(size_t j=first;j+1<road.steps.size();j++){
            auto& step=road.steps[j];
            if(!step.walkable||step.trigger||step.minutes<5||road.total()-step.minutes<5)continue;
            if(field==&Site::guard&&!step.site.road)continue;
            auto d=distance(step.pos,p);
            if(d<radius&&std::abs(step.pos.z-p.z)<(field==&Site::dragon?5500:500)){radius=d;candidate=&step;}
        }
        if(candidate){
            candidate->site.*field=actor->GetFormID();
            if(field!=&Site::guard)candidate->halt=true;
            else if(mainlandRoad&&candidate->site.road){
                int h=holdFor(candidate->pos);
                if(h>=0&&holds[h].owner){
                    candidate->site.owner=holds[h].owner;
                    candidate->site.bounty=holds[h].bounty;
                    candidate->halt=true;
                }
            }
        }
    };
    for(unsigned id:{0x74340u,0x74345u,0x7434au})
        nearest(RE::TESForm::LookupByID<RE::Actor>(id),1450,&Site::merchant);
    auto dragons=RE::TESForm::LookupByID<RE::TESGlobal>(0x9f24f);
    if(auto processes=RE::ProcessLists::GetSingleton()){
        processes->ForAllActors([&](RE::Actor* a){
            if(a&&a!=Player::GetSingleton()&&a->Is3DLoaded()){
                if(dragons&&dragons->value>0&&isDragonActor(a))nearest(a,8500,&Site::dragon);
                else if(r.war&&a->IsGuard())nearest(a,950,&Site::guard);
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
}
int playerSide(Player* player){
    auto imperials=RE::TESForm::LookupByID<RE::TESFaction>(0x2bf9a);
    auto sons=RE::TESForm::LookupByID<RE::TESFaction>(0x2bf9b);
    auto allegiance=RE::TESForm::LookupByID<RE::TESGlobal>(0x23a43);
    int tie=allegiance&&(allegiance->value==1||allegiance->value==2)?int(allegiance->value):0;
    return civilWarSide(imperials&&player->IsInFaction(imperials),sons&&player->IsInFaction(sons),tie);
}
void prepareStories(Player* player,Plan& road,Config& cfg){
    auto& r=cfg.stories;
    r.sample=simulate?sampleTale:0;
    if(!storiesEnabled||cfg.maxEncounters==0){r.suppressed=true;r.sample=0;return;}
    if(!r.sample&&!r.hasStories())return;
    r.side=playerSide(player);
    if(auto ingot=objectFor(iron)){
        int value=ingot->GetGoldValue();
        if(value>=0&&value<=1000000)r.ironValue=value;
    }
    spdlog::info("road context player side {} | iron value {}",r.side,r.ironValue);
    r.speech=int(std::clamp(player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kSpeech),0.f,100.f));
    r.alchemy=int(std::clamp(player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kAlchemy),0.f,100.f));
    if(r.sample){
        cfg.force=0;cfg.bandits=cfg.vanilla=false;
        r.suppressed=true;
        prepareSample(road,r);
        if(r.sample==numberOf(Tale::cart))r.stock[iron]=supplies(player)[iron];
        return;
    }
    r.start=startHour;r.memory=prisonerMemory;
    r.stock=supplies(player);
    auto war=RE::TESForm::LookupByID<RE::TESQuest>(0x19e53);
    r.war=war&&war->IsRunning()&&!war->IsCompleted();
    if(auto sky=RE::Sky::GetSingleton();sky&&sky->currentWeather){
        auto weather=sky->currentWeather;
        r.clear=weather->data.flags.any(RE::TESWeather::WeatherDataFlag::kPleasant);
        // SkyrimStormSnow and SkyrimStormRain use wind speeds 178 and 50.
        auto wind=weather->data.windSpeed;
        r.storm=sky->IsSnowing()&&wind>=120&&sky->currentWeatherPct>=.5f;
        r.rain=sky->IsRaining()&&wind>=50&&sky->currentWeatherPct>=.5f;
        r.ash=solstheim&&travelWorld==solstheim&&weather->GetFormID()==((solstheim&0xff000000)|0x32336);
    }
    tagRoad(road,r);
}
bool contactValid(const Arrival& a){
    if(!a.ledger.actor)return true;
    auto actor=RE::TESForm::LookupByID<RE::Actor>(a.ledger.actor);
    if(!actor||actor->IsDead()||!active(actor)||worldOf(actor)!=travelWorld)return false;
    double radius=a.ledger.meeting==Meeting::dragon?9000:1800;
    return distance(position(actor),a.target.pos)<radius;
}
void bridgeRoute(Session& s){
    if(travelWorld!=60)return;
    planBridge(s,graphFor(travelWorld),[&](Plan& tail){
        if(s.cfg.vanilla)attachVanilla(tail);
        tagRoad(tail,s.cfg.stories);
    });
}
