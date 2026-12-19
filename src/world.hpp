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
    auto seconds=remaining*60/c->GetTimescale();
    if(!std::isfinite(seconds)||seconds<=0||seconds>86400)return false;
    auto h=c->GetHour();
    auto expected=later({int(c->GetYear()),int(c->GetMonth()),int(c->GetDay()),h},remaining);
    update(c,float(seconds));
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
RE::TESNPC* bandit(int index,unsigned level){
    constexpr unsigned lists[]={0x39cfc,0x3dec8,0x1e770,0x39cfc,0x3dec8};
    auto l=RE::TESForm::LookupByID<RE::TESLevCharacter>(lists[index]);
    if(!l)return nullptr;
    RE::BSScrapArray<RE::CALCED_OBJECT> entries;
    l->CalculateCurrentFormList(static_cast<uint16_t>(level),1,entries,0,true);
    for(auto& e:entries)if(e.form)if(auto npc=e.form->As<RE::TESNPC>())return npc;
    return nullptr;
}
bool spawnGroup(Player* p,const Arrival& a){
    auto z=zone(a.target.node);
    if(!z||a.count<3||a.count>5)return false;
    const auto spots=a.direction>0?z->north:z->south;
    RE::TESNPC* npc[5]{};
    RE::TESObjectCELL* cells[5]{};
    auto level=p->GetLevel();
    for(int i=0;i<a.count;i++){
        npc[i]=bandit(i,level);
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
    tell("spawn");return true;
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
        job.before=cal->GetDaysPassed();
        if(probe==2){
            if(!applyTime(cal,job.before,a.target.minutes))fail("clock probe");
            else pending.reset();
            return;
        }
        int j=a.target.node;
        if(j!=river && j!=gate && !safe(j)){fail("invalid stop");return;}
        Point q=a.target.pos;
        auto prev=road[std::clamp(j-a.direction,0,gate)];
        RE::NiPoint3 rot{0,0,float(std::atan2(q.x-prev.x,q.y-prev.y))};
        q.z+=10;
        job.stage=Stage::loading;
        spdlog::info("session {} move once to node {} ({}, {}, {})",serial,j,q.x,q.y,q.z);
        // Both endpoints have a persistent exterior anchor in Skyrim.esm.
        if(j==gate||j==river){
            auto anchor=RE::TESForm::LookupByID<Ref>(j==gate?0xE732C:riverID);
            if(!anchor||anchor->IsDisabled()||anchor->IsDeleted()||!anchor->GetParentCell()||
               anchor->GetWorldspace()!=p->GetWorldspace()||distance(position(anchor),a.target.pos)>80){
                fail("endpoint anchor replaced or missing");return;
            }
            p->MoveTo(anchor);
            return;
        }
        using Move=void(*)(Ref*,const RE::ObjectRefHandle&,RE::TESObjectCELL*,RE::TESWorldSpace*,const RE::NiPoint3&,const RE::NiPoint3&);
        REL::Relocation<Move> move{RE::Offset::TESObjectREFR::MoveTo};
        auto w=p->GetWorldspace();
        move(p,RE::ObjectRefHandle(),w->persistentCell,w,world(q),rot);
        return;
    }
    if(p->GetWorldspace()->GetFormID()!=60||p->IsDead()){fail("world or player changed");return;}
    auto cell=p->GetParentCell();
    if(!cell||!cell->IsAttached()||!p->Is3DLoaded())return;
    if(job.stage==Stage::loading){
        if(distance(position(p),a.target.pos)>180||cell!=RE::TES::GetSingleton()->GetCell(world(a.target.pos)))return;
        spdlog::info("arrived at {:X} delta {:.4f} min",cell->GetFormID(),(cal->GetDaysPassed()-job.before)*1440);
        if(probe==1){pending.reset();return;}
        job.stage=Stage::spawn;
        if(!applyTime(cal,job.before,a.target.minutes)){fail("clock uncertain");return;}
        if(!a.count){cleanup();pending.reset();return;}
        job.spawnAt=now+std::chrono::milliseconds(900);
        return;
    }
    if(now<job.spawnAt||!RE::ControlMap::GetSingleton()->IsMovementControlsEnabled())return;
    if(distance(position(p),a.target.pos)>430||!spawnGroup(p,a)){fail("spawn validation");return;}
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
