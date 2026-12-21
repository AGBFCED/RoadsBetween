#pragma once
#include <array>
namespace rb {
// A placed actor can acquire a runtime base as its leveled template resolves.
// Use its original engine handle for this handoff, never a lookup by NPC base.
enum class CombatStatus { missing, inactive, loading, elsewhere, fighting, ready, sent, rejected };
template<class Handle>
struct CombatGroup {
    std::array<Handle,5> placed{};
    std::array<CombatStatus,5> status{};
    bool finished=false;

    template<class World,class Send>
    bool start(int count,World* world,bool timeout,Send send,bool prioritizePlayer=false){
        if(finished)return true;
        using Ptr=decltype(placed[0].get());
        std::array<Ptr,5> actors{};
        bool waiting=false;
        for(int i=0;i<count;i++){
            auto& a=actors[i];
            a=placed[i].get();
            if(!a)status[i]=CombatStatus::missing;
            else if(a->IsDeleted()||a->IsDead())status[i]=CombatStatus::inactive;
            else if(a->IsDisabled()||!a->Is3DLoaded()||!a->GetWorldspace())status[i]=CombatStatus::loading;
            else if(a->GetWorldspace()!=world)status[i]=CombatStatus::elsewhere;
            else if(!prioritizePlayer&&a->IsInCombat())status[i]=CombatStatus::fighting;
            else status[i]=CombatStatus::ready;
            waiting|=status[i]==CombatStatus::loading||status[i]==CombatStatus::missing;
        }
        if(waiting&&!timeout)return false;
        // Do not repeat accepted calls when a peer is not ready or rejects its call.
        finished=true;
        for(int i=0;i<count;i++)if(status[i]==CombatStatus::ready)
            status[i]=send(i,actors[i].get())?CombatStatus::sent:CombatStatus::rejected;
        return true;
    }
};
template<class Actor>
bool safeToRetire(Actor* actor){
    auto cell=actor->GetParentCell();
    return !actor->Is3DLoaded()&&(!cell||!cell->IsAttached())&&!actor->IsInCombat();
}
}
