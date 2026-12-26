// Use the same calendar update as the travel path, including
// any compatible call-site wrapper. Do not combine this with Game.FastTravel.
using UpdateClock=void (*)(RE::Calendar*,float);
UpdateClock calendarCall(rb::runtime::Call site){
    auto call=REL::ID(site.id).address()+site.offset;
    if(*reinterpret_cast<const unsigned char*>(call)!=0xE8)return nullptr;
    int32_t rel;
    std::memcpy(&rel,reinterpret_cast<const void*>(call+1),4);
    auto target=call+5+rel;
    // SKSE branch islands are indirect jumps to a 64-bit function pointer.
    auto code=reinterpret_cast<const unsigned char*>(target);
    if(code[0]==0xff && code[1]==0x25){
        std::memcpy(&rel,code+2,4);
        std::memcpy(&target,code+6+rel,sizeof target);
    }
    return reinterpret_cast<UpdateClock>(target);
}
UpdateClock clockAvailable(){
    return targetRuntime.clock(calendarCall);
}
enum class Stage { closing,checking,move,loading,spawn,engaging };
struct Pending {
    Arrival ticket;
    Stage stage=Stage::closing;
    Clock::time_point began=Clock::now(),spawnAt{};
    bool summoned=false;
    CombatGroup<RE::ActorHandle> group;
    double before=0;
    explicit Pending(Arrival a):ticket(a){}
};
std::optional<Pending> pending;
bool queued=false;
void fail(const char* why){
    diagnostic=tr("failed")+"  "+why;
    spdlog::error("session {} aborted: {}. No retry",serial,why);
    pending.reset();tell("failed");
}
struct Check:Callback {
    std::uint64_t token;
    explicit Check(std::uint64_t id):token(id){}
    void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&)override{}
    void operator()(RE::BSScript::Variable r)override{
        bool allowed=r.IsBool()&&r.GetBool();
        SKSE::GetTaskInterface()->AddTask([id=token,allowed]{
            std::scoped_lock lock(guard);
            if(serial!=id||!pending||pending->stage!=Stage::checking)return;
            if(allowed)pending->stage=Stage::move;
            else fail("Game.IsFastTravelEnabled denied");
        });
    }
};
bool permission(){
    auto vm=VM::GetSingleton();
    RE::BSTSmartPointer<Callback> check(new Check(serial));
    return vm && vm->DispatchStaticCall("Game","IsFastTravelEnabled",RE::MakeFunctionArguments(),check);
}
bool applyTime(RE::Calendar* c,double before,double minutes){
    auto debt=timeDebt((double(c->GetDaysPassed())-before)*1440,minutes);
    if(!debt)return false;
    if(*debt==0)return true;
    auto update=clockAvailable();
    if(!update||!c->timeScale||!(c->GetTimescale()>0))return false;
    auto remaining=*debt;
    auto scale=c->GetTimescale();
    if(!std::isfinite(scale)||remaining>4*1440)return false;
    auto h=c->GetHour();
    auto expected=later({int(c->GetYear()),int(c->GetMonth()),int(c->GetDay()),h},remaining);
    // Cross at most one midnight per calendar update, even on long routes.
    for(double left=remaining;left>0;left-=720){
        update(c,float(std::min(left,720.)*60/scale));
    }
    auto actual=(double(c->GetDaysPassed())-before)*1440;
    auto error=std::remainder((c->GetHour()-h)*60-remaining,1440.);
    spdlog::info("session {} clock {:.6f} -> {:.6f} expected {:.3f} actual {:.3f}",serial,before,c->GetDaysPassed(),minutes,actual);
    return std::abs(actual-minutes)<1. && std::abs(error)<.5 &&
           int(c->GetYear())==expected.year && int(c->GetMonth())==expected.month &&
           int(c->GetDay())==expected.day;
}
// Bind a native Actor object if the newly placed reference has no Papyrus
// instance yet. A handle alone does not guarantee a dispatchable object.
ScriptObject boundActor(RE::Actor* actor){
    auto vm=VM::GetSingleton();
    if(!actor||actor->IsDeleted()||!vm||!vm->GetObjectHandlePolicy())return {};
    RE::BSScript::Variable receiver;
    receiver.Pack(actor);
    if(!receiver.IsObject()||receiver.Unpack<RE::Actor*>()!=actor)return {};
    return receiver.GetObject();
}
RE::Actor* trackedActor(const History& group,int i){
    auto id=group.ids[i];
    if((id>>24)!=0xff||!group.bases[i])return nullptr;
    auto actor=RE::TESForm::LookupByID<RE::Actor>(id);
    if(!actor||actor->IsDeleted()||!actor->GetBaseObject()||actor->GetBaseObject()->GetFormID()!=group.bases[i])return nullptr;
    return actor;
}
std::vector<History> retired;
bool hasActors(const History& group){
    return std::any_of(std::begin(group.ids),std::end(group.ids),[](auto id){return id!=0;});
}
void cleanup(){
    // Only called on a subsequent arrival. Never queue Disable and invalidate
    // the same reference while movement/3D tasks may still own it.
    if(hasActors(history))retired.push_back(history);
    std::fill_n(history.ids,5,0u);
    std::fill_n(history.bases,5,0u);
    for(auto& group:retired){
        for(int i=0;i<5;++i){
            auto actor=trackedActor(group,i);
            if(actor){
                if(!safeToRetire(actor))continue;
                auto receiver=boundActor(actor);
                RE::BSTSmartPointer<Callback> ignored;
                if(!receiver||!VM::GetSingleton()->DispatchMethodCall(receiver,"Delete",RE::MakeFunctionArguments(),ignored))continue;
            }
            group.ids[i]=group.bases[i]=0;
        }
    }
    std::erase_if(retired,[](const History& group){return !hasActors(group);});
}
RE::TESNPC* opponent(Threat kind,int index,unsigned level){
    // The mixed vanilla frost list can also yield ice wraiths. Use only the troll NPCs.
    if(kind==Threat::caravanGuard){
        // One warrior, one berserker and one spellcaster. No unique caravan NPCs.
        constexpr unsigned escorts[3][3]={{0x103503,0x103504,0x105551},
            {0x103502,0x103505,0x105553},{0x1034fb,0x1034f5,0x106127}};
        return RE::TESForm::LookupByID<RE::TESNPC>(escorts[index][std::uniform_int_distribution<int>(0,2)(engine)]);
    }
    if(kind==Threat::mercenary)return RE::TESForm::LookupByID<RE::TESNPC>(0x56afd);
    if(kind==Threat::duelist)return RE::TESForm::LookupByID<RE::TESNPC>(0x103503);
    if(kind==Threat::silver)return RE::TESForm::LookupByID<RE::TESNPC>(index==1?0x2ab89:0x2ab87);
    if(kind==Threat::dawn)return RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESNPC>(index==2?0x13ec7:0x13ec3,"Dawnguard.esm");
    if(kind==Threat::flame)return RE::TESForm::LookupByID<RE::TESNPC>(0x23aa6);
    if(kind==Threat::troll)return RE::TESForm::LookupByID<RE::TESNPC>(trollBase(level));
    constexpr unsigned lists[]={0x39cfc,0x3dec8,0x1e770,0x39cfc,0x3dec8};
    constexpr unsigned species[]={0,0x33973,0x30cdc,0xb83c2,0x42266,0xfe2d5,0,0x1fc5b,0x1fc5c,0,0,0,0x104b62,0x2b129,0x10ec90,0,0,0};
    static_assert(std::size(species)==std::size(minGroup));
    auto id=kind==Threat::bandit?lists[index]:species[typeIndex(kind)];
    if(kind==Threat::thalmor&&index)id=index==1?0x2b128:0x2b12a;
    auto l=kind==Threat::cultist?
        RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESLevCharacter>(id,"Dragonborn.esm"):
        RE::TESForm::LookupByID<RE::TESLevCharacter>(id);
    if(!l)return nullptr;
    RE::BSScrapArray<RE::CALCED_OBJECT> entries;
    l->CalculateCurrentFormList(static_cast<uint16_t>(level),1,entries,0,true);
    for(auto& e:entries)if(e.form)if(auto npc=e.form->As<RE::TESNPC>())return npc;
    return nullptr;
}
bool engage(RE::Actor* actor,Player* p){
    auto receiver=boundActor(actor);
    if(!receiver)return false;
    RE::BSTSmartPointer<Callback> ignored;
    return VM::GetSingleton()->DispatchMethodCall(receiver,"StartCombat",
        RE::MakeFunctionArguments(static_cast<RE::Actor*>(p)),ignored);
}
bool spawnGroup(Player* p,Pending& job){
    const auto& a=job.ticket;
    auto battle=a.ledger.battle;
    if(a.endpoint||a.target.trigger||!validGroup(a.threat,battle,a.count))return false;
    if(soldiers(a.threat)){
        int owner=armySide(a.threat);
        int local=battle==Battle::ordinary?0:district(holdFor(a.target.pos)).owner;
        if(travelWorld!=60||!soldierBattleAllowed(battle,playerSide(p),owner,local)){
            spdlog::info("soldier encounter cancelled after change in faction or ownership");
            return true;
        }
    }
    if(a.threat==Threat::cultist||a.threat==Threat::vampire){
        const auto story=roadStory(p,gameDay());
        if(a.threat==Threat::cultist?!story.cultists():!story.vampires()){
            spdlog::info("road encounter cancelled because the story gate changed during load");
            return true;
        }
    }
    auto law=raidBounty(a.threat)?RE::TESForm::LookupByID<RE::TESFaction>(a.target.site.crimeFaction):nullptr;
    if(raidBounty(a.threat)&&!law)return false;
    auto enemy=enemyFaction(a.threat)?RE::TESForm::LookupByID<RE::TESFaction>(enemyFaction(a.threat)):nullptr;
    if(enemyFaction(a.threat)&&!enemy)return false;
    const auto spots=a.spots;
    RE::TESNPC* npc[5]{};
    RE::TESObjectCELL* cells[5]{};
    auto level=p->GetLevel();
    for(int i=0;i<a.count;i++){
        npc[i]=opponent(a.threat,i,level);
        cells[i]=RE::TES::GetSingleton()->GetCell(world(spots[i]));
        if(!npc[i]||!cells[i]||!cells[i]->IsAttached()||distance(position(p),spots[i])<480)return false;
    }
    cleanup();
    for(int i=0;i<a.count;i++){
        auto spot=spots[i];spot.z+=12;
        auto yaw=float(std::atan2(p->GetPositionX()-spot.x,p->GetPositionY()-spot.y));
        auto h=RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(npc[i],world(spot),
            {0,0,yaw},cells[i],p->GetWorldspace(),nullptr,nullptr,RE::ObjectRefHandle(),false,true);
        auto ref=h.get();
        auto actor=ref?ref->As<RE::Actor>():nullptr;
        if(!actor){
            spdlog::error("session {} could not create actor {}; leaving already placed actors for later cleanup",serial,i);
            return false;
        }
        if(!i)history.until=gameDay()+2./24;
        job.group.placed[i]=actor->GetHandle();
        auto base=actor->GetBaseObject();
        history.ids[i]=actor->GetFormID();history.bases[i]=(base?base:npc[i])->GetFormID();
        spdlog::info("ambush {}/{} player lv {} source {:X} base {:X} ref {:X}",
            i+1,a.count,level,npc[i]->GetFormID(),history.bases[i],history.ids[i]);
    }
    // Only change the freshly created references, never their shared NPCs,
    // the player's allegiance or the relationship between vanilla factions.
    if(enemy)for(int i=0;i<a.count;++i){
        auto actor=job.group.placed[i].get();
        if(!actor||actor->IsDeleted()||actor->IsDead())continue;
        actor->AddToFaction(enemy,0);
        if(auto factions=actor->extraList.GetByType<RE::ExtraFactionChanges>()){
            factions->removeCrimeFaction=true;
            factions->crimeFaction=nullptr;
        }
    }
    // One charge after successful placement. AI dispatch may take several frames.
    if(law){
        auto before=law->GetCrimeGold();
        law->ModCrimeGold(raidBounty(a.threat),true);
        spdlog::info("session {} caravan raid faction {:X} bounty {} -> {}",serial,
            law->GetFormID(),before,law->GetCrimeGold());
    }
    // Give the engine at least one frame to attach AI and 3D. Never respawn
    // this group on subsequent ticks, even on a failed VM call.
    job.stage=Stage::engaging;
    job.spawnAt=Clock::now()+std::chrono::milliseconds(250);
    return true;
}
bool finishGroup(Player* p,Pending& job,Clock::time_point now){
    auto& a=job.ticket;
    bool timeout=now-job.spawnAt>=std::chrono::seconds(5);
    if(!job.group.start(a.count,p->GetWorldspace(),timeout,[&](int,RE::Actor* actor){
        if(enemyFaction(a.threat)){
            auto values=actor->AsActorValueOwner();
            values->SetActorValue(RE::ActorValue::kAggression,1.f);
            values->SetActorValue(RE::ActorValue::kConfidence,4.f);
            if(actor->IsInCombat()&&actor->GetActorRuntimeData().currentCombatTarget.get().get()==p)return true;
        }
        return engage(actor,p);
    },enemyFaction(a.threat)!=0))return false;
    int dispatched=0,natural=0,skipped=0;
    for(int i=0;i<a.count;i++){
        auto actor=job.group.placed[i].get();
        if(actor&&!actor->IsDeleted()&&actor->GetFormID()==history.ids[i]){
            if(auto base=actor->GetBaseObject())history.bases[i]=base->GetFormID();
        }
        auto status=job.group.status[i];
        if(status==CombatStatus::fighting)++natural;
        else if(status==CombatStatus::sent)++dispatched;
        else{
            ++skipped;
            const char* reason=status==CombatStatus::missing?"missing handle":status==CombatStatus::inactive?"inactive":
                status==CombatStatus::loading?"load timeout":status==CombatStatus::elsewhere?"different world":"StartCombat rejected";
            spdlog::warn("session {} actor {:X} base {:X} skipped: {}",serial,history.ids[i],history.bases[i],reason);
        }
    }
    spdlog::info("session {} combat group {} natural {} dispatched {} skipped {}",serial,a.count,natural,dispatched,skipped);
    if(natural||dispatched){
        auto notice=tr("ambush")+"  "+threatText(a.threat,natural+dispatched);
        RE::DebugNotification(notice.c_str());
    }
    return true;
}
// Use the actual reference's script. Off is owned by the game; never
// rearm it or send a second Story Manager event after OnCellLoad.
bool vanillaEncounter(const Arrival& a){
    auto ref=lookup(a.target.trigger);
    if(!validTrigger(ref)||distance(position(ref),a.target.pos)>1800)return false;
    auto script=triggerScript(ref);
    if(!script||!script->IsInitialized())return false;
    if(script->currentState=="Off"){
        spdlog::info("WETrigger {:X} handled on load or on cooldown",a.target.trigger);
    }else{
        RE::BSTSmartPointer<Callback> ignored;
        if(!VM::GetSingleton()->DispatchMethodCall(script,"StartEncounter",RE::MakeFunctionArguments(),ignored))return false;
        spdlog::info("WETrigger {:X}: StartEncounter dispatched",a.target.trigger);
    }
    history.until=RE::Calendar::GetSingleton()->GetDaysPassed()+2./24;
    return true;
}
bool meetWildlife(Player* p,const Arrival& a){
    auto npc=RE::TESForm::LookupByID<RE::TESNPC>(a.ledger.meeting==Meeting::hunter?0x4e50a:0xcf89d);
    if(!npc)return false;
    for(auto spot:a.spots){
        auto cell=RE::TES::GetSingleton()->GetCell(world(spot));
        if(!cell||!cell->IsAttached()||distance(spot,position(p))<480)continue;
        spot.z+=12;
        auto yaw=float(std::atan2(p->GetPositionX()-spot.x,p->GetPositionY()-spot.y));
        auto handle=RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(npc,world(spot),
            {0,0,yaw},cell,p->GetWorldspace(),nullptr,nullptr,RE::ObjectRefHandle(),false,true);
        auto actor=handle.get();
        if(!actor||!actor->As<RE::Actor>())return false;
        history.ids[0]=actor->GetFormID();history.bases[0]=npc->GetFormID();
        history.until=gameDay()+2./24;
        return true;
    }
    return false;
}
void tick(){
    if(!pending)return;
    auto now=Clock::now();
    auto& job=*pending;
    if(now-job.began>std::chrono::seconds(45)){fail("timeout");return;}
    auto ui=RE::UI::GetSingleton();
    if(!ui||ui->IsMenuOpen(Map::MENU_NAME)||ui->IsMenuOpen("Loading Menu")||ui->GameIsPaused())return;
    auto cal=RE::Calendar::GetSingleton();
    auto p=Player::GetSingleton();
    if(!p||!cal||!p->GetWorldspace())return;
    auto& a=job.ticket;
    if(job.stage==Stage::closing){
        job.stage=Stage::checking;
        if(!permission())fail("cannot query vanilla permission");
        return;
    }
    if(job.stage==Stage::checking)return;
    if(job.stage==Stage::move){
        if(!recheck(1.5)||!p->GetWorldspace()->persistentCell){fail("departure changed");return;}
        if(!canPay(p,a.ledger)||!contactValid(a)){fail("supplies or contact unavailable");return;}
        job.before=cal->GetDaysPassed();
        int j=a.target.node;
        if(!a.endpoint&&!a.target.halt&&!safe(j)){fail("invalid stop");return;}
        // Distant WETriggers can be unavailable until the landing cell attaches.
        if(a.target.trigger){
            auto ref=lookup(a.target.trigger);
            if(ref&&(ref->IsDisabled()||ref->IsDeleted())){fail("inactive WETrigger");return;}
        }
        auto w=RE::TESForm::LookupByID<RE::TESWorldSpace>(a.endpoint?arrivalWorld:travelWorld);
        if(!w||!w->persistentCell||!clockAvailable()){fail("world or clock unavailable");return;}
        Point q=a.target.pos;
        auto prev=a.previous;
        RE::NiPoint3 rot{0,0,float(std::atan2(q.x-prev.x,q.y-prev.y))};
        q.z+=10;
        job.stage=Stage::loading;
        spdlog::info("session {} move once to node {} ({}, {}, {})",serial,j,q.x,q.y,q.z);
        if(a.endpoint){
            auto anchor=lookup(anchorID);
            if(!active(anchor)||worldOf(anchor)!=arrivalWorld||distance(position(anchor),a.target.pos)>80){
                fail("endpoint anchor replaced or missing");return;
            }
            if(anchor->GetParentCell()&&anchor->GetWorldspace()==w){p->MoveTo(anchor);return;}
            rot=anchor->GetAngle();
        }
        using Move=void(*)(Ref*,const RE::ObjectRefHandle&,RE::TESObjectCELL*,RE::TESWorldSpace*,const RE::NiPoint3&,const RE::NiPoint3&);
        REL::Relocation<Move> move{RE::Offset::TESObjectREFR::MoveTo};
        move(p,RE::ObjectRefHandle(),w->persistentCell,w,world(q),rot);
        return;
    }
    if(p->IsDead()){fail("player died");return;}
    if(worldOf(p)!=(a.endpoint?arrivalWorld:travelWorld))return;
    auto cell=p->GetParentCell();
    if(!cell||!cell->IsAttached()||!p->Is3DLoaded())return;
    if(job.stage==Stage::loading){
        if(distance(position(p),a.target.pos)>180||cell!=RE::TES::GetSingleton()->GetCell(world(a.target.pos)))return;
        spdlog::info("arrived at {:X} delta {:.4f} min",cell->GetFormID(),(cal->GetDaysPassed()-job.before)*1440);
        job.stage=Stage::spawn;
        if(!applyTime(cal,job.before,a.target.minutes)){fail("clock uncertain");return;}
        if(!canPay(p,a.ledger)){fail("supplies changed while loading");return;}
        settle(p,a.ledger);
        if(!a.count&&!a.target.trigger&&a.ledger.meeting!=Meeting::nazeem){
            cleanup();
            if(a.ledger.meeting==Meeting::hunter||a.ledger.meeting==Meeting::deer){
                if(!meetWildlife(p,a)){fail("unable to place wildlife or hunter");return;}
            }else if(a.ledger.actor&&!contactValid(a))tell("movedOn");
            pending.reset();return;
        }
        job.spawnAt=now+std::chrono::milliseconds(900);
        return;
    }
    if(now<job.spawnAt||!RE::ControlMap::GetSingleton()->IsMovementControlsEnabled())return;
    if(job.stage==Stage::engaging){
        if(distance(position(p),a.target.pos)>1800||finishGroup(p,job,now))pending.reset();
        return;
    }
    if(distance(position(p),a.target.pos)>430){fail("player left encounter point");return;}
    if(a.ledger.meeting==Meeting::nazeem){
        // The unique reference must never enter the temporary ambush cleanup list.
        auto actor=nazeemActor();
        if(!actor){tell("movedOn");pending.reset();return;}
        if(!job.summoned){
            if(!contactValid(a)){fail("duel unavailable");return;}
            auto spot=a.spots[0];
            auto dest=RE::TES::GetSingleton()->GetCell(world(spot));
            if(!dest||!dest->IsAttached()||distance(position(p),spot)<480){fail("duel point unavailable");return;}
            cleanup();
            spot.z+=12;
            RE::NiPoint3 rot{0,0,float(std::atan2(p->GetPositionX()-spot.x,p->GetPositionY()-spot.y))};
            using Move=void(*)(Ref*,const RE::ObjectRefHandle&,RE::TESObjectCELL*,RE::TESWorldSpace*,const RE::NiPoint3&,const RE::NiPoint3&);
            REL::Relocation<Move> move{RE::Offset::TESObjectREFR::MoveTo};
            job.summoned=true;
            move(actor,RE::ObjectRefHandle(),dest,p->GetWorldspace(),world(spot),rot);
            return;
        }
        if(!actor->Is3DLoaded()||worldOf(actor)!=travelWorld||distance(position(actor),a.target.pos)>3500)return;
        if(!engage(actor,p)){fail("duel unavailable");return;}
        history.until=cal->GetDaysPassed()+2./24;
    }else if(a.target.trigger){
        if(now-job.spawnAt<std::chrono::seconds(4)){
            auto ref=lookup(a.target.trigger);
            auto script=triggerScript(ref);
            if(!ref||!script||!script->IsInitialized())return;
        }
        cleanup();
        if(!vanillaEncounter(a)){fail("vanilla event unavailable");return;}
    }else{
        if(!spawnGroup(p,job)){fail("spawn validation");return;}
        if(job.stage==Stage::engaging)return;
    }
    pending.reset();
}
void queueTick(){
    if(queued)return;
    queued=true;
    SKSE::GetTaskInterface()->AddTask([id=serial]{
        std::scoped_lock lock(guard);
        queued=false;
        if(id==serial)tick();
    });
}
