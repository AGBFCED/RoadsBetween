// Session methods. Links use the actual road stops. A peaceful ending is
// always available at the destination, which must never spawn a combat group.
bool offerLink(size_t index,bool ending){
    auto& r=cfg.stories;
    auto& t=tales;
    if(showcase||!r.tuning.chains)return false;
    auto& j=t.ledger.journal;
    const auto& point=route.steps[index];
    const bool battle=!ending&&!r.suppressed&&route.battleSite(point.node);
    auto story=[&](Tale kind,Link link=Link::none){
        int id=numberOf(kind);
        if(!r.allow[id]||r.rates[id]==0)return false;
        if(link==Link::none){
            if(t.seen[id])return false;
            t.seen[id]=true;
            // Do not place any combat branch at a ferry, city or endpoint.
        }else{
            if(t.linked[int(link)])return false;
            t.linked[int(link)]=true;
        }
        elapsed=point.minutes;last=index;group=0;vanilla=false;
        state=Phase::scene;t.active=kind;t.link=link;t.beat=Beat::opening;
        if(link==Link::none)markStory(id);
        ++followCount;
        followAfter=elapsed+std::min(18.,(route.total()-elapsed)*.42);
        return true;
    };
    if(t.campLead&&story(Tale::coldCamp,Link::camp)){t.campLead=false;return true;}
    if(j.has(Parcel)&&story(Tale::sealedParcel,j.has(Contraband)?Link::smuggler:Link::parcel))return true;
    if(j.has(Family)&&story(Tale::kinRing))return true;
    if(j.purse&&story(Tale::ownerPurse))return true;
    if(j.has(Rematch)&&story(Tale::diceAgain))return true;
    if(j.has(Stone)&&story(Tale::whispers))return true;
    if(j.has(Haunted)&&(battle||ending)&&story(Tale::shadeHunt))return true;
    if(j.has(Ally)&&(battle||ending)&&story(Tale::oldFriend,battle?Link::none:Link::friendRoad))return true;
    if(j.has(Revenge)&&(battle||ending)&&story(Tale::tradeDebt,battle?Link::none:Link::reprisal))return true;
    if(j.has(Seal|Forged)&&story(j.has(Seal)?Tale::titleGuard:Tale::forgedPass,Link::passage))return true;
    if(j.has(DarkGift)&&story(Tale::wayShrine,Link::shadow))return true;
    if(j.sickUntil>dayAt(point.minutes)&&story(Tale::bitten,Link::fever))return true;
    if(t.ledger.memory&&!t.seen[numberOf(Tale::checkpoint)]){
        if(battle&&r.war&&point.site.road&&point.site.owner&&story(Tale::checkpoint))return true;
        if(ending&&story(Tale::checkpoint,Link::patrol))return true;
    }
    return false;
}
Card linkCard()const{
    switch(tales.link){
        case Link::camp:return {"fireName","fireStory",{"fireRest"},{"fireMeet"}};
        case Link::parcel:return {"sealName","sealStory",{"sealHand"},{"sealKeep"}};
        case Link::smuggler:return {"coastName","coastStory",{"coastReturn"},{"coastHide"}};
        case Link::passage:return {"postName","postStory",{"postSpend"},{"postSave"}};
        case Link::friendRoad:return {"forkName","forkStory",{"forkAlone"},{"forkTogether"}};
        case Link::reprisal:return {"debtName","debtStory",{"debtWork"},{"debtRefuse"}};
        case Link::shadow:return {"waterName","waterStory",{"waterWash"},{"waterStay"}};
        case Link::fever:return {"feverName","feverStory",{"feverDrink",0,stock(cure)>0},{"feverRest"}};
        case Link::patrol:return {"scoutName",tales.ledger.memory<0?"scoutHunt":"scoutFriend",{"scoutHide"},{"scoutAsk"}};
        default:return {};
    }
}
void resolveLink(Action action){
    const bool first=action==Action::accept;
    auto& t=tales;auto& j=t.ledger.journal;
    auto reply=[&](const char* a,const char* b){
        t.message=first?a:b;t.beat=Beat::receipt;
    };
    switch(t.link){
    case Link::camp:
        t.shiftLimit(first?-1:1);reply("fireQuiet","fireVoices");break;
    case Link::parcel:
        if(first){j.drop(Parcel|Contraband);t.shiftLimit(-1);}else t.shiftLimit(1);
        reply("sealSent","sealHeld");break;
    case Link::smuggler:
        if(first){j.drop(Parcel|Contraband);t.shiftLimit(-1);}else t.shiftLimit(1);
        reply("coastGone","coastKept");break;
    case Link::passage:
        if(first){j.drop(j.has(Seal)?Seal:Forged);t.shiftLimit(-1);}
        reply("postUsed","postLeft");break;
    case Link::friendRoad:
        j.drop(Ally);if(!first)++t.ledger.delta[bread];t.shiftLimit(first?-1:1);reply("forkClear","forkMeal");break;
    case Link::reprisal:
        if(first){j.drop(Revenge);++t.ledger.delta[bread];}else t.shiftLimit(1);
        reply("debtClear","debtLetter");break;
    case Link::shadow:
        if(first){t.anchorPace(elapsed);j.drop(DarkGift);}else t.shiftLimit(1);
        reply("waterGone","waterVoice");break;
    case Link::fever:
        if(first){--t.ledger.delta[cure];j.sickUntil=0;t.ledger.exposure=false;}
        else t.shiftLimit(-1);
        reply("feverCured","feverShade");break;
    case Link::patrol:
        t.shiftLimit(first?-1:1);reply("scoutQuiet","scoutCrowd");break;
    default:break;
    }
}
