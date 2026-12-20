// SE 1.5.97 only. Use the same calendar update as the travel path, including
// any compatible call-site wrapper. Do not combine this with Game.FastTravel.
using UpdateClock=void (*)(RE::Calendar*,float);
UpdateClock calendarCall(unsigned id,int offset){
    auto call=REL::ID(id).address()+offset;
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
    auto travel=calendarCall(39373,0x2B1);
    if(!travel)return nullptr;
    return travel==calendarCall(35567,0x3A)||travel==calendarCall(39410,0x78)?travel:nullptr;
}
enum class Stage { closing,checking,move,loading,spawn };
struct Pending {
    Arrival ticket;
    Stage stage=Stage::closing;
    Clock::time_point began=Clock::now(),spawnAt{};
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
void cleanup(){
    for(int i=0;i<5;i++){
        auto id=history.ids[i];
        if((id>>24)==0xff){
            auto a=RE::TESForm::LookupByID<RE::Actor>(id);
            if(a && a->GetBaseObject() && a->GetBaseObject()->GetFormID()==history.bases[i]){
                a->Disable();
                a->SetDelete(true);
            }
        }
        history.ids[i]=history.bases[i]=0;
    }
}
RE::TESNPC* opponent(Threat kind,int index,unsigned level){
    // The mixed vanilla frost list can also yield ice wraiths. Use only the troll NPCs.
    if(kind==Threat::troll)return RE::TESForm::LookupByID<RE::TESNPC>(trollBase(level));
    constexpr unsigned lists[]={0x39cfc,0x3dec8,0x1e770,0x39cfc,0x3dec8};
    constexpr unsigned species[]={0,0x33973,0x30cdc,0xb83c2,0x42266,0xfe2d5,0,0x1fc5b,0x1fc5c};
    static_assert(std::size(species)==std::size(minGroup));
    auto id=kind==Threat::bandit?lists[index]:species[typeIndex(kind)];
    auto l=kind==Threat::cultist?
        RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESLevCharacter>(id,"Dragonborn.esm"):
        RE::TESForm::LookupByID<RE::TESLevCharacter>(id);
    if(!l)return nullptr;
    RE::BSScrapArray<RE::CALCED_OBJECT> entries;
    l->CalculateCurrentFormList(static_cast<uint16_t>(level),1,entries,0,true);
    for(auto& e:entries)if(e.form)if(auto npc=e.form->As<RE::TESNPC>())return npc;
    return nullptr;
}
bool spawnGroup(Player* p,const Arrival& a){
    int type=typeIndex(a.threat);
    if(a.endpoint||a.target.trigger||a.count<minGroup[type]||a.count>maxGroup[type])return false;
    if(soldiers(a.threat)){
        int owner=a.threat==Threat::imperial?1:2;
        int hold=holdFor(a.target.pos);
        if(!enemies(playerSide(p),owner)||hold<0||district(hold).owner!=owner){
            spdlog::info("checkpoint combat cancelled after change in faction or ownership");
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
        if(!ref||!ref->As<RE::Actor>()){cleanup();return false;}
        history.ids[i]=ref->GetFormID();history.bases[i]=npc[i]->GetFormID();
        spdlog::info("ambush {}/{} player lv {} base {:X} ref {:X}",i+1,a.count,level,history.bases[i],history.ids[i]);
    }
    // Only after the full group exists, ask the vanilla AI to engage.
    auto vm=VM::GetSingleton();
    if(vm){
        for(int i=0;i<a.count;i++){
            auto actor=RE::TESForm::LookupByID<RE::Actor>(history.ids[i]);
            if(!actor)continue;
            auto handle=vm->GetObjectHandlePolicy()->GetHandleForObject(RE::FormType::ActorCharacter,actor);
            RE::BSTSmartPointer<Callback> ignored;
            vm->DispatchMethodCall(handle,"Actor","StartCombat",RE::MakeFunctionArguments(static_cast<RE::Actor*>(p)),ignored);
        }
    }
    history.until=RE::Calendar::GetSingleton()->GetDaysPassed()+2./24;
    auto notice=tr("ambush")+"  "+threatText(a.threat,a.count);
    RE::DebugNotification(notice.c_str());return true;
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
        if(!a.count&&!a.target.trigger){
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
    if(distance(position(p),a.target.pos)>430){fail("player left encounter point");return;}
    if(a.target.trigger){
        if(now-job.spawnAt<std::chrono::seconds(4)){
            auto ref=lookup(a.target.trigger);
            auto script=triggerScript(ref);
            if(!ref||!script||!script->IsInitialized())return;
        }
        cleanup();
        if(!vanillaEncounter(a)){fail("vanilla event unavailable");return;}
    }else if(!spawnGroup(p,a)){fail("spawn validation");return;}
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
