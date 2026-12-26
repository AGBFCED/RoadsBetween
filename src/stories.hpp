#pragma once
// Included inside rb. No engine references in the dialogue or the pending item ledger.
#include "adventures.hpp"
constexpr int lastStory=int(taleNames.size())-1;
constexpr int firstLesson=int(Tale::lessonN01);
static_assert(firstLesson==81&&lastStory==116&&16+std::size(adventures)==taleNames.size());
constexpr int numberOf(Tale t){return static_cast<int>(t);}
enum Supply {gold,healing,torch,iron,flower,pod,root,redRoot,bloom,lockpick,cap,hide,meat,bread,soul,cure,skooma,ingot,oil,pelt,amethyst,supplyCount};
using Bag=std::array<int,supplyCount>;
constexpr std::array<unsigned,supplyCount> itemIDs{0xf,0x3eadd,0x1d4ec,0x5ace4,0x516c8,0x7e8b7,0x59b86,0xb701a,
    0x77e1c,0xa,0x4da20,0x3ad90,0x669a2,0x65c97,0x2e4e3,0xae723,0x57a7a,0xdb8a2,0xf11c0,0x3ad52,0x63b46};
enum class Meeting {none,hunter,deer,merchant,guard,dragon,nazeem};
enum class Battle { ordinary, checkpoint, pursuit, exposed };
struct Site {
    bool road=false,forest=false,marsh=false,grave=false,army=false,pass=false,
         river=false,shelter=false,camp=false,isolated=false,fork=false,whiterun=false,rootBank=false;
    std::optional<Point> crossing;
    bool town=false,fort=false,ruin=false,dwemer=false,mine=false,docks=false,coast=false,
         shrine=false,woodMill=false,stable=false,bridge=false,cold=false,water=false,trainingGround=false,hostileCamp=false;
    int owner=0,bounty=0,district=-1;
    unsigned merchant=0,dragon=0,guard=0,crimeFaction=0;
};
// A value of -1 keeps a type in the shared default roll. 0..100 is its own roll.
template<size_t N> constexpr auto inheritedRates(){
    std::array<int,N> values{};values.fill(-1);return values;
}
// CW assigns a provisional side even before enlistment. CW01A/B stage
// 200 is the oath. 160 (invited) and 999 (opposite side failed) are not.
struct Enlistment {
    int stage=0;
    bool completed=false;
    constexpr bool sworn()const{return stage==200&&completed;}
};
constexpr int civilWarSide(Enlistment legion,Enlistment rebellion,bool imperial,bool sons,int allegiance){
    if(legion.sworn()==rebellion.sworn()||imperial==sons)return 0;
    // Returning the Jagged Crown can change sides after the original oath.
    int current=imperial?1:2;
    return allegiance==current?current:0;
}
constexpr bool enemies(int side,int owner){
    return (side==1&&owner==2)||(side==2&&owner==1);
}
inline bool nearWhiterun(Point p){
    // Vanilla Whiterun stables. Restrict the story to the lowland approaches.
    return std::hypot(p.x-18313.,p.y+10665.)<=18000.&&std::abs(p.z+4590.)<4200.;
}
#include "journey.hpp"
struct JourneyRules {
    Tuning tuning;
    RoadMemory memoryAtStart{};
    Conditions facts{};
    int chance=0,sample=0;
    std::array<bool,taleNames.size()> allow{};
    std::array<int,taleNames.size()> rates=inheritedRates<taleNames.size()>();
    bool suppressed=false;
    bool mainland=false,redUnlocked=false,nazeemAlive=false,maiqAlive=false;
    int escapeRisk=30,checkRisk=25,redChance=20,maiqDanger=40;
    bool hasStories()const{
        if(suppressed)return false;
        for(size_t i=1;i<allow.size();i++)if(allow[i]&&(rates[i]<0?chance:rates[i])>0)return true;
        return false;
    }
    int speech=0,alchemy=0,side=0,memory=0;
    double start=0;
    bool clear=false,storm=false,rain=false,ash=false,war=false;
    Bag stock{};
};
struct Ledger {
    RoadMemory journal{};
    std::array<int,10> fine{};
    std::array<int,int(Check::count)> training{},earnedBasis{};
    int blessing=0,count=0,delay=0;
    bool delivered=false,confiscated=false,exposure=false,clue=false;
    Bag delta{};
    int memory=0;
    bool changed=false,charity=false;
    Battle battle=Battle::ordinary;
    Meeting meeting=Meeting::none;
    unsigned actor=0;
    bool fits(const Bag& bag)const{
        for(int i=0;i<supplyCount;i++)if(delta[i]+bag[i]<0)return false;
        return true;
    }
};
struct Option {
    const char* label=nullptr;
    int minutes=0;
    bool available=true;
    int amount=0;
    Supply item=gold;
    // Basis points, or -1 when the choice has no roll.
    int success=-1;
    double saved=0;
};
inline std::string percentage(int basis){
    int frac=basis%100;
    auto s=std::to_string(basis/100);
    if(frac)s+="."+std::to_string(frac/10);
    if(frac%10)s+=std::to_string(frac%10);
    return s+"%";
}
struct Card {
    const char* title=nullptr;
    const char* body=nullptr;
    Option first{},second{},third{};
};
enum class Beat { opening,more,aid,trap,interview,camp,shop,reveal,duel,receipt };
enum class Link {none,parcel,smuggler,passage,friendRoad,reprisal,shadow,fever,patrol,camp,count};
struct Tales {
    Link link=Link::none;
    std::array<bool,int(Link::count)> linked{};
    int allowance=0;
    void shiftLimit(int amount){allowance=std::clamp(allowance+amount,-3,3);}

