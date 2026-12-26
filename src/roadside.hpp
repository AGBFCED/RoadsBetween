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
RE::SpellItem* charitySpell(){return RE::TESForm::LookupByID<RE::SpellItem>(0xeef58);}
RE::Actor* nazeemActor(){
    auto a=RE::TESForm::LookupByID<RE::Actor>(0x1a6a4);
    return a&&!a->IsDead()&&!a->IsDisabled()&&!a->IsDeleted()&&!a->IsInCombat()?a:nullptr;
}
constexpr unsigned holdCrime(int which);
#include "road_effects.hpp"
bool canPay(Player* p,const Ledger& ledger){
    if(!validateEffects(p,ledger))return false;
    if(ledger.charity&&(!charitySpell()||!p->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant)))return false;
    for(int i=0;i<supplyCount;++i)if(int n=ledger.delta[i]){
        auto item=objectFor(i);
        if(!item||(n<0&&p->GetItemCount(item)<-n))return false;
    }
    return true;
}
void settle(Player* p,Ledger& ledger){
    applyEffects(p,ledger);
    if(ledger.changed)prisonerMemory=ledger.memory;
    if(std::exchange(ledger.charity,false)){
        auto caster=p->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant);
        caster->CastSpellImmediate(charitySpell(),true,p,1.f,false,10.f,p);
    }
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
int holdFor(Point p,double best=4.01){
    int index=-1;
    for(auto& cell:terrain::holds){
        double dx=cell.x+.5-p.x/4096.,dy=cell.y+.5-p.y/4096.;
        double d=dx*dx+dy*dy;
        if(d<best){best=d;index=cell.index;}
    }
    return index;
}
constexpr unsigned holdCrime(int which){
    constexpr unsigned crime[]={0x2816c,0x267e3,0x2816f,0x2816b,0x2816e,0x2816d,0x28170,0x29db0,0x267ea};
    return which>=0&&which<9?crime[which]:0;
}
struct District {int owner=0,bounty=0;};
District district(int which){
    constexpr unsigned holds[]={0x16769,0x1676a,0x1676b,0x1676c,0x1676d,0x1676e,0x1676f,0x16770,0x16772};
    District d;
    if(which<0||which>=9)return d;
    auto loc=RE::TESForm::LookupByID<RE::BGSLocation>(holds[which]);
    auto faction=RE::TESForm::LookupByID<RE::TESFaction>(holdCrime(which));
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
// Current map markers include plugin locations. Sample once on the game
// thread and keep plain coordinates only for the duration of route tagging.
void tagLessonSites(Plan& path,size_t first,const JourneyRules& rules){
    using M=RE::MARKER_TYPE;
    auto player=Player::GetSingleton();
    if(!player)return;
    std::vector<std::pair<Point,M>> nearby;
    for(auto& handle:player->GetPlayerRuntimeData().currentMapMarkers){
        auto ref=handle.get();
        if(!ref||ref->IsDeleted()||ref->IsDisabled()||worldOf(ref.get())!=travelWorld)continue;
        auto m=ref->extraList.GetByType<RE::ExtraMapMarker>();
        if(m&&m->mapData)nearby.emplace_back(position(ref.get()),m->mapData->type.get());
    }
    for(size_t i=first;i+1<path.steps.size();++i){
        auto& step=path.steps[i];auto& s=step.site;const auto p=step.pos;
        if(!step.halt&&!safe(step.node))continue;
        s.town=rules.mainland&&closeTo(p,terrain::town,11000);
        s.cold=rules.storm||(rules.mainland&&(p.y>59000||p.z>4800));
        s.water=s.river||s.rootBank||s.marsh;
        if(rules.mainland){
            s.water|=closeTo(p,terrain::nirnroots,6500);
            if(closeTo(p,terrain::bridges,6000)){
                for(size_t j=i;j<path.steps.size()&&path.steps[j].minutes-step.minutes<=18;j++)
                    if(closeTo(path.steps[j].pos,terrain::bridges,1500)){
                        s.bridge=s.water=true;break;
                    }
            }
            s.coast=p.y>88000&&p.z<-7000;
        }
        for(const auto& [q,marker]:nearby){
            if(std::abs(p.x-q.x)>11000||std::abs(p.y-q.y)>11000||distance(p,q)>11000)continue;
            switch(marker){
            case M::kCity:case M::kTown:case M::kSettlement:case M::kDLC02RavenRock:s.town=true;break;
            case M::kMine:case M::kSmelter:s.mine=true;break;
            case M::kNordicTower:case M::kImperialTower:case M::kFort:s.fort=true;break;
            case M::kDwemerRuin:s.dwemer=s.ruin=true;break;
            case M::kNordicRuin:s.ruin=true;break;
            case M::kLighthouse:case M::kShipwreck:s.coast=s.water=true;break;
            case M::kDocks:s.docks=s.coast=s.water=true;break;
            case M::kShrine:case M::kAltar:s.shrine=true;break;
            case M::kStable:s.stable=true;break;
            case M::kWoodMill:s.woodMill=true;break;
            case M::kImperialCamp:case M::kStormcloakCamp:
                if(enemies(rules.side,marker==M::kImperialCamp?1:2))s.hostileCamp=true;
                else s.trainingGround=true;
                break;
            default:break;
            }
        }
        if(s.town&&s.coast)s.docks=true;
    }
}
void tagRoad(Plan& road,const JourneyRules& r,size_t first=1){
    const bool mainlandRoad=travelWorld==60;
    std::array<District,9> holds{};
    if(mainlandRoad)for(int i=0;i<9;i++)holds[i]=district(i);
    for(size_t i=first;i+1<road.steps.size();i++){
        auto& step=road.steps[i];auto& s=step.site;auto p=step.pos;
        if(r.rain&&s.river&&step.walkable)step.halt=true;
        if(!step.walkable&&!step.halt&&!safe(step.node))continue;
        if(solstheim&&travelWorld==solstheim)s.shelter=closeTo(p,terrain::shelters,3500);
        if(!step.halt&&!safe(step.node))continue;
        s.isolated=!mainlandRoad||!closeTo(p,terrain::town,5200);
        if(!mainlandRoad){
            if(solstheim&&travelWorld==solstheim){
                s.crimeFaction=(solstheim&0xff000000)|0x18279;s.district=9;
                if(auto law=localLaw(9))s.bounty=law->GetCrimeGold();
            }
            continue;
        }
        s.whiterun=nearWhiterun(p);
        s.rootBank=closeTo(p,terrain::nirnroots,3800);
        int hold=holdFor(p);
        s.district=hold>=0?hold:holdFor(p,1e6);
        s.crimeFaction=holdCrime(s.district);
        if(s.district>=0)s.bounty=holds[s.district].bounty;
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
    tagLessonSites(road,first,r);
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
    auto oath=[](unsigned id){
        auto q=RE::TESForm::LookupByID<RE::TESQuest>(id);
        return q?Enlistment{q->GetCurrentStageID(),q->IsCompleted()}:Enlistment{};
    };
    auto legion=oath(0xd517a),rebellion=oath(0xe2d29);
    bool imperial=imperials&&player->IsInFaction(imperials);
    bool stormcloak=sons&&player->IsInFaction(sons);
    int current=allegiance&&(allegiance->value==1||allegiance->value==2)?int(allegiance->value):0;
    int side=imperials&&sons?civilWarSide(legion,rebellion,imperial,stormcloak,current):0;
    spdlog::info("CW01A stage {} done {} | CW01B stage {} done {} | factions {} {} | allegiance {} | verified side {}",
        legion.stage,legion.completed,rebellion.stage,rebellion.completed,imperial,stormcloak,current,side);
    return side;
}
void prepareStories(Player* player,Plan& road,Config& cfg){
    auto& r=cfg.stories;
    r.side=playerSide(player);
    r.memoryAtStart=roadMemory;r.facts.day=startDay;
    r.mainland=travelWorld==60;
    r.sample=simulate?sampleTale:0;
    r.start=startHour;r.memory=prisonerMemory;
    if(!storiesEnabled){r.suppressed=true;r.tuning.chains=false;r.sample=0;return;}
    if(!cfg.maxEncounters){r.suppressed=true;r.sample=0;}
    if(!r.sample&&!r.hasStories()&&!(r.tuning.chains&&(r.memory||r.memoryAtStart.flags||r.memoryAtStart.purse||r.memoryAtStart.sickUntil>startDay)))return;
    sampleTraveller(player,r,road);
    r.facts.flameReady=RE::TESForm::LookupByID<RE::TESNPC>(0x23aa6)!=nullptr;
    r.facts.ghostReady=RE::TESForm::LookupByID<RE::TESLevCharacter>(0x104b62)!=nullptr;
    r.facts.banditReady=cfg.bandits&&cfg.allowed[0]&&cfg.rates[0]!=0&&
        RE::TESForm::LookupByID<RE::TESLevCharacter>(0x39cfc)&&
        RE::TESForm::LookupByID<RE::TESLevCharacter>(0x3dec8)&&
        RE::TESForm::LookupByID<RE::TESLevCharacter>(0x1e770);
    auto roots=RE::TESForm::LookupByID<RE::TESQuest>(0xc9ba0);
    r.redUnlocked=roots&&roots->IsCompleted();
    r.nazeemAlive=nazeemActor()!=nullptr;
    auto maiq=RE::TESForm::LookupByID<RE::Actor>(0xba0cb);
    r.maiqAlive=maiq&&!maiq->IsDead()&&!maiq->IsDeleted();
    spdlog::info("road context side {} | NN01 {} | Nazeem {} | M'aiq {}",r.side,r.redUnlocked,r.nazeemAlive,r.maiqAlive);
    r.speech=int(std::clamp(player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kSpeech),0.f,100.f));
    r.alchemy=int(std::clamp(player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kAlchemy),0.f,100.f));
    if(r.sample){
        cfg.force=0;cfg.bandits=cfg.vanilla=false;
        r.suppressed=true;
        prepareSample(road,r);
        if(r.sample==numberOf(Tale::cart))r.stock[iron]=supplies(player)[iron];
        return;
    }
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
    if(a.ledger.meeting==Meeting::nazeem)return travelWorld==60&&nearWhiterun(a.target.pos)&&nazeemActor();
    if(!a.ledger.actor)return true;
    auto actor=RE::TESForm::LookupByID<RE::Actor>(a.ledger.actor);
    if(!actor||actor->IsDead()||!active(actor)||worldOf(actor)!=travelWorld)return false;
    double radius=a.ledger.meeting==Meeting::dragon?9000:1800;
    return distance(position(actor),a.target.pos)<radius;
}
void bridgeRoute(Session& s){
    if(travelWorld!=60&&s.tales.active!=Tale::rockfall)return;
    planBridge(s,graphFor(travelWorld),[&](Plan& tail){
        if(s.cfg.vanilla)attachVanilla(tail);
        tagRoad(tail,s.cfg.stories);
    });
}
