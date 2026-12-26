// The framework owns the ImGui context. Only its exported C ABI is used.
// Register after all SKSE DLLs have loaded (RoadsBetween sorts before SKSEMenuFramework).
namespace smf {
using Vec=rb::screen::XY;
struct Viewport {uint32_t id,flags;Vec pos,size;};
using Render=void(__stdcall*)();
void (*section)(const char*,Render);
int64_t (*hud)(Render);
bool (*blocking)();
bool (*colorEdit)(const char*,float*,int);
bool (*sliderFloat)(const char*,float*,float,float,const char*,int);
void (*available)(Vec*);
bool (*checkbox)(const char*,bool*);
bool (*slider)(const char*,int*,int,int,const char*,int);
void (*width)(float);
bool (*button)(const char*,Vec);
void (*text)(const char*,const char*);
void (*separator)();
void (*sameLine)(float,float);
void (*wrap)(float);
void (*unwrap)();
Viewport* (*viewport)();
void* (*foreground)();
float (*fontSize)();
void* (*currentFont)();
const void* (*findGlyph)(void*,unsigned short);
std::string divider(){
    auto font=currentFont?currentFont():nullptr;
    return font&&findGlyph&&findGlyph(font,0xB7)?" · ":" / ";
}
void (*measure)(Vec*,const char*,const char*,bool,float);
void (*line)(void*,Vec,Vec,unsigned,float);
void (*circle)(void*,Vec,float,unsigned,int);
void (*rect)(void*,Vec,Vec,unsigned,float,int);
void (*drawText)(void*,const void*,float,Vec,unsigned,const char*,const char*,float,const void*);
void* (*loadTexture)(const char*,Vec*);
void (*disposeTexture)(const char*);
void (*drawImage)(void*,void*,Vec,Vec,Vec,Vec,unsigned);
void (*mouseCursor)(int);
bool refreshTextures=true;
bool bind(){
    auto dll=REX::W32::GetModuleHandleW(L"SKSEMenuFramework.dll");
    if(!dll){spdlog::error("Required SKSEMenuFramework.dll not loaded");return false;}
    auto get=[&](auto& fn,const char* symbol){
        fn=reinterpret_cast<std::remove_reference_t<decltype(fn)>>(REX::W32::GetProcAddress(dll,symbol));
        if(!fn)spdlog::error("Missing SKSE Menu Framework export: {}",symbol);
        return fn!=nullptr;
    };
    get(currentFont,"igGetFont");
    get(findGlyph,"ImFont_FindGlyphNoFallback");
    get(sameLine,"igSameLine");
    get(mouseCursor,"igSetMouseCursor");
    get(loadTexture,"LoadTexture");
    get(disposeTexture,"DisposeTexture");
    get(drawImage,"ImDrawList_AddImage");
    return get(colorEdit,"igColorEdit3")&&
        get(sliderFloat,"igSliderFloat")&&get(available,"igGetContentRegionAvail")&&get(section,"AddSectionItem")&&get(hud,"RegisterHudElement")&&
        get(blocking,"IsAnyBlockingWindowOpened")&&get(checkbox,"igCheckbox")&&
        get(slider,"igSliderInt")&&get(width,"igSetNextItemWidth")&&get(button,"igButton")&&
        get(text,"igTextUnformatted")&&get(separator,"igSeparator")&&
        get(wrap,"igPushTextWrapPos")&&get(unwrap,"igPopTextWrapPos")&&
        get(viewport,"igGetMainViewport")&&get(foreground,"igGetForegroundDrawList_Nil")&&
        get(fontSize,"igGetFontSize")&&get(measure,"igCalcTextSize")&&
        get(line,"ImDrawList_AddLine")&&get(circle,"ImDrawList_AddCircleFilled")&&
        get(rect,"ImDrawList_AddRectFilled")&&get(drawText,"ImDrawList_AddText_FontPtr");
}
void label(const std::string& s){wrap(0);text(s.c_str(),nullptr);unwrap();}
void range(const char* key,int& value,int low,int high,const char* format){
    width(9*fontSize());slider(tr(key).c_str(),&value,low,high,format,0);
}
}
std::string destination,sourceName,diagnostic;
std::atomic<bool> hudReady=false;
bool frameworkReady=false,clockReady=false,showRoute=true,english=false;
bool isTravelling();
Network mainland,island;
unsigned solstheim=0,travelWorld=0,anchorID=0,originWorld=0;
int seconds=12,shortTenths=15,horseHours=72;
std::string horseTime(int minutes){
    return std::format("{}  {}  {}{} {}{}",tr("horseRest"),tr("horseRemaining"),minutes/60,tr("hours"),minutes%60,tr("min"));
}
bool followCamera=true;
std::string threatText(Threat t,int size){
    return tr(threatName(t))+"  "+std::to_string(size)+tr(typeIndex(t)>=3&&typeIndex(t)<=typeIndex(Threat::troll)||t==Threat::spider?"animals":"people");
}
Config settings;
std::string rateKey(const char* key){return std::string("Rate_")+key;}
bool storiesEnabled=true;
int sampleTale=0,storySelection=16;
const char* historyName(int i){
    if(i==vanillaEvent)return "vanilla";
    return i<firstAttack?taleNames[i]:rb::names[i-firstAttack];
}
constexpr const char* weightKeys[]={"CombatWeight","PeaceWeight","WildWeight","CrimeWeight"};
constexpr const char* weightLabels[]={"roadCombat","roadPeace","roadWild","roadCrime"};
bool enabled=true,simulate=false,encounters=true,forceNext=false;
bool vanillaEvents=true,forceVanilla=false;
bool logEnabled=true,blockFallback=true;
TravelStyle style;
bool styleDirty=false;
constexpr auto stylePath="Data/Interface/RoadsBetween/Travel.ini";
bool reloadStyle(){
    std::ifstream input(stylePath);
    TravelStyle loaded;
    if(!input||!loaded.read(input)){spdlog::warn("Travel.ini unavailable or invalid");return false;}
    style=loaded;styleDirty=false;smf::refreshTextures=true;return true;
}
std::string saveStatus;
void saveSettings(){
    try{
        auto path=std::filesystem::path(directory)/"RoadsBetween.ini";
        std::ofstream out(path,std::ios::trunc);
        out.exceptions(std::ios::failbit|std::ios::badbit);
        out<<"Version=2\nEnabled="<<enabled<<"\nBlockFallback="<<blockFallback<<"\nMode="<<(simulate?1:2)<<"\nLanguage="<<(english?"en":"ko")
           <<"\nEncounters="<<encounters<<"\nChance="<<settings.chance<<"\nFollowCamera="<<followCamera
           <<"\nHorseCooldownHours="<<horseHours<<"\nMaxEncounters="<<settings.maxEncounters
           <<"\nEncounterGapMinutes="<<settings.gapMinutes
           <<"\nVanilla="<<vanillaEvents<<"\nVanillaChance="<<settings.vanillaChance
           <<"\nSeconds="<<seconds<<"\nShortTenths="<<shortTenths<<"\nShowRoute="<<showRoute<<"\nLog="<<logEnabled<<"\n";
        for(size_t i=0;i<rb::names.size();i++)out<<rb::names[i]<<"="<<settings.allowed[i]<<"\n";
        out<<"RoadStories="<<storiesEnabled<<"\nStoryChance="<<settings.stories.chance<<"\n";
        auto& pref=settings.stories.tuning;
        out<<"LessonXP="<<pref.lessonXP<<"\nLessonRate="<<pref.lessonRate<<"\n";
        out<<"Recent="<<pref.recent<<"\nFollowUps="<<pref.chains<<"\nSummary="<<pref.summary<<"\nEffects="<<pref.effects<<"\n";
        for(int i=0;i<4;i++)out<<weightKeys[i]<<"="<<pref.weights[i]<<"\n";
        for(int i=1;i<historySize;i++)out<<"Hours_"<<historyName(i)<<"="<<pref.hours[i]<<"\nGrade_"<<historyName(i)<<"="<<pref.grades[i]<<"\n";
        out<<"EscapeRisk="<<settings.stories.escapeRisk<<"\n";
        out<<"CheckRisk="<<settings.stories.checkRisk<<"\n";
        out<<"RedChance="<<settings.stories.redChance<<"\n";
        out<<"MaiqDanger="<<settings.stories.maiqDanger<<"\n";
        for(size_t i=1;i<taleNames.size();i++)out<<taleNames[i]<<"="<<settings.stories.allow[i]<<"\n";
        for(size_t i=0;i<rb::names.size();i++)out<<rateKey(rb::names[i])<<"="<<settings.rates[i]<<"\n";
        for(size_t i=1;i<taleNames.size();i++)out<<rateKey(taleNames[i])<<"="<<settings.stories.rates[i]<<"\n";
        out.close();
        if(styleDirty){
            std::ifstream source(stylePath);
            if(!source)throw std::runtime_error(stylePath);
            auto next=style.updated(source);
            if(source.bad())throw std::runtime_error(stylePath);
            source.close();
            std::ofstream target(stylePath,std::ios::trunc);
            target.exceptions(std::ios::failbit|std::ios::badbit);
            target<<next;
            target.close();
            styleDirty=false;
        }
        saveStatus=tr("saved");
    }catch(...){saveStatus=tr("writeError");}
}
void generalTab(){
    using namespace smf;
    checkbox(tr("enable").c_str(),&enabled);
    checkbox(tr("blockFallback").c_str(),&blockFallback);
    checkbox(tr("simulation").c_str(),&simulate);
    checkbox(tr("follow").c_str(),&followCamera);
    separator();
    float minimum=shortTenths*.1f;
    width(9*fontSize());
    if(sliderFloat(tr("shortTime").c_str(),&minimum,1,5,"%.1f s",0))
        shortTenths=int(std::lround(std::clamp(minimum,1.f,5.f)*10));
    range("seconds",seconds,6,30,"%d s");
    label(std::format("{}   30{}  {:.1f}s    /    120{}  {:.1f}s",tr("timing"),tr("min"),
        animationSeconds(30,seconds,shortTenths),tr("min"),animationSeconds(120,seconds,shortTenths)));
    separator();
    range("horseHours",horseHours,0,336,"%d h");
    horseHours=std::clamp(horseHours,0,336);
    label(tr("horseHint"));
    if(enabled&&horseHours&&(mounted.arrival<0||cachedDay>=0)){
        auto left=mounted.remaining(cachedDay,horseHours);
        label(left?horseTime(left):tr("horseReady"));
    }
    separator();
    if(checkbox(tr("log").c_str(),&logEnabled))spdlog::set_level(logEnabled?spdlog::level::info:spdlog::level::off);
    label(tr("network")+"  "+std::to_string(mainland.size())+"  /  "+std::to_string(island.size()));
    label(tr("clock")+"  "+tr(clockReady?"ok":"unavailable"));
    if(!lastReport.empty())label(lastReport);
    if(!diagnostic.empty())label(tr("last")+"  "+diagnostic);
}
void rateRow(const char* key,bool& enabledType,int& rate,int shared){
    using namespace smf;
    auto id=rateKey(key);
    checkbox((tr(key)+"##on_"+id).c_str(),&enabledType);
    if(!enabledType)return;
    bool custom=rate>=0;
    Vec room{};available(&room);
    float unit=fontSize();
    if(sameLine&&room.x>unit*28)sameLine(15*unit,-1);
    if(checkbox((tr("ownRate")+"##custom_"+id).c_str(),&custom))
        rate=custom?std::clamp(shared,0,100):-1;
    if(!custom)return;
    if(sameLine&&room.x>unit*14)sameLine(0,-1);
    width(8*unit);
    slider(("##"+id).c_str(),&rate,0,100,"%d%%",0);
    rate=std::clamp(rate,0,100);
}
void encounterTab(){
    using namespace smf;
    range("maxEncounters",settings.maxEncounters,0,10,"%d");
    settings.maxEncounters=std::clamp(settings.maxEncounters,0,10);
    label(tr("maxHint"));
    if(!settings.maxEncounters)forceNext=forceVanilla=false;
    if(settings.maxEncounters>1){
        range("gapMinutes",settings.gapMinutes,0,120,"%d min");
        settings.gapMinutes=std::clamp(settings.gapMinutes,0,120);
        label(tr("gapHint"));
    }
    separator();
    label(tr("rateHelp"));
    checkbox(tr("encounters").c_str(),&encounters);
    if(encounters){
        range("chance",settings.chance,0,100,"%d%%");
        for(size_t i=0;i<rb::names.size();i++)rateRow(rb::names[i],settings.allowed[i],settings.rates[i],settings.chance);
        label(tr("storyHint"));
        if(checkbox(tr("forceNext").c_str(),&forceNext)&&forceNext)forceVanilla=false;
    }
    separator();
    checkbox(tr("vanilla").c_str(),&vanillaEvents);
    if(vanillaEvents){
        range("vanillaChance",settings.vanillaChance,0,100,"%d%%");
        if(checkbox(tr("forceVanilla").c_str(),&forceVanilla)&&forceVanilla)forceNext=false;
    }
    separator();
    checkbox(tr("stories").c_str(),&storiesEnabled);
    if(storiesEnabled){
        range("storyChance",settings.stories.chance,0,100,"%d%%");
        if(simulate){
            range("demoStory",sampleTale,0,lastStory,"%d");
            sampleTale=std::clamp(sampleTale,0,lastStory);
            label(tr("demoHint")+"  "+tr(taleNames[sampleTale]));
        }
        range("escapeRisk",settings.stories.escapeRisk,0,100,"%d%%");
        settings.stories.escapeRisk=std::clamp(settings.stories.escapeRisk,0,100);
        range("checkRisk",settings.stories.checkRisk,0,100,"%d%%");
        settings.stories.checkRisk=std::clamp(settings.stories.checkRisk,0,100);
        range("redChance",settings.stories.redChance,0,100,"%d%%");
        settings.stories.redChance=std::clamp(settings.stories.redChance,0,100);
        label(tr("maiqRateHint"));
        range("maiqDanger",settings.stories.maiqDanger,0,100,"%d%%");
        settings.stories.maiqDanger=std::clamp(settings.stories.maiqDanger,0,100);
        auto& pref=settings.stories.tuning;
        separator();
        checkbox(tr("lessonXp").c_str(),&pref.lessonXP);
        if(pref.lessonXP){
            range("lessonRate",pref.lessonRate,0,200,"%d%%");
            pref.lessonRate=std::clamp(pref.lessonRate,0,200);
            label(tr("lessonHint"));
        }
        separator();label(tr("roadCategory"));
        for(int i=0;i<4;i++){
            range(weightLabels[i],pref.weights[i],0,200,"%d%%");
            pref.weights[i]=std::clamp(pref.weights[i],0,200);
        }
        checkbox(tr("roadRecent").c_str(),&pref.recent);
        checkbox(tr("roadChains").c_str(),&pref.chains);
        label(tr("storyControls"));
        label(tr("followHint"));
    }
    {
        auto& pref=settings.stories.tuning;
        separator();label(tr("roadInfo"));
        range("roadPage",storySelection,1,vanillaEvent,"%d");
        storySelection=std::clamp(storySelection,1,vanillaEvent);
        if(button(tr("roadPrev").c_str(),{}))storySelection=storySelection==1?vanillaEvent:storySelection-1;
        if(sameLine)sameLine(0,-1);
        if(button(tr("roadNext").c_str(),{}))storySelection=storySelection==vanillaEvent?1:storySelection+1;
        int i=menuIndex(storySelection);
        auto key=historyName(i);
        if(i<firstAttack){
            rateRow(key,settings.stories.allow[i],settings.stories.rates[i],settings.stories.chance);
            if(i>=16)label(tr(adventures[i-16].body));
        }else label(tr(key));
        range("roadHours",pref.hours[i],0,720,"%d h");pref.hours[i]=std::clamp(pref.hours[i],0,720);
        if(i!=vanillaEvent){
        range("roadGrade",pref.grades[i],0,3,"%d");pref.grades[i]=std::clamp(pref.grades[i],0,3);
        label(tr(("roadGrade"+std::to_string(pref.grades[i])).c_str())+" / "+tr(weightLabels[category(i)]));
        label(tr("roadDelayHint"));
        }
    }
    label(tr("evade"));
    label(tr("forceHint"));
}
void interfaceTab(){
    smf::checkbox(tr("roadSummary").c_str(),&settings.stories.tuning.summary);
    smf::checkbox(tr("roadEffects").c_str(),&settings.stories.tuning.effects);
    using namespace smf;
    checkbox(tr("showRoute").c_str(),&showRoute);
    auto toggle=[](const char* key,bool& value){
        if(checkbox(tr(key).c_str(),&value)){styleDirty=true;return true;}
        return false;
    };
    toggle("showTime",style.times);
    toggle("showSky",style.sky);
    if(style.sky){
        int size=style.skyScale;
        range("skyScale",size,60,100,"%d%%");
        size=std::clamp(size,60,100);
        if(size!=style.skyScale){style.skyScale=size;styleDirty=true;}
    }
    toggle("showHints",style.hints);
    toggle("showStops",style.stops);
    if(toggle("usePNG",style.png))refreshTextures=true;
    if(style.png&&toggle("showArt",style.pictures))refreshTextures=true;
    if(style.png&&style.pictures){
        int size=style.artScale;
        range("artScale",size,TravelStyle::artMin,TravelStyle::artMax,"%d%%");
        size=std::clamp(size,TravelStyle::artMin,TravelStyle::artMax);
        if(size!=style.artScale){style.artScale=size;styleDirty=true;}
        if(button(tr("artNative").c_str(),{})){style.artScale=100;styleDirty=true;}
        if(style.artScale>100)label(tr("artEnlarged"));
    }
    separator();
    label(tr("rgb"));
    auto edit=[](const char* key,unsigned& value){
        auto rgb=TravelStyle::rgb(value);
        Vec space{};available(&space);
        width(std::clamp(space.x-8*fontSize(),9*fontSize(),16*fontSize()));
        // ImGuiColorEditFlags_NoOptions | DisplayRGB | Uint8 | InputRGB
        if(colorEdit(tr(key).c_str(),rgb.data(),(1<<3)|(1<<20)|(1<<23)|(1<<27))){
            value=TravelStyle::withRGB(value,rgb);
            styleDirty=true;
        }
    };
    edit("accentColor",style.accent);
    edit("textColor",style.cream);
    edit("mutedColor",style.muted);
    if(style.png){
        edit("panelColor",style.panelTint);
        edit("iconColor",style.iconTint);
    }else edit("background",style.bg);
    int opacity=style.opacity();
    range("opacity",opacity,20,100,"%d%%");
    if(opacity!=style.opacity()){style.setOpacity(opacity);styleDirty=true;}
    if(button(tr("resetColors").c_str(),{})){
        TravelStyle defaults;
        style.accent=defaults.accent;style.cream=defaults.cream;style.muted=defaults.muted;
        style.bg=defaults.bg;style.panelTint=defaults.panelTint;style.iconTint=defaults.iconTint;
        styleDirty=true;
    }
    if(button(tr("reload").c_str(),{}))saveStatus=tr(reloadStyle()?"loadedUI":"invalidUI");
    if(styleDirty)label(tr("unsaved"));
}
template<void (*render)()>
void __stdcall settingsPage(){
    std::unique_lock lock(guard,std::try_to_lock);
    if(!lock)return;
    using namespace smf;
    label(tr("road")+"   /   0.19.0");
    if(isTravelling()){label(tr("busy"));return;}
    render();
    separator();
    if(button(tr("save").c_str(),{}))saveSettings();
    if(!saveStatus.empty()&&!styleDirty)label(saveStatus);
    if(saveStatus==tr("writeError")&&styleDirty)label(saveStatus);
    label(tr("usage"));
}
