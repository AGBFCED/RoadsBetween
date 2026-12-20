#include "registry.hpp"
unsigned worldOf(Ref* ref){
    auto w=ref?ref->GetWorldspace():nullptr;
    if(w)return w->GetFormID();
    return ref?catalog.worldOf(ref->GetFormID()):0;
}
unsigned gateFor(unsigned id){
    switch(id){
        case 0x1A26F:return 0xE732C;
        case 0x1691D:return 0xE732D;
        case 0x16BB4:return 0xE732E;
        case 0x37EDF:return 0xE7330;
        case 0x16D71:return 0xE7396;
        default:return 0;
    }
}
Ref* lookup(unsigned id){return RE::TESForm::LookupByID<Ref>(id);}
bool active(Ref* ref){
    return ref&&!ref->IsDisabled()&&!ref->IsDeleted()&&worldOf(ref);
}
Ref* resolveArrival(Ref* marker){
    unsigned w=worldOf(marker);
    if(auto id=gateFor(w))return lookup(id);
    if(!w)return nullptr;
    auto landing=marker->GetLinkedRef(nullptr);
    if(active(landing)&&landing->GetBaseObject()&&landing->GetBaseObject()->GetFormID()==0x34&&worldOf(landing)==w)
        return landing;
    return marker;
}
unsigned routeParent(unsigned id){
    auto w=RE::TESForm::LookupByID<RE::TESWorldSpace>(id);
    if(w&&w->parentWorld&&w->parentUseFlags.any(RE::TESWorldSpace::ParentUseFlag::kUseLandData))
        return w->parentWorld->GetFormID();
    return id;
}
unsigned arrivalWorld=0;
bool inVehicle(Player* p){
    return p&&(p->IsOnMount()||p->AsActorState()->GetSitSleepState()!=RE::SIT_SLEEP_STATE::kNormal);
}
bool eligible(Player* p){
    return p&&worldOf(p)&&p->GetParentCell()&&!p->GetParentCell()->IsInteriorCell()&&
        !inVehicle(p)&&!p->IsDead()&&!p->IsInCombat()&&!p->IsOverEncumbered()&&
        !p->IsInKillMove()&&!p->AsActorState()->IsSwimming()&&RE::ControlMap::GetSingleton()->IsMovementControlsEnabled();
}
bool discovered(Ref* ref){
    auto ex=ref ? ref->extraList.GetByType<RE::ExtraMapMarker>():nullptr;
    using Flags=RE::MapMarkerData::Flag;
    return ex && ex->mapData && ex->mapData->flags.all(Flags::kVisible,Flags::kCanTravelTo);
}
bool recheck(double tolerance) {
    auto p=Player::GetSingleton();
    auto cal=RE::Calendar::GetSingleton();
    return eligible(p)&&worldOf(p)==originWorld&&distance(position(p),origin)<100&&
        discovered(lookup(destID))&&active(lookup(anchorID))&&worldOf(lookup(anchorID))==arrivalWorld&&
        cal&&cal->timeScale&&cal->GetTimescale()>0&&
        std::abs(cal->GetDaysPassed()-startDay)*1440<tolerance;
}
using ScriptObject=RE::BSTSmartPointer<RE::BSScript::Object>;
ScriptObject triggerScript(Ref* ref){
    auto vm=VM::GetSingleton();
    ScriptObject script;
    if(vm&&ref){
        auto handle=vm->GetObjectHandlePolicy()->GetHandleForObject(ref->GetFormType(),ref);
        vm->FindBoundObject(handle,"WETriggerScript",script);
    }
    return script;
}
bool validTrigger(Ref* r){
    if(!active(r)||!r->GetBaseObject()||worldOf(r)!=travelWorld)return false;
    auto base=r->GetBaseObject()->GetFormID();
    return base==0x4a5ee||base==0x9c152||(travelWorld==solstheim&&
           ((base&0xffffff)==0x1aa28||(base&0xffffff)==0x1aa29));
}
void attachVanilla(Plan& route){
    std::vector<Trigger> triggers;
    int dormant=0,off=0,inactive=0;
    auto collect=[&](unsigned id){
        auto ref=lookup(id);
        if(ref&&(ref->IsDeleted()||ref->IsDisabled())){++inactive;return;}
        if(validTrigger(ref)){
            auto script=triggerScript(ref);
            if(script&&script->currentState=="Off"){++off;return;}
            triggers.push_back({id,position(ref)});
        }else if(auto record=catalog.events.find(id);record!=catalog.events.end()&&record->second.world==travelWorld){
            auto& e=record->second;
            auto base=e.base&0xffffff;
            if(base!=0x4a5ee&&base!=0x9c152&&base!=0x1aa28&&base!=0x1aa29)return;
            ++dormant;triggers.push_back({id,e.pos});
        }
    };
    if(travelWorld==60)for(auto id:baseEvents)collect(id);
    else if(travelWorld==solstheim)for(auto id:islandEvents)collect((solstheim&0xff000000)|id);
    bindEvents(route,triggers);
    spdlog::info("WETrigger candidates {} cached {} off {} inactive {}",triggers.size(),dormant,off,inactive);
}
#include "roadside.hpp"
bool reject(const char* reason){
    diagnostic=tr(reason);
    if(enabled&&blockFallback)diagnostic=tr("blockedFallback")+"  "+diagnostic;
    spdlog::info("{}: {}",enabled&&blockFallback?"blocked":"original travel",diagnostic);
    return false;
}
RoadStory roadStory(Player* player,double day){
    auto data=RE::TESDataHandler::GetSingleton();
    RoadStory story;
    if(!data||!player)return story;
    auto global=[&](unsigned local,const char* master){
        auto g=data->LookupForm<RE::TESGlobal>(local,master);
        return g&&std::isfinite(g->value)?g->value:-1.f;
    };
    story.enabled=global(0xb8ec1,"Skyrim.esm")==1; // WEEnabled
    story.level=player->GetLevel();
    story.today=day;
    // DLC2WE09: MQ105, DLC2MQ06, level or Solstheim, DLC2WE09Chance.
    if(solstheim){
        auto voice=data->LookupForm<RE::TESQuest>(0x242ba,"Skyrim.esm");
        auto miraak=data->LookupForm<RE::TESQuest>(0x179d7,"Dragonborn.esm");
        auto cultists=data->LookupForm<RE::TESQuest>(0x331c0,"Dragonborn.esm");
        if(voice&&miraak&&cultists&&!cultists->IsRunning()){
            story.voiceStage=voice->GetCurrentStageID();
            story.miraakStage=miraak->GetCurrentStageID();
            story.island=travelWorld==solstheim;
            story.cultistChance=int(std::clamp(global(0x33c24,"Dragonborn.esm"),0.f,100.f));
        }
    }
    // DLC1WE07 and its DLC1WESpecialAttacks parent.
    auto vampires=data->LookupForm<RE::TESQuest>(0x41fe,"Dawnguard.esm");
    if(vampires&&!vampires->IsRunning()){
        story.hunter=global(0x141a4,"Dawnguard.esm")==1;
        story.harkonAlive=global(0x15a20,"Dawnguard.esm")==0;
        story.nextSpecial=global(0x4205,"Dawnguard.esm");
    }
    return story;
}
bool beginRoute(Ref* marker){
    auto p=Player::GetSingleton();
    if(!enabled)return reject("disabled");
    if(!hudReady)return reject("noHud");
    if(!discovered(marker))return reject("hidden");
    if(!eligible(p))return reject("restricted");
    auto cal=RE::Calendar::GetSingleton();
    if(!cal||!cal->gameDaysPassed||!cal->gameHour||!cal->timeScale||cal->GetTimescale()<=0)return reject("badClock");
    if(!simulate&&!clockReady)return reject("badClock");
    originWorld=worldOf(p);origin=position(p);destID=marker->GetFormID();
    auto anchor=resolveArrival(marker);
    if(!active(anchor))return reject("noAnchor");
    arrivalWorld=worldOf(anchor);anchorID=anchor->GetFormID();
    auto city=gateFor(originWorld);
    auto start=city?lookup(city):static_cast<Ref*>(p);
    if(!start||!worldOf(start))return reject("otherWorld");
    auto startWorld=worldOf(start);
    travelWorld=startWorld==arrivalWorld?startWorld:routeParent(startWorld);
    if(travelWorld!=arrivalWorld&&travelWorld!=routeParent(arrivalWorld))return reject("otherWorld");
    auto from=position(start),to=position(anchor);
    spdlog::info("world {:X} from {:.0f},{:.0f},{:.0f} to {:X} anchor {:X} {:.0f},{:.0f},{:.0f}",
        travelWorld,from.x,from.y,from.z,destID,anchorID,to.x,to.y,to.z);
    if(distance(from,to)<160)return reject("near");
    auto route=graphFor(travelWorld).route(from,to);
    if(!route&&travelWorld==60&&destID==cityID&&distance(to,road[gate])<80)
        route=plan(from,gate);
    if(!route)return reject("noPath");
    auto ex=marker->extraList.GetByType<RE::ExtraMapMarker>();
    auto name=ex&&ex->mapData?ex->mapData->locationName.GetFullName():nullptr;
    destination=name&&*name?name:std::format("{:06X}",destID);
    if(gateFor(worldOf(marker)))destination+=" ("+tr("gate")+")";
    sourceName=tr("here");
    if(auto loc=p->GetCurrentLocation())if(auto n=loc->GetFullName();n&&*n)sourceName=n;
    if(!english){
        if(sourceName=="Whiterun")sourceName="화이트런";
        if(sourceName=="Riverwood")sourceName="리버우드";
    }
    startHour=cal->GetHour();startDay=cal->GetDaysPassed();
    auto opts=settings;opts.seconds=animationSeconds(route->total(),seconds,shortTenths);opts.bandits=encounters;opts.vanilla=vanillaEvents;
    opts.sneak=int(std::lround(std::clamp(p->AsActorValueOwner()->GetBaseActorValue(RE::ActorValue::kSneak),0.f,100.f)));
    opts.avoid=evasion(float(opts.sneak));
    if(encounters&&opts.maxEncounters>0){
        const auto story=roadStory(p,startDay);
        opts.filterStory(story);
        spdlog::info("road eligibility DLC2WE09={} DLC1WE07={} MQ105={} DLC2MQ06={} level={} hunter={} alive={}",
            story.cultists(),story.vampires(),story.voiceStage,story.miraakStage,story.level,story.hunter,story.harkonAlive);
    }
    if(opts.vanilla&&opts.maxEncounters>0)attachVanilla(*route);
    size_t count=0,spots=0;
    for(auto& step:route->steps){
        if(step.trigger)count++;
        if(route->encounter(step.node))spots++;
    }
    if(!std::any_of(opts.allowed.begin(),opts.allowed.end(),[](bool v){return v;}))opts.bandits=false;
    if(opts.maxEncounters>0){
        if(forceNext&&encounters&&spots)opts.force=1;
        else if(forceVanilla&&vanillaEvents&&count)opts.force=2;
    }
    if(startDay<history.until)opts.bandits=opts.vanilla=false;
    prepareStories(p,*route,opts);
    if(startDay<history.until&&!opts.stories.sample)opts.stories.suppressed=true;
    diagnostic=std::format("{} > {}  |  {} {}  |  {} {}",sourceName,destination,tr("vanilla"),count,tr("encounters"),spots);
    if(startDay<history.until&&!opts.force)diagnostic+="   "+tr("waitEvent");
    if(opts.maxEncounters>0&&((forceNext&&encounters&&!spots)||(forceVanilla&&vanillaEvents&&!count)))diagnostic+="   "+tr("noEvent");
    spdlog::info("animation {:.2f}s sneak {} evade {}%",opts.seconds,opts.sneak,opts.avoid);
    trip.emplace(std::move(*route),opts,engine());
    input=Action::none;
    frame=Clock::now();armed=frame+std::chrono::milliseconds(350);
    spdlog::info("session {} {} | {:.2f} min, force {}, simulation {}",++serial,diagnostic,trip->route.total(),opts.force,simulate);
    return true;
}
