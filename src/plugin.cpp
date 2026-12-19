#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <spdlog/sinks/basic_file_sink.h>
#include "road.hpp"

namespace {
using namespace rb;
using Map=RE::MapMenu;
using Clock=std::chrono::steady_clock;
using Player=RE::PlayerCharacter;
using Ser=SKSE::SerializationInterface;
using Ref=RE::TESObjectREFR;
using VM=RE::BSScript::Internal::VirtualMachine;
using Callback=RE::BSScript::IStackCallbackFunctor;
constexpr auto directory="Data/SKSE/Plugins/RoadsBetween/";
constexpr unsigned riverID=0x162A4, cityID=0x162CE;
std::map<std::string,std::string> words;
auto& tr(const char* key){return words.at(key);}
std::map<std::string,std::string> readFile(std::string name){
    std::ifstream in(directory+name);
    if(!in)throw std::runtime_error(name);
    std::map<std::string,std::string> values;
    for(std::string row;std::getline(in,row);){
        if(row.empty()||row.front()==';')continue;
        auto i=row.find('=');
        if(i!=std::string::npos)values[row.substr(0,i)]=row.substr(i+1);
    }
    return values;
}
int mode=1,probe=0;
Config cfg;
std::recursive_mutex guard;
std::optional<Session> trip;
std::uint64_t serial=0;
Point origin{};
double startHour=0, startDay=0;
unsigned destID=0;
Action input=Action::none;
Clock::time_point frame,armed;
std::mt19937 engine{std::random_device{}()};
struct History {
    double until=0;
    unsigned ids[5]{},bases[5]{};
} history;
Point position(Ref* ref){
    auto v=ref->GetPosition();
    return {v.x,v.y,v.z};
}
RE::NiPoint3 world(Point p){return {float(p.x),float(p.y),float(p.z)};}
bool eligible(Player* p) {
    return p && p->GetWorldspace() && p->GetWorldspace()->GetFormID()==0x3C &&
           p->GetParentCell() && !p->GetParentCell()->IsInteriorCell() &&
           !p->IsOnMount() && !p->IsDead() && !p->IsInCombat() &&
           !p->IsOverEncumbered() && !p->IsInKillMove() && !p->IsSwimming() &&
           RE::ControlMap::GetSingleton()->IsMovementControlsEnabled();
}
bool discovered(Ref* ref){
    auto ex=ref ? ref->extraList.GetByType<RE::ExtraMapMarker>():nullptr;
    using Flags=RE::MapMarkerData::Flag;
    return ex && ex->mapData && ex->mapData->flags.all(Flags::kVisible,Flags::kCanTravelTo);
}
bool recheck(double tolerance) {
    auto p=Player::GetSingleton();
    auto cal=RE::Calendar::GetSingleton();
    return eligible(p) && distance(position(p),origin)<100 &&
        discovered(RE::TESForm::LookupByID<Ref>(destID)) &&
        cal && cal->timeScale && cal->GetTimescale()>0 &&
        std::abs(cal->GetDaysPassed()-startDay)*1440<tolerance;
}
void tell(const char* key){RE::DebugNotification(tr(key).c_str());}
void hideMap(){
    RE::UIMessageQueue::GetSingleton()->AddMessage(Map::MENU_NAME,RE::UI_MESSAGE_TYPE::kHide,nullptr);
}
#include "world.hpp"
#include "overlay.hpp"

void discard(){
    ++serial;trip.reset();pending.reset();input=Action::none;
}
void endMap(Map* m){
    removeOverlay(m);
    trip.reset();input=Action::none;
}
using Confirm=RE::FastTravelConfirmCallback;
using Msg=RE::IMessageBoxCallback::Message;
using Source=RE::BSTEventSource<RE::InputEvent*>;
using Result=RE::BSEventNotifyControl;
using Events=RE::InputEvent* const*;
void confirm(Confirm*,Msg);
void animate(Map*,float,std::uint32_t);
Result controls(RE::MenuControls*,Events,Source*);
REL::Relocation<decltype(confirm)> vanillaConfirm;
REL::Relocation<decltype(animate)> vanillaAnimate;
REL::Relocation<decltype(controls)> vanillaControls;

bool preview(Map* m,Ref* marker) {
    auto id=marker->GetFormID();
    if(mode==0 || (id!=cityID && id!=riverID) || !discovered(marker))return false;
    auto p=Player::GetSingleton();
    auto cal=RE::Calendar::GetSingleton();
    if(!eligible(p)||!m->worldSpace||m->worldSpace->GetFormID()!=0x3C || !cal ||
        !cal->gameDaysPassed||!cal->gameHour||!cal->timeScale||!m->uiMovie)return false;
    auto route=plan(position(p),id==cityID?gate:river);
    if(!route)return false;
    origin=position(p);destID=id;startHour=cal->GetHour();startDay=cal->GetDaysPassed();
    auto opts=cfg;
    if(startDay<history.until){opts.chance=0;opts.force=0;}
    trip.emplace(std::move(*route),opts,engine());
    input=Action::none;
    frame=Clock::now();armed=frame+std::chrono::milliseconds(350);
    if(!draw(m)){ spdlog::warn("overlay unavailable, keeping vanilla travel");endMap(m);return false; }
    spdlog::info("session {} Tamriel -> {:X} minutes {:.2f} hour {:.3f}",++serial,id,trip->route.total(),startHour);
    return true;
}
void confirm(Confirm* cb,Msg reply){
    std::scoped_lock lock(guard);
    if(static_cast<std::uint8_t>(reply)==1 && cb && cb->mapMenu){
        auto m=cb->mapMenu;
        auto marker=m->mapMarker.get();
        if(marker){
            spdlog::info("map confirmed {:X}",marker->GetFormID());
            if(trip || pending || preview(m,marker.get()))reply=Msg::kUnk0;
        }
    }
    vanillaConfirm(cb,reply);
}
void animate(Map* m,float dt,std::uint32_t t){
    vanillaAnimate(m,dt,t);
    std::scoped_lock lock(guard);
    if(!trip)return;
    auto now=Clock::now();
    auto delta=std::chrono::duration<double>(now-frame).count();frame=now;
    if(RE::UI::GetSingleton()->IsMenuOpen("MessageBoxMenu"))return;
    auto a=std::exchange(input,Action::none);
    auto before=trip->state;
    if(before==Phase::preview && a==Action::accept && !recheck(.5)){
        endMap(m);tell("blocked");return;
    }
    trip->act(a);
    if(before==Phase::running)trip->advance(delta);
    if(before!=trip->state){
        armed=now+std::chrono::milliseconds(220);
        spdlog::info("session {} phase {} elapsed {:.2f} count {}",serial,int(trip->state),trip->elapsed,trip->group);
    }
    if(trip->state==Phase::cancelled){endMap(m);return;}
    if(!draw(m)){endMap(m);tell("failed");return;}
    if(auto ticket=trip->take()){
        endMap(m);
        spdlog::info("stop {} time {:.3f}, bandits {}",ticket->target.node,ticket->target.minutes,ticket->count);
        if(mode==1){
            auto result=tr("done")+"  "+timeText(startHour*60+ticket->target.minutes)+"  "+
               (ticket->count?std::to_string(ticket->count)+tr("people"):tr("arrive"));
            RE::DebugNotification(result.c_str());
        }else if(recheck(.5) && clockAvailable()){
            pending.emplace(*ticket);hideMap();
        }else tell("blocked");
    }
}
Action key(RE::ButtonEvent* b){
    if(!b->IsDown())return Action::none;
    auto k=b->GetIDCode();
    switch(b->GetDevice()){
    case RE::INPUT_DEVICE::kKeyboard:
        if(k==28||k==18||k==156)return Action::accept;
        if(k==1||k==15)return Action::back;
        if(k==19)return Action::stop;
        break;
    case RE::INPUT_DEVICE::kGamepad:
        if(k==0x1000)return Action::accept;
        if(k==0x2000)return Action::back;
        if(k==0x4000)return Action::stop;
        break;
    case RE::INPUT_DEVICE::kMouse:
        if(k==0)return trip->state==Phase::running?Action::stop:Action::accept;
        if(k==1)return Action::back;
        break;
    default:break;
    }
    return Action::none;
}
Result controls(RE::MenuControls* self,Events ev,Source* source){
    {
        std::scoped_lock lock(guard);
        auto ui=RE::UI::GetSingleton();
        if(trip && ui && ui->IsMenuOpen(Map::MENU_NAME) && !ui->IsMenuOpen("MessageBoxMenu") &&
           !ui->IsMenuOpen("Console")){
            if(Clock::now()>=armed){
                for(auto e=ev?*ev:nullptr;e&&input==Action::none;e=e->next)
                    if(auto b=e->AsButtonEvent())input=key(b);
            }
            return Result::kContinue;
        }
        if(pending)queueTick();
    }
    return vanillaControls(self,ev,source);
}
struct Menus: RE::BSTEventSink<RE::MenuOpenCloseEvent>{
    Result ProcessEvent(const RE::MenuOpenCloseEvent* e,RE::BSTEventSource<RE::MenuOpenCloseEvent>*)override{
        std::scoped_lock lock(guard);
        if(e->opening && e->menuName=="Main Menu")discard();
        if(!e->opening && e->menuName==Map::MENU_NAME){
            trip.reset();input=Action::none;
            if(pending)queueTick();
        }
        return Result::kContinue;
    }
} menus;
void message(SKSE::MessagingInterface::Message* msg){
    using M=SKSE::MessagingInterface;
    std::scoped_lock lock(guard);
    if(msg->type==M::kPostLoad){
        REL::Relocation<uintptr_t> v{RE::VTABLE___FastTravelConfirmCallback[0]};
        vanillaConfirm=v.write_vfunc(1,confirm);
    }else if(msg->type==M::kDataLoaded){
        if(mode){
            REL::Relocation<uintptr_t> v{RE::VTABLE_MapMenu[0]},u{RE::VTABLE_MenuControls[0]};
            vanillaAnimate=v.write_vfunc(5,animate);
            vanillaControls=u.write_vfunc(1,controls);
            RE::UI::GetSingleton()->AddEventSink(&menus);
        }
        if(mode==2)spdlog::info("DataLoaded. Calendar callsites validated: {}",clockAvailable()!=nullptr);
        else spdlog::info("DataLoaded. No world changes");
    }else if(msg->type==M::kPreLoadGame || msg->type==M::kNewGame){
        discard();history={};
    }
}
void save(Ser* s){
    std::scoped_lock lock(guard);
    if(history.until>0)s->WriteRecord('RB01',1,history);
}
void load(Ser* s){
    std::scoped_lock lock(guard);
    discard();history={};
    unsigned type,version,length;
    while(s->GetNextRecordInfo(type,version,length)){
        if(type=='RB01'&&version==1&&length==sizeof(History)){
            History h{};
            if(s->ReadRecordData(h)!=sizeof h)continue;
            for(int i=0;i<5;i++){
                unsigned id=0,base=0;
                if(h.ids[i] && s->ResolveFormID(h.ids[i],id) && s->ResolveFormID(h.bases[i],base)){
                    h.ids[i]=id;h.bases[i]=base;
                }else h.ids[i]=0;
            }
            history=h;
        }
    }
}
}
extern "C" __declspec(dllexport) bool SKSEPlugin_Query(const SKSE::QueryInterface* skse,SKSE::PluginInfo* info){
    info->infoVersion=SKSE::PluginInfo::kVersion;info->name="RoadsBetween";info->version=1;
    return !skse->IsEditor() && skse->RuntimeVersion()==SKSE::RUNTIME_SSE_1_5_97 &&
        skse->SKSEVersion()==0x02000140;
}
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSE::LoadInterface* skse){
    try{
        if(!std::ifstream("Data/SKSE/Plugins/version-1-5-97-0.bin",std::ios::binary))return false;
        SKSE::Init(skse);
        auto folder=SKSE::log::log_directory();
        if(!folder)return false;
        spdlog::set_default_logger(spdlog::basic_logger_mt("RB",(*folder/"RoadsBetween.log").string(),true));
        spdlog::flush_on(spdlog::level::info);
        auto v=readFile("RoadsBetween.ini");
        auto number=[&](const char* k,int low,int high){return std::clamp(std::stoi(v.at(k)),low,high);};
        mode=number("Mode",0,2);probe=number("Probe",0,2);
        cfg={number("Chance",0,100),number("Avoid",0,100),number("ForceZone",0,gate),double(number("Seconds",6,18))};
        if(cfg.force && !zone(cfg.force))throw std::runtime_error("ForceZone");
        words=readFile("en.txt");
        if(v.at("Language")=="ko")for(auto& [k,s]:readFile("ko.txt"))words[k]=s;
        if(!number("Log",0,1))spdlog::set_level(spdlog::level::off);
        spdlog::info("Roads Between dev 0.1 | SE 1.5.97 SKSE 2.0.20 mode {} probe {}",mode,probe);
        auto s=SKSE::GetSerializationInterface();
        s->SetUniqueID('RBtw');s->SetSaveCallback(save);s->SetLoadCallback(load);
        s->SetRevertCallback([](Ser*){std::scoped_lock lock(guard);discard();history={};});
        return SKSE::GetMessagingInterface()->RegisterListener(message);
    }catch(const std::exception& e){spdlog::error("init: {}",e.what());return false;}
}