    std::array<bool,taleNames.size()> seen{};
    Tale active=Tale::none;
    Beat beat=Beat::opening;
    Ledger ledger;
    int delay=0;
    bool wet=false,insight=false,campLead=false;
    int nextRisk=0;
    const Outcome* outcome=nullptr;
    int chosen=0;
    // Route minutes remain map coordinates. Freeze the cost of the completed
    // prefix whenever pace changes so a later choice cannot reprice it.
    double shortcutFrom=-1,paceFrom=0,priorExtra=0;
    int paceSteps=0;
    int timeSteps()const{return std::clamp(paceSteps+int(ledger.journal.has(DarkGift)),-3,3);}
    double timeFactor()const{return (shortcutFrom<0?1.:.80)/(1.-timeSteps()*.20);}
    double speed()const{return 1./timeFactor();}
    double shortcutSaving(double remaining)const{
        return shortcutFrom<0?std::max(0.,remaining)*timeFactor()*.20:0.;
    }
    double travelExtra(double at)const{return priorExtra+(at-paceFrom)*(timeFactor()-1.);}
    double arrival(double total)const{return total+delay+travelExtra(total);}
    void anchorPace(double at){
        priorExtra=travelExtra(at);
        paceFrom=at;
    }
    void startShortcut(double at){
        if(shortcutFrom>=0)return;
        anchorPace(at);shortcutFrom=at;
    }
    // Both the activity preview and the final result use the same rolled outcome.
    void applyPace(const Outcome& result,double at){
        for(auto e:result.ops){
            switch(e.op){
            case Change::shortcut:startShortcut(at);break;
            case Change::refresh:case Change::revive:case Change::fatigue:{
                anchorPace(at);
                const int steps=e.op==Change::fatigue?1:e.op==Change::revive?-2:-1;
                paceSteps=std::clamp(paceSteps+steps,-3,3);
                break;
            }
            case Change::darkGift:
                anchorPace(at);ledger.journal.drop(Stone|Haunted);ledger.journal.add(DarkGift);break;
            case Change::cleanse:
                anchorPace(at);ledger.journal.drop(Stone|Haunted|DarkGift);break;
            default:break;
            }
        }
    }
    double companyUntil=0,companyFrom=0;
    int companyDelay=0;
    bool secret=false,canAmbush=false,warning=false,escort=false;
    size_t revealAt=0,restAt=0;
    const char* message=nullptr;
    int revision=0;
    double extra(double at)const{
        double changed=delay+travelExtra(at);
        if(!companyDelay||at>=companyUntil)return changed;
        return changed-companyDelay*std::clamp((companyUntil-at)/(companyUntil-companyFrom),0.,1.);
    }
    bool eligible(Tale t,const JourneyRules& rules,const Site& site,bool zone,double at,double remaining)const{
        if(t==Tale::none||seen[numberOf(t)]||!rules.allow[numberOf(t)])return false;
        auto n=numberOf(t);
        if(!ready(n,rules.tuning,rules.memoryAtStart,rules.facts.day+(at+extra(at))/1440.))return false;
        double hour=std::fmod(rules.start+(at+extra(at))/60.,24.);
        if(n>=16){
            auto& event=adventures[n-16];
            if(event.combat&&!zone)return false;
            if(event.gate==Gate::lesson)return lessonSite(n-firstLesson+1,site,rules.facts,hour,rules.clear,rules.side);
            if(event.gate==Gate::ill&&ledger.journal.sickUntil>rules.facts.day+(at+extra(at))/1440.)return true;
            return suitable(event.gate,site,rules.facts,ledger.journal,rules.memoryAtStart,
                rules.stock[gold]+ledger.delta[gold],hour,rules.rain,rules.clear,rules.war,rules.mainland);
        }
        switch(t){
        case Tale::stranger:return zone&&site.isolated;
        case Tale::snow:return rules.storm&&site.pass&&zone;
        case Tale::checkpoint:return rules.war&&site.road&&site.owner!=0&&(zone||(!enemies(rules.side,site.owner)&&!(ledger.memory<0&&rules.checkRisk)));
        case Tale::cart:return site.road&&hour>=7&&hour<19;
        case Tale::caravan:return site.merchant&&remaining>12;
        case Tale::tracks:return site.forest&&zone&&hour>=4&&hour<9;
        case Tale::flood:return site.river&&rules.rain;
        case Tale::pilgrim:return site.grave&&hour>=17&&hour<21&&remaining>15;
        case Tale::dragon:return site.dragon!=0;
        case Tale::prisoner:return rules.war&&site.army&&site.road&&site.owner&&zone;
        case Tale::herbs:return rules.clear&&site.marsh&&(hour<5||hour>=20);
        case Tale::maiq:return rules.mainland&&rules.maiqAlive&&site.road;
        case Tale::nazeem:return rules.mainland&&rules.nazeemAlive&&site.whiterun&&zone;
        case Tale::nirnroot:return rules.mainland&&site.rootBank;
        case Tale::ash:return rules.ash&&remaining>8;
        default:return false;
        }
    }
};
