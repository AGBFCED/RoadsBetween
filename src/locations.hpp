#include "registry.hpp"
unsigned worldOf(Ref* ref){
    auto w=ref?ref->GetWorldspace():nullptr;
    if(w)return w->GetFormID();
    return ref?catalog.worldOf(ref->GetFormID()):0;
}
Passage passage;
Portals portals(){
    auto data=RE::TESDataHandler::GetSingleton();
    auto dawn=data?prefixOf(data->LookupModByName("Dawnguard.esm")):~0u;
    return {solstheim&0xff000000,dawn==~0u?0:dawn};
}
Ref* lookup(unsigned id){return RE::TESForm::LookupByID<Ref>(id);}
bool active(Ref* ref){
    return ref&&!ref->IsDisabled()&&!ref->IsDeleted()&&worldOf(ref);
}
bool heading(Ref* r,unsigned worldID){
    return active(r)&&worldOf(r)==worldID&&r->GetBaseObject()&&r->GetBaseObject()->GetFormID()==0x34;
}
Ref* resolveArrival(Ref* marker,const Passage& access){
    if(!active(marker))return nullptr;
    auto linked=marker->GetLinkedRef(nullptr);
    if(heading(linked,access.landingWorld))return linked;
    if(access.landing){
        auto fallback=lookup(access.landing);
        return heading(fallback,access.landingWorld)?fallback:nullptr;
    }
    // Windhelm and Solitude have no linked heading. Their own markers
    // already stand inside the city. Never land at an unlinked sea icon.
    return worldOf(marker)==access.landingWorld?marker:nullptr;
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
    auto marker=lookup(destID);
    auto anchor=resolveArrival(marker,passage);
    return eligible(p)&&worldOf(p)==originWorld&&distance(position(p),origin)<100&&
        discovered(marker)&&anchor&&anchor->GetFormID()==anchorID&&distance(position(anchor),passage.destination)<80&&
        (!passage.via||active(lookup(passage.via)))&&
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
    auto markerWorld=worldOf(marker);
    if(!markerWorld)return reject("noAnchor");
    passage=portals().select(originWorld,markerWorld,destID);
    auto anchor=resolveArrival(marker,passage);
    if(!anchor)return reject("noAnchor");
    arrivalWorld=worldOf(anchor);anchorID=anchor->GetFormID();passage.destination=position(anchor);
    auto start=passage.start?lookup(passage.start):static_cast<Ref*>(p);
    auto end=passage.via?lookup(passage.via):anchor;
    if(!active(start)||!active(end))return reject("noAnchor");
    auto startWorld=worldOf(start),endWorld=worldOf(end);
    travelWorld=startWorld==endWorld?startWorld:routeParent(startWorld);
    if((passage.roadWorld&&travelWorld!=passage.roadWorld)||
       (travelWorld!=endWorld&&travelWorld!=routeParent(endWorld)))return reject("otherWorld");
    auto from=position(start),to=position(end);
    spdlog::info("road {:X} from {:.0f},{:.0f},{:.0f} to {:X} {:.0f},{:.0f},{:.0f} | marker {:X} landing {:X} in {:X} {:.0f},{:.0f},{:.0f}",
        travelWorld,from.x,from.y,from.z,end->GetFormID(),to.x,to.y,to.z,destID,anchorID,arrivalWorld,
        passage.destination.x,passage.destination.y,passage.destination.z);
    std::optional<Plan> route;
    if(distance(from,to)<160){
        // At the gate or already on the pier: keep the preview and permission checks.
        if(!passage.via||(!passage.crossing&&originWorld==arrivalWorld))return reject("near");
        route.emplace();
        route->steps={{from,0,-1},{to,1,-2}};
    }else route=graphFor(travelWorld).route(from,to);
    if(!route&&travelWorld==60&&destID==cityID&&distance(to,road[gate])<80)
        route=plan(from,gate);
    if(!route)return reject("noPath");
    auto ex=marker->extraList.GetByType<RE::ExtraMapMarker>();
    auto name=ex&&ex->mapData?ex->mapData->locationName.GetFullName():nullptr;
    destination=name&&*name?name:std::format("{:06X}",destID);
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
