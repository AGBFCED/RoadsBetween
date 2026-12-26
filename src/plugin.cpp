#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <spdlog/sinks/basic_file_sink.h>
#include "network.hpp"
#include "passages.hpp"
#include "detour.hpp"
#include "projection.hpp"
#include "style.hpp"
#include "prompts.hpp"
#include "illustrations.hpp"
#include "mounted.hpp"
#include "runtime.hpp"
#include "combat.hpp"

namespace {
using namespace rb;
#if defined(ENABLE_SKYRIM_AE) && !defined(ENABLE_SKYRIM_SE)
static_assert(sizeof(RE::ControlMap)==0x130 && RE::UserEvents::INPUT_CONTEXT_ID::kTotal==18);
constexpr auto targetRuntime=rb::runtime::ae;
constexpr REL::Version gameVersion{1,6,1170,0};
constexpr REL::Version loaderVersion{2,2,6,0};
#elif defined(ENABLE_SKYRIM_SE) && !defined(ENABLE_SKYRIM_AE)
static_assert(sizeof(RE::ControlMap)==0x128 && RE::UserEvents::INPUT_CONTEXT_ID::kTotal==17);
constexpr auto targetRuntime=rb::runtime::se;
constexpr REL::Version gameVersion{1,5,97,0};
constexpr REL::Version loaderVersion{2,0,20,0};
#else
#error Select exactly one Skyrim runtime for each distribution
#endif
static_assert(gameVersion.pack()==targetRuntime.game&&loaderVersion.pack()==targetRuntime.skse);
static_assert(REL::Module::IsAE()==(targetRuntime.game==rb::runtime::ae.game));
bool compatible(const SKSE::QueryInterface* api){
    return api&&targetRuntime.accepts(api->RuntimeVersion().pack(),api->SKSEVersion(),api->IsEditor());
}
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
MountedCooldown mounted;
int prisonerMemory=0;
RoadMemory roadMemory{};
std::string lastReport,ruinHint;
Clock::time_point backInGame{};
double cachedDay=-1;
double gameDay(){
    auto calendar=RE::Calendar::GetSingleton();
    return calendar&&calendar->gameDaysPassed?calendar->GetDaysPassed():-1.;
}
Point position(Ref* ref){
    auto v=ref->GetPosition();
    return {v.x,v.y,v.z};
}
RE::NiPoint3 world(Point p){return {float(p.x),float(p.y),float(p.z)};}
#include "framework.hpp"
#include "locations.hpp"
void tell(const char* key){RE::DebugNotification(tr(key).c_str());}
void hideMap(){
    RE::UIMessageQueue::GetSingleton()->AddMessage(Map::MENU_NAME,RE::UI_MESSAGE_TYPE::kHide,nullptr);
}
#include "world.hpp"
#include "overlay.hpp"
bool isTravelling(){return trip.has_value()||pending.has_value();}

void discard(){
    clearHud();
    mapui::suppress(nullptr);
    cursorHidden(false);
    ++serial;trip.reset();pending.reset();retired.clear();input=Action::none;
    prisonerMemory=0;roadMemory={};lastReport.clear();ruinHint.clear();mounted={};backInGame={};cachedDay=-1;horseNoticeUntil={};
}
void endMap(Map*){
    mapui::suppress(nullptr);
    cursorHidden(false);
    clearHud();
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

// Leave mounted travel to the game. Only pair a confirmed horse trip with its end event.
bool onHorse(Player* player){
    RE::NiPointer<RE::Actor> horse;
    if(!player||!player->IsOnMount()||!player->GetMount(horse)||!horse)return false;
    auto race=horse->GetRace();
    return race&&horseRace(race->GetFormID(),race->formEditorID.c_str());
}
using TravelEnd=RE::TESFastTravelEndEvent;
struct MountedArrival:RE::BSTEventSink<TravelEnd>{
    Result ProcessEvent(const TravelEnd* event,RE::BSTEventSource<TravelEnd>*)override{
        std::scoped_lock lock(guard);
        if(event&&mounted.waiting){
            cachedDay=gameDay();
            if(mounted.finish(cachedDay))
                spdlog::info("mounted fast travel finished at day {:.6f}, cooldown {}h",cachedDay,horseHours);
        }
        return Result::kContinue;
    }
} mountedArrival;
void confirm(Confirm* cb,Msg reply){
    std::scoped_lock lock(guard);
    mounted.waiting=false;horseNoticeUntil={};
    if(static_cast<std::uint8_t>(reply)==1 && cb && cb->mapMenu){
        auto m=cb->mapMenu;
        auto marker=m->mapMarker.get();
        if(marker){
            spdlog::info("map confirmed {:X} origin {:X} marker world {:X} parent cell {}",marker->GetFormID(),
                worldOf(Player::GetSingleton()),worldOf(marker.get()),marker->GetParentCell()!=nullptr);
            if(isTravelling())reply=Msg::kUnk0;
            else if(auto player=Player::GetSingleton();inVehicle(player)){
                if(enabled&&horseHours&&onHorse(player)){
                    cachedDay=gameDay();
                    backInGame={};
                    auto left=mounted.confirm(cachedDay,horseHours);
                    if(left>0){
                        reply=Msg::kUnk0;
                        diagnostic=horseTime(left);
                        horseNotice=diagnostic;
                        horseNoticeUntil=Clock::now()+std::chrono::seconds(5);
                        if(!hudReady)RE::DebugNotification(diagnostic.c_str());
                        spdlog::info("mounted fast travel blocked, {} game minutes left",left);
                    }else spdlog::info("mounted fast travel confirmed {:X}",marker->GetFormID());
                }
            }else if(beginRoute(marker.get())){
                project(m,marker.get());
                mapui::suppress(m);
                reply=Msg::kUnk0;
            }else if(enabled&&blockFallback){
                reply=Msg::kUnk0;
                RE::DebugNotification(diagnostic.c_str());
            }
        }else if(enabled&&blockFallback){
            reject("noAnchor");reply=Msg::kUnk0;
            RE::DebugNotification(diagnostic.c_str());
        }
    }
    vanillaConfirm(cb,reply);
    if(trip)cursorHidden(true);
}
void animate(Map* m,float dt,std::uint32_t t){
    vanillaAnimate(m,dt,t);
    std::scoped_lock lock(guard);
    if(!trip)return;
    auto now=Clock::now();
    auto delta=std::chrono::duration<double>(now-frame).count();frame=now;
    auto ui=RE::UI::GetSingleton();
    bool paused=ui->IsMenuOpen("MessageBoxMenu")||ui->IsMenuOpen("Console")||smf::blocking();
    mapui::suppress(paused?nullptr:m);
    cursorHidden(!paused);
    if(paused)return;
    auto a=std::exchange(input,Action::none);
    auto before=trip->state;
    if(before==Phase::preview && a==Action::accept && !recheck(.5)){
        endMap(m);tell("blocked");return;
    }
    if(before==Phase::preview&&a==Action::accept){
        if(followCamera)focusDelay=std::min(.6,trip->cfg.seconds*.1);
        if(trip->cfg.force==1)forceNext=false;
        if(trip->cfg.force==2)forceVanilla=false;
    }
    auto beat=trip->tales.beat;
    bool waiting=trip->work.ending!=nullptr;
    if(before==Phase::scene&&a!=Action::none&&trip->tales.active==Tale::checkpoint){
        auto& site=trip->route.steps[trip->last].site;
        spdlog::info("session {} checkpoint owner {} side {} prisoner {} beat {} action {}",serial,
            site.owner,trip->cfg.stories.side,trip->tales.ledger.memory,int(beat),int(a));
    }
    trip->act(a);
    if(before==Phase::running){
        double wait=std::min(delta,focusDelay);focusDelay-=wait;
        trip->advance(delta-wait);
    }
    // Menu pauses must not consume the narration or carry a long frame into travel.
    if(before==Phase::activity&&!waiting)trip->advance(std::min(delta,.1));
    if(before!=trip->state||waiting!=(trip->work.ending!=nullptr)||(before==Phase::scene&&beat!=trip->tales.beat)){
        if(trip->state==Phase::scene&&before==Phase::running){
            if(trip->tales.active==Tale::flood||trip->tales.active==Tale::rockfall)bridgeRoute(*trip);
            spdlog::info("session {} roadside {} at {:.1f} min",serial,trip->card().title,trip->elapsed);
        }
        armed=now+std::chrono::milliseconds(220);
        if(trip->state==Phase::choice)spdlog::info("session {} encounter {}/{} {} evade {}%",serial,trip->encountersSeen,trip->encounterLimit(),
            trip->vanilla?"WETrigger":threatName(trip->threat),trip->cfg.avoid);
        spdlog::info("session {} phase {} elapsed {:.2f} count {}",serial,int(trip->state),trip->elapsed,trip->group);
    }
    if(trip->state==Phase::cancelled){endMap(m);return;}
    follow(m,delta);
    project(m,nullptr,delta);
    if(auto ticket=trip->take()){
        endMap(m);
        spdlog::info("stop {} time {:.3f}, {} {}, WETrigger {:X}",ticket->target.node,ticket->target.minutes,threatName(ticket->threat),ticket->count,ticket->target.trigger);
        if(simulate){
            auto result=tr("done")+"  "+timeText(startHour*60+ticket->target.minutes)+"  "+
               (ticket->target.trigger?tr("vanilla"):(ticket->count?threatText(ticket->threat,ticket->count):tr(ticket->ledger.meeting==Meeting::nazeem?"duelStart":"arrive")));
            RE::DebugNotification(result.c_str());
        }else if(recheck(.5) && clockAvailable()){
            passage.finish(*ticket);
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
    case RE::INPUT_DEVICE::kMouse:return prompts::mouseAction(trip->state,k);
    default:break;
    }
    return Action::none;
}
Result controls(RE::MenuControls* self,Events ev,Source* source){
    {
        std::scoped_lock lock(guard);
        auto ui=RE::UI::GetSingleton();
        if(mounted.arrival>=0)cachedDay=gameDay();
        // Drop a rejected vanilla request once normal gameplay resumes.
        // Time spent waiting for a loading screen does not count.
        if(mounted.waiting&&ui){
            if(ui->GameIsPaused()||ui->IsMenuOpen(Map::MENU_NAME)||ui->IsMenuOpen("Loading Menu"))backInGame={};
            else if(backInGame==Clock::time_point{})backInGame=Clock::now();
            else if(Clock::now()-backInGame>std::chrono::seconds(2))mounted.waiting=false;
        }
        if(ev&&*ev&&ui&&ui->IsMenuOpen(Map::MENU_NAME)&&!smf::blocking()){
            auto& device=promptDevice;
            for(auto e=ev?*ev:nullptr;e;e=e->next){
                if(auto b=e->AsButtonEvent();b&&b->IsDown()){
                    auto d=b->GetDevice();
                    if(trip&&trip->state==Phase::running&&d==RE::INPUT_DEVICE::kMouse)continue;
                    if(d==RE::INPUT_DEVICE::kGamepad)device.key(true);
                    if(d==RE::INPUT_DEVICE::kKeyboard||d==RE::INPUT_DEVICE::kMouse)device.key(false);
                }else if(auto move=e->AsMouseMoveEvent()){if(!trip)device.mouse(move->mouseInputX,move->mouseInputY);}
                else if(auto stick=e->AsThumbstickEvent())device.stick(stick->xValue,stick->yValue);
            }
        }
        if(trip && ui && ui->IsMenuOpen(Map::MENU_NAME) && !ui->IsMenuOpen("MessageBoxMenu") &&
           !ui->IsMenuOpen("Console")){
            if(!smf::blocking()&&Clock::now()>=armed){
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
        if(e->opening && e->menuName==Map::MENU_NAME){
            mounted.waiting=false;horseNoticeUntil={};
            auto devices=RE::BSInputDeviceManager::GetSingleton();
            promptDevice.pad=devices&&devices->IsGamepadEnabled()&&devices->IsGamepadConnected();
        }
        if(!e->opening && e->menuName==Map::MENU_NAME){
            endMap(nullptr);
            if(pending)queueTick();
        }
        return Result::kContinue;
    }
} menus;
void message(SKSE::MessagingInterface::Message* msg){
    using M=SKSE::MessagingInterface;
    std::scoped_lock lock(guard);
    if(msg->type==M::kPostLoad){
        if(!smf::bind())return;
        frameworkReady=true;
        smf::section(("Roads Between/"+tr("generalTab")).c_str(),settingsPage<generalTab>);
        smf::section(("Roads Between/"+tr("encounterTab")).c_str(),settingsPage<encounterTab>);
        smf::section(("Roads Between/"+tr("interfaceTab")).c_str(),settingsPage<interfaceTab>);
        smf::hud(renderTravel);
        spdlog::info("SKSE Menu Framework registered menu and HUD");
    }else if(msg->type==M::kDataLoaded && frameworkReady){
        buildCatalog();
        clockReady=clockAvailable()!=nullptr;
        spdlog::info("DataLoaded. Calendar callsites validated: {}",clockReady);
        if(!mainland.size())diagnostic=tr("noPath");
        REL::Relocation<uintptr_t> v{RE::VTABLE_MapMenu[0]},u{RE::VTABLE_MenuControls[0]},c{RE::VTABLE___FastTravelConfirmCallback[0]};
        REL::Relocation<uintptr_t> cursor{RE::VTABLE_CursorMenu[0]};
        displayCursor=cursor.write_vfunc(6,drawCursor);
        vanillaAnimate=v.write_vfunc(5,animate);
        vanillaControls=u.write_vfunc(1,controls);
        vanillaConfirm=c.write_vfunc(1,confirm);
        RE::UI::GetSingleton()->AddEventSink(&menus);
        RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<TravelEnd>(&mountedArrival);
    }else if(msg->type==M::kPreLoadGame || msg->type==M::kNewGame){
        discard();history={};
    }
}
void save(Ser* s){
    std::scoped_lock lock(guard);
    s->WriteRecord('RB15',2,roadMemory);
    if(prisonerMemory)s->WriteRecord('RBPM',1,prisonerMemory);
    if(history.until>0||hasActors(history))s->WriteRecord('RB01',1,history);
    for(auto& group:retired)s->WriteRecord('RBRT',1,group);
    if(mounted.arrival>=0)s->WriteRecord('RBHC',1,mounted.arrival);
}
void load(Ser* s){
    std::scoped_lock lock(guard);
    discard();history={};
    unsigned type,version,length;
    while(s->GetNextRecordInfo(type,version,length)){
        if(type=='RB15'&&version==1&&length==sizeof(LegacyRoadMemory)){
            LegacyRoadMemory old{};
            if(s->ReadRecordData(old)==sizeof(old)){
                auto memory=migrate(old);
                if(memory.valid())roadMemory=memory;
            }
        }
        if(type=='RB15'&&version==2&&length==sizeof(RoadMemory)){
            RoadMemory memory{};
            if(s->ReadRecordData(memory)==sizeof(memory)&&memory.valid())roadMemory=memory;
        }
        if(type=='RBPM'&&version==1&&length==sizeof(int)){
            int choice=0;
            if(s->ReadRecordData(choice)==sizeof choice&&choice>=-1&&choice<=1)prisonerMemory=choice;
        }
        if(type=='RBHC'&&version==1&&length==sizeof(double)){
            double day=-1;
            if(s->ReadRecordData(day)==sizeof day&&std::isfinite(day)&&day>=0)mounted.arrival=day;
        }
        if((type=='RB01'||type=='RBRT')&&version==1&&length==sizeof(History)){
            History h{};
            if(s->ReadRecordData(h)!=sizeof h)continue;
            for(int i=0;i<5;i++){
                unsigned id=0,base=0;
                if(h.ids[i] && s->ResolveFormID(h.ids[i],id) && s->ResolveFormID(h.bases[i],base)){
                    h.ids[i]=id;h.bases[i]=base;
                }else h.ids[i]=0;
            }
            if(type=='RB01')history=h;
            else if(hasActors(h))retired.push_back(h);
        }
    }
}
}
#ifdef ENABLE_SKYRIM_AE
// SKSE 2.2.6 reads this before Load. Keep an exact runtime list rather
// than advertising binary compatibility with every Address Library build.
extern "C" __declspec(dllexport) constinit SKSE::PluginVersionData SKSEPlugin_Version=[](){
    SKSE::PluginVersionData info{};
    info.PluginName("RoadsBetween");
    info.AuthorName("AGBFCED");
    info.PluginVersion({0,19,0,0});
    info.CompatibleVersions({gameVersion});
    info.UsesStructsPost629();
    info.MinimumRequiredXSEVersion(loaderVersion);
    return info;
}();
#endif
extern "C" __declspec(dllexport) bool SKSEPlugin_Query(const SKSE::QueryInterface* skse,SKSE::PluginInfo* info){
    if(!info)return false;
    info->infoVersion=SKSE::PluginInfo::kVersion;info->name="RoadsBetween";info->version=25;
    return compatible(skse);
}
extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSE::LoadInterface* skse){
    try{
        if(!compatible(skse)||!std::ifstream(targetRuntime.addressFile,std::ios::binary))return false;
        SKSE::Init(skse);
        auto folder=SKSE::log::log_directory();
        if(!folder)return false;
        spdlog::set_default_logger(spdlog::basic_logger_mt("RB",(*folder/"RoadsBetween.log").string(),true));
        spdlog::flush_on(spdlog::level::info);
        auto v=readFile("RoadsBetween.ini");
        if(!std::ifstream("Data/SKSE/Plugins/SKSEMenuFramework.dll",std::ios::binary)){
            spdlog::error("Required SKSE Menu Framework 3 is missing");return false;
        }
        auto number=[&](const char* k,int low,int high,int fallback){
            if(!v.contains(k))return fallback;
            try{return std::clamp(std::stoi(v.at(k)),low,high);}catch(...){return fallback;}
        };
        enabled=number("Enabled",0,1,1);
        blockFallback=number("BlockFallback",0,1,1);
        simulate=number("Version",1,2,1)==2&&number("Mode",1,2,2)==1;
        seconds=number("Seconds",6,30,12);
        shortTenths=number("ShortTenths",10,50,15);
        horseHours=number("HorseCooldownHours",0,336,72);
        settings.maxEncounters=number("MaxEncounters",0,10,3);
        settings.gapMinutes=number("EncounterGapMinutes",0,120,15);
        storiesEnabled=number("RoadStories",0,1,1);
        settings.stories.chance=number("StoryChance",0,100,18);
        auto& pref=settings.stories.tuning;
        pref.lessonXP=number("LessonXP",0,1,1);pref.lessonRate=number("LessonRate",0,200,100);
        pref.recent=number("Recent",0,1,1);pref.chains=number("FollowUps",0,1,1);
        pref.summary=number("Summary",0,1,1);pref.effects=number("Effects",0,1,1);
        for(int i=0;i<4;i++)pref.weights[i]=number(weightKeys[i],0,200,100);
        for(int i=1;i<historySize;i++){
            pref.hours[i]=number((std::string("Hours_")+historyName(i)).c_str(),0,720,72);
            pref.grades[i]=number((std::string("Grade_")+historyName(i)).c_str(),0,3,pref.grades[i]);
        }
        settings.stories.escapeRisk=number("EscapeRisk",0,100,30);
        settings.stories.checkRisk=number("CheckRisk",0,100,25);
        settings.stories.redChance=number("RedChance",0,100,20);
        settings.stories.maiqDanger=number("MaiqDanger",0,100,40);
        for(size_t i=1;i<taleNames.size();i++)settings.stories.allow[i]=number(taleNames[i],0,1,1);
        for(size_t i=1;i<taleNames.size();i++)
            settings.stories.rates[i]=number(rateKey(taleNames[i]).c_str(),-1,100,-1);
        for(size_t i=0;i<rb::names.size();i++)
            settings.rates[i]=number(rateKey(rb::names[i]).c_str(),-1,100,-1);
        settings.chance=number("Chance",0,100,10);
        followCamera=number("FollowCamera",0,1,1);
        for(size_t i=0;i<rb::names.size();i++)settings.allowed[i]=number(rb::names[i],0,1,1);
        settings.vanillaChance=number("VanillaChance",0,100,25);
        encounters=number("Encounters",0,1,1);vanillaEvents=number("Vanilla",0,1,1);
        showRoute=number("ShowRoute",0,1,1);
        english=v["Language"]=="en";
        words=readFile("en.txt");
        if(!english)for(auto& [k,s]:readFile("ko.txt"))words[k]=s;
        reloadStyle();
        logEnabled=number("Log",0,1,1);
        if(!logEnabled)spdlog::set_level(spdlog::level::off);
        spdlog::info("Roads Between 0.19.0 | Steam {} | enabled={} simulation={} attacks={} vanilla={}",targetRuntime.version,enabled,simulate,encounters,vanillaEvents);
        auto s=SKSE::GetSerializationInterface();
        s->SetUniqueID('RBtw');s->SetSaveCallback(save);s->SetLoadCallback(load);
        s->SetRevertCallback([](Ser*){std::scoped_lock lock(guard);discard();history={};});
        return SKSE::GetMessagingInterface()->RegisterListener(message);
    }catch(const std::exception& e){spdlog::error("init: {}",e.what());return false;}
}
