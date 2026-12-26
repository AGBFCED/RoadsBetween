#pragma once
// Game-thread adapter. Never hold references to actors or active effects across loads.
using SkillAV=RE::ActorValue;
constexpr SkillAV travelSkills[]={SkillAV::kNone,SkillAV::kSneak,SkillAV::kTwoHanded,SkillAV::kOneHanded,
    SkillAV::kAlchemy,SkillAV::kArchery,SkillAV::kLockpicking,SkillAV::kEnchanting,SkillAV::kSmithing,
    SkillAV::kAlteration,SkillAV::kRestoration,SkillAV::kIllusion,SkillAV::kSpeech,SkillAV::kPickpocket,
    SkillAV::kBlock,SkillAV::kHeavyArmor,SkillAV::kLightArmor,SkillAV::kConjuration,SkillAV::kDestruction};
constexpr const char* skillNotice[]={"","learnsneak","learnheavy","learnlight","learnalchemy","learnarchery",
    "learnlock","learnenchant","learnsmith","learnalter","learnrestore","learnillusion","learnspeech",
    "learnpocket","learnblock","learnheavyArmor","learnlightArmor","learnconjure","learndestroy"};
static_assert(std::size(skillNotice)==std::size(travelSkills));
static_assert([]{
    unsigned bits=0;
    for(size_t i=1;i<std::size(travelSkills);++i)
        bits|=1u<<(int(travelSkills[i])-int(SkillAV::kOneHanded));
    return bits==0x3ffff;
}());
static_assert(std::size(travelSkills)==int(Check::count));
void sampleTraveller(Player* p,JourneyRules& r,const Plan& path){
    auto& f=r.facts;
    f.day=startDay;r.memoryAtStart=roadMemory;
    f.level=p->GetLevel();
    auto values=p->AsActorValueOwner();
    for(int i=1;i<int(Check::count);i++)
        f.skill[i]=int(std::clamp(values->GetActorValue(travelSkills[i]),0.f,100.f));
    auto hp=values->GetActorValue(SkillAV::kHealth);
    auto maxHP=hp-p->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kDamage,SkillAV::kHealth);
    f.low=maxHP>0&&hp<maxHP*.30f;
    if(auto list=p->AsMagicTarget()->GetActiveEffectList())for(auto effect:*list)
        if(effect&&effect->spell&&effect->spell->GetSpellType()==RE::MagicSystem::SpellType::kDisease){f.disease=true;break;}
    auto member=[&](unsigned id){
        auto faction=RE::TESForm::LookupByID<RE::TESFaction>(id);
        return faction&&p->IsInFaction(faction);
    };
    auto done=[](unsigned id){
        auto quest=RE::TESForm::LookupByID<RE::TESQuest>(id);return quest&&quest->IsCompleted();
    };
    f.thief=member(0x29da9);f.brother=member(0x1bdb3);f.companion=member(0x48362);f.college=member(0x1f259);
    f.dragonborn=done(0x2610c);f.beast=member(0x91822);
    auto vamp=RE::TESForm::LookupByID<RE::BGSKeyword>(0xa82bb);
    f.vampire=member(0x27242)||(vamp&&p->HasKeywordHelper(vamp));
    auto data=RE::TESDataHandler::GetSingleton();
    f.dawn=data&&data->LookupForm<RE::TESNPC>(0x13ec3,"Dawnguard.esm")&&data->LookupForm<RE::TESNPC>(0x13ec7,"Dawnguard.esm");
    for(auto id:{0xa2c86,0xa2c9b,0xa2c9e,0xa2ca6,0xa34ce,0xa34d4,0xa34d7,0xa34de})
        f.thane|=done(id);
    if(auto hasTitle=RE::TESForm::LookupByID<RE::TESGlobal>(0xfe1da))f.thane|=hasTitle->value==1;
    using Marker=RE::MARKER_TYPE;
    if(auto target=lookup(destID))if(auto marker=target->extraList.GetByType<RE::ExtraMapMarker>();marker&&marker->mapData){
        auto kind=marker->mapData->type.get();
        f.city=kind==Marker::kCity||kind==Marker::kTown||kind==Marker::kSettlement||kind==Marker::kDLC02RavenRock;
    }
    ruinHint.clear();
    if(!r.allow[numberOf(Tale::lastDiary)])return;
    auto q=path.at(path.total()/2);
    double nearest=45000;
    for(auto& handle:p->GetPlayerRuntimeData().currentMapMarkers){
        auto ref=handle.get();
        if(!ref||worldOf(ref.get())!=travelWorld||ref->IsDeleted()||ref->IsDisabled())continue;
        auto marker=ref->extraList.GetByType<RE::ExtraMapMarker>();
        if(!marker||!marker->mapData)continue;
        auto kind=marker->mapData->type.get();
        if(kind!=Marker::kCave&&kind!=Marker::kNordicRuin&&kind!=Marker::kDwemerRuin)continue;
        auto pt=position(ref.get());auto d=distance(pt,q);
        auto name=marker->mapData->locationName.GetFullName();
        if(d>=nearest||!name||!*name)continue;
        nearest=d;f.ruin=true;
        auto dx=pt.x-q.x,dy=pt.y-q.y;
        ruinHint=tr("roadHint")+" "+name+" ("+tr(std::abs(dx)>std::abs(dy)?(dx>0?"roadEast":"roadWest"):(dy>0?"roadNorth":"roadSouth"))+")";
    }
}
RE::TESFaction* localLaw(int i){
    unsigned id=i==9&&solstheim?((solstheim&0xff000000)|0x18279):holdCrime(i);
    return id?RE::TESForm::LookupByID<RE::TESFaction>(id):nullptr;
}
bool validateEffects(Player* p,const Ledger& b){
    if(b.blessing&&(!RE::TESForm::LookupByID<RE::SpellItem>(b.blessing)||!p->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant)))return false;
    for(int i=0;i<10;i++)if(b.fine[i]){
        auto law=localLaw(i);
        if(!law||law->GetCrimeGold() < -b.fine[i])return false;
    }
    return true;
}
// Capture the vanilla threshold immediately before the grant. Do not write
// skill data, force level-ups, or hold an engine pointer across the call.
void settleLessons(Player* p,Ledger& ledger){
    for(int i=1;i<int(Check::count);++i){
        float percent=std::exchange(ledger.earnedBasis[i],0)/100.f;
        if(percent<=0)continue;
        auto skills=p->GetInfoRuntimeData().skills;
        if(!skills||!skills->data)continue;
        int slot=int(travelSkills[i])-int(SkillAV::kOneHanded);
        auto before=skills->data->skills[slot];
        float amount=lessonExperience(before.level,before.levelThreshold,percent);
        if(!amount)continue;
        p->AddSkillExperience(travelSkills[i],amount);
        skills=p->GetInfoRuntimeData().skills;
        if(!skills||!skills->data)continue;
        auto after=skills->data->skills[slot];
        spdlog::info("session {} skill {} {}% threshold {} request {} before {}:{} after {}:{}",
            serial,slot,percent,before.levelThreshold,amount,before.level,before.xp,after.level,after.xp);
        if(after.level>before.level||after.xp>before.xp)RE::DebugNotification(tr(skillNotice[i]).c_str());
    }
}
void applyEffects(Player* p,Ledger& b){
    settleLessons(p,b);
    roadMemory=b.journal;
    for(int i=1;i<int(Check::count);i++)if(b.training[i])p->AddSkillExperience(travelSkills[i],float(b.training[i]));
    if(b.blessing){
        auto spell=RE::TESForm::LookupByID<RE::SpellItem>(b.blessing);
        if(auto caster=p->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant);caster&&spell)
            caster->CastSpellImmediate(spell,true,p,1.f,false,0.f,p);
    }
    int totalFine=0;
    for(int i=0;i<10;i++)if(int n=b.fine[i]){
        auto law=localLaw(i);if(!law)continue;
        if(n>0)law->ModCrimeGold(n,false);
        else{
            auto normal=law->GetCrimeGoldNonViolent();
            auto violent=law->GetCrimeGoldViolent();
            int left=std::max(0,-n-normal);
            law->SetCrimeGold(std::max(0,normal+n));
            if(left)law->SetCrimeGoldViolent(std::max(0,violent-left));
        }
        totalFine+=n;
    }
    auto summary=std::format("{}  {} {}  /  {} {:+}{}",tr("roadArrive"),tr("roadCount"),b.count,
        tr("roadDelay"),b.delay,tr("min"));
    lastReport=summary;
    if(b.delta[gold])lastReport+=std::format("  /  {} {:+}",tr("coins"),b.delta[gold]);
    if(totalFine)lastReport+=std::format("  /  {} {:+}",tr("roadPay"),totalFine);
    for(int i=1;i<supplyCount;i++)if(b.delta[i])
        lastReport+=std::format("  /  {} {:+}",tr(("roadItem"+std::to_string(i)).c_str()),b.delta[i]);
    if(b.clue&&!ruinHint.empty()){lastReport+="  /  "+ruinHint;RE::DebugNotification(ruinHint.c_str());}
    if(b.delivered)RE::DebugNotification(tr("roadDelivered").c_str());
    if(b.exposure)RE::DebugNotification(tr("roadFever").c_str());
    if(b.confiscated)RE::DebugNotification(tr("roadLost").c_str());
    if(settings.stories.tuning.summary)RE::DebugNotification(summary.c_str());
    spdlog::info("session {} {}",serial,lastReport);
}
