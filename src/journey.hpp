#pragma once
// Fixed indices are shared by the story catalogue and the RB15 co-save record.
enum Trail : unsigned { Ally=1,Revenge=2,Stone=4,Haunted=8,DarkGift=16,Rematch=32,Family=64,
    Parcel=128,Contraband=256,Forged=512,Seal=1024,KinReady=2048 };
constexpr int firstAttack=81,vanillaEvent=90,historySize=91;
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
static_assert(sizeof(RoadMemory)==376);
struct Conditions {
    double day=0;
    int level=0;
    bool low=false,disease=false,thief=false,brother=false,companion=false,college=false,
        dragonborn=false,thane=false,vampire=false,beast=false,dawn=false,city=false,ruin=false;
    std::array<int,int(Check::count)> skill{};
};
struct Tuning {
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
    if(!t.chains&&id>=72&&id<firstAttack&&id!=77&&id!=79)return false;
    return !m.last[id]||!t.hours[id]||(day-m.last[id])*24+0.0001>=t.hours[id];
}
inline int weight(int id,const Tuning& t,const RoadMemory& m,double day){
    int w=t.weights[category(id)]*(8>>t.grades[id]);
    if(t.recent&&m.last[id]>0&&day-m.last[id]<7)w/=2;
    return w;
}
inline bool suitable(Gate gate,const Site& s,const Conditions& f,const RoadMemory& now,
                     const RoadMemory& old,int coins,double hour,bool rain,bool clear,bool war,bool mainland){
    bool law=s.crimeFaction&&s.district>=0&&s.district<10;
    switch(gate){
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
