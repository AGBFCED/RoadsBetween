#pragma once
// Keep the original menu numbers. Internally, all stories remain contiguous.
enum Trail : unsigned { Ally=1,Revenge=2,Stone=4,Haunted=8,DarkGift=16,Rematch=32,Family=64,
    Parcel=128,Contraband=256,Forged=512,Seal=1024,KinReady=2048 };
constexpr int firstAttack=lastStory+1,vanillaEvent=firstAttack+9,historySize=vanillaEvent+1;
constexpr int menuIndex(int page){
    return page<81?page:page<=90?firstAttack+page-81:firstLesson+page-91;
}
struct LegacyRoadMemory {
    std::array<float,91> last{};
    float sickUntil=0;
    unsigned flags=0;
    int purse=0;
};
static_assert(sizeof(LegacyRoadMemory)==376);
struct RoadMemory {
    std::array<float,historySize> last{};
    float sickUntil=0;
    unsigned flags=0;
    int purse=0;
    bool has(unsigned f)const{return (flags&f)!=0;}
    void add(unsigned f){flags|=f;}
    void drop(unsigned f){flags&=~f;}
    bool valid()const{
        if(!std::isfinite(sickUntil)||sickUntil<0||sickUntil>1e7)return false;
        if(flags>=4096||purse<0||purse>150)return false;
        for(auto day:last)if(!std::isfinite(day)||day<0||day>1e7)return false;
        return true;
    }
};
static_assert(sizeof(RoadMemory)==520);
inline RoadMemory migrate(const LegacyRoadMemory& old){
    RoadMemory result{};
    for(int i=0;i<=90;++i)result.last[menuIndex(i)]=old.last[i];
    result.sickUntil=old.sickUntil;result.flags=old.flags;result.purse=old.purse;
    return result;
}
inline float lessonExperience(float level,float threshold,float percent){
    if(!std::isfinite(level)||level<1||level>=100||!std::isfinite(threshold)||threshold<=0||percent<=0)return 0;
    float xp=threshold*(percent/100.f);
    return std::isfinite(xp)?xp:0.f;
}
struct Conditions {
    double day=0;
    int level=0;
    bool flameReady=false,ghostReady=false,banditReady=false;
    bool low=false,disease=false,thief=false,brother=false,companion=false,college=false,
        dragonborn=false,thane=false,vampire=false,beast=false,dawn=false,city=false,ruin=false;
    std::array<int,int(Check::count)> skill{};
};
struct Tuning {
    int lessonRate=100;
    bool lessonXP=true;
    bool recent=true,chains=true,summary=true,effects=true;
    std::array<int,4> weights{100,100,100,100};
    std::array<int,historySize> hours{},grades{};
    constexpr Tuning(){
        hours.fill(72);grades[13]=2;
        for(size_t i=16;i<taleNames.size();++i)grades[i]=adventures[i-16].grade;
    }
};
inline int category(int id){
    if(id>=firstAttack)return 0;
    constexpr int base[]={1,1,2,0,1,1,2,2,1,0,3,2,2,1,1,2};
    return id>=16?adventures[id-16].category:base[id];
}
inline bool ready(int id,const Tuning& t,const RoadMemory& m,double day){
    if(!t.chains&&id>=72&&id<firstLesson&&id!=77&&id!=79)return false;
    return !m.last[id]||!t.hours[id]||(day-m.last[id])*24+0.0001>=t.hours[id];
}
inline int weight(int id,const Tuning& t,const RoadMemory& m,double day){
    int w=t.weights[category(id)]*(8>>t.grades[id]);
    if(t.recent&&m.last[id]>0&&day-m.last[id]<7)w/=2;
    return w;
}
inline bool lessonSite(int n,const Site& s,const Conditions& f,double hour,bool clear,int side){
    const bool day=hour>=6&&hour<19,night=hour>=20||hour<5;
    const bool dawn=hour>=4&&hour<8,dusk=hour>=17&&hour<22;
    const bool law=s.crimeFaction&&s.district>=0&&s.district<10;
    const bool friendly=!s.hostileCamp&&(s.trainingGround||(s.army&&!enemies(side,s.owner)));
    switch(n){
    case 1:case 3:return day&&friendly;
    case 2:return day&&(s.woodMill||s.forest);
    case 4:return day&&!s.forest&&!s.pass&&!s.marsh;
    case 5:return hour>=6&&hour<12&&(s.pass||s.town);
    case 6:case 11:case 23:return day&&s.town&&s.road;
    case 7:case 28:return night&&s.forest&&f.banditReady;
    case 8:case 33:return day&&law&&s.town&&s.road;
    case 9:return day&&s.ruin;
    case 10:case 22:return day&&s.town&&!s.pass;
    case 12:return s.forest||s.marsh;
    case 13:return s.pass&&s.cold;
    case 14:return s.isolated&&f.flameReady;
    case 15:return day&&(s.stable||s.town);
    case 16:return s.bridge;
    case 17:return day&&s.shrine;
    case 18:return s.camp||s.ruin||s.army;
    case 19:return day&&s.docks;
    case 20:return dawn&&s.cold&&s.town;
    case 21:return day&&s.mine;
    case 24:return dusk&&(s.town||s.shelter);
    case 25:return dusk&&(s.water||s.marsh);
    case 26:return s.woodMill||s.forest;
    case 27:return dusk&&s.fort;
    case 29:return day&&s.pass&&s.cold&&clear;
    case 30:return (hour>=19||hour<5)&&s.ruin&&f.ghostReady;
    case 31:return night&&s.coast&&clear;
    case 32:return day&&s.dwemer;
    case 34:return night&&s.grave&&s.forest&&f.ghostReady;
    case 35:return dusk&&s.town&&s.fort;
    case 36:return dawn&&s.cold&&s.water&&clear;
    default:return false;
    }
}
inline bool suitable(Gate gate,const Site& s,const Conditions& f,const RoadMemory& now,
                     const RoadMemory& old,int coins,double hour,bool rain,bool clear,bool war,bool mainland){
    bool law=s.crimeFaction&&s.district>=0&&s.district<10;
    switch(gate){
    case Gate::lesson:return false; // Tested by lessonSite before generic conditions.
    case Gate::open:case Gate::battle:case Gate::camp:return true;
    case Gate::noPurse:return !now.purse;
    case Gate::grave:return s.grave||s.isolated;
    case Gate::wood:return s.forest||s.road;
    case Gate::woodland:return s.forest||s.isolated;
    case Gate::road:return s.road;
    case Gate::mountain:return s.pass;
    case Gate::mist:return !clear||(hour>=4&&hour<8);
    case Gate::rain:return rain;
    case Gate::money:return coins>=15;
    case Gate::clearSky:return clear;
    case Gate::bounty:case Gate::criminal:return law&&s.bounty>0;
    case Gate::crime:return law&&s.road;
    case Gate::noParcel:return !now.has(Parcel);
    case Gate::noPass:return !now.has(Forged)&&war;
    case Gate::mainland:case Gate::patrol:return mainland;
    case Gate::noStone:return !now.has(Stone|Haunted|DarkGift);
    case Gate::ruins:return f.ruin;
    case Gate::night:return hour>=20||hour<5;
    case Gate::rich:return coins>=10000;
    case Gate::poor:return coins<100;
    case Gate::injured:return f.low;
    case Gate::ill:return f.disease;
    case Gate::notorious:return law&&s.bounty>=1000;
    case Gate::thieves:return f.thief;
    case Gate::brotherhood:return f.brother;
    case Gate::companion:return f.companion;
    case Gate::college:return f.college;
    case Gate::dragonborn:return f.dragonborn;
    case Gate::thane:return f.thane&&war&&!now.has(Seal);
    case Gate::vampire:return f.vampire&&f.dawn;
    case Gate::beast:return f.beast;
    case Gate::veteran:return f.level>=40;
    case Gate::purseDue:return old.purse&&now.purse;
    case Gate::ally:return false; // Replaces an actual bandit ambush.
    case Gate::revenge:return old.has(Revenge)&&now.has(Revenge);
    case Gate::haunted:return old.has(Stone)&&now.has(Stone);
    case Gate::cursed:return old.has(Haunted)&&now.has(Haunted);
    case Gate::noDice:return coins>=30&&!now.has(Rematch);
    case Gate::diceDue:return coins>=60&&old.has(Rematch)&&now.has(Rematch);
    case Gate::noRelic:return !now.has(Family);
    case Gate::family:return old.has(Family)&&now.has(Family)&&(f.city||old.has(KinReady));
    }
    return false;
}
