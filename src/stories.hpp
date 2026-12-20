#pragma once
// Included inside rb. No engine references in the dialogue or the pending item ledger.
enum class Tale : int { none, stranger, snow, checkpoint, cart, caravan, tracks,
                       flood, pilgrim, dragon, prisoner, herbs, ash };
constexpr std::array<const char*,13> taleNames{"randomTale","stranger","snow","checkpoint","cart",
    "caravan","tracks","flood","pilgrim","dragon","prisoner","herbs","ash"};
constexpr int numberOf(Tale t){return static_cast<int>(t);}
enum Supply {gold,healing,torch,iron,flower,pod,supplyCount};
using Bag=std::array<int,supplyCount>;
constexpr std::array<unsigned,supplyCount> itemIDs{0xf,0x3eadd,0x1d4ec,0x5ace4,0x516c8,0x7e8b7};
enum class Meeting {none,hunter,deer,merchant,guard,dragon};
struct Site {
    bool road=false,forest=false,marsh=false,grave=false,army=false,pass=false,
         river=false,shelter=false,camp=false,isolated=false,fork=false;
    std::optional<Point> crossing;
    int owner=0,bounty=0;
    unsigned merchant=0,dragon=0,guard=0;
};
// A value of -1 keeps a type in the shared default roll. 0..100 is its own roll.
template<size_t N> constexpr auto inheritedRates(){
    std::array<int,N> values{};values.fill(-1);return values;
}
constexpr int civilWarSide(bool imperial,bool sons,int allegiance){
    if(imperial!=sons)return imperial?1:2;
    if(imperial&&(allegiance==1||allegiance==2))return allegiance;
    return 0;
}
constexpr bool enemies(int side,int owner){
    return (side==1&&owner==2)||(side==2&&owner==1);
}
struct JourneyRules {
    int chance=0,sample=0;
    std::array<bool,13> allow{};
    std::array<int,13> rates=inheritedRates<13>();
    bool suppressed=false;
    int ironValue=7;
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
    Bag delta{};
    int memory=0;
    bool changed=false;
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
};
struct Card {
    const char* title=nullptr;
    const char* body=nullptr;
    Option first{},second{},third{};
    int odds=-1;
};
enum class Beat { opening,aid,trap,interview,camp,shop,reveal,receipt };
struct Tales {
    std::array<bool,13> seen{};
    Tale active=Tale::none;
    Beat beat=Beat::opening;
    Ledger ledger;
    int delay=0;
    double companyUntil=0,companyFrom=0;
    int companyDelay=0;
    bool secret=false,warning=false,escort=false;
    size_t revealAt=0,restAt=0;
    const char* message=nullptr;
    int revision=0;
    double extra(double at)const{
        if(!companyDelay||at>=companyUntil)return delay;
        return delay-companyDelay*std::clamp((companyUntil-at)/(companyUntil-companyFrom),0.,1.);
    }
    bool eligible(Tale t,const JourneyRules& rules,const Site& site,bool zone,double at,double remaining)const{
        if(t==Tale::none||seen[numberOf(t)]||!rules.allow[numberOf(t)])return false;
        double hour=std::fmod(rules.start+(at+extra(at))/60.,24.);
        switch(t){
        case Tale::stranger:return zone&&site.isolated;
        case Tale::snow:return rules.storm&&site.pass&&zone;
        case Tale::checkpoint:return rules.war&&site.road&&site.owner!=0&&(!enemies(rules.side,site.owner)||zone);
        case Tale::cart:return site.road&&hour>=7&&hour<19;
        case Tale::caravan:return site.merchant&&remaining>12;
        case Tale::tracks:return site.forest&&zone&&hour>=4&&hour<9;
        case Tale::flood:return site.river&&rules.rain;
        case Tale::pilgrim:return site.grave&&hour>=17&&hour<21&&remaining>15;
        case Tale::dragon:return site.dragon!=0;
        case Tale::prisoner:return rules.war&&site.army&&site.road;
        case Tale::herbs:return rules.clear&&site.marsh&&(hour<5||hour>=20);
        case Tale::ash:return rules.ash&&remaining>8;
        default:return false;
        }
    }
};
