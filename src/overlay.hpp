std::string timeText(double minute){
    int t=clockMinute(minute);
    return std::format("{:02}:{:02}",t/60,t%60);
}
// Only the game thread reads the map movie and the camera. The HUD gets a snapshot.
struct HudTrip {
    std::uint64_t id;
    Plan route;
    Config cfg;
    std::string from,to;
    double hour;
    bool previewOnly;
    int revision;
};
struct HudFrame {
    std::shared_ptr<const HudTrip> journey;
    std::vector<smf::Vec> points;
    Phase state;
    double elapsed;
    size_t last;
    bool vanilla;
    Threat threat;
    int group;
    int artwork=0;
    Card card;
    Activity work;
    bool awaitingChoice=false;
    double passed,eta,stopExtra;
    int bounty;
    enum class Glyph {parcel,ring,papers,gem,coins,pace,encounters,star};
    struct Effect {const char* label;Glyph glyph;int level;};
    std::vector<Effect> effects;
    bool pad=false;
    prompts::Layout keys{};
};
std::atomic<std::shared_ptr<const HudFrame>> currentHud;
screen::Tracking tracking;
Clock::time_point horseNoticeUntil{};
std::string horseNotice;
void clearHud(){
    currentHud.store(nullptr);
    tracking={};
}
namespace mapui {
using Value=RE::GFxValue;
// Preserve the WorldMap movie, marker list and player pin. Only the
// controls/date bar competes with our panel. A missing bar is harmless.
void suppress(Map* map){
    static RE::GPtr<RE::GFxMovieView> movie;
    static const char* faded=nullptr;
    static double original=100;
    static prompts::MapPointer pointer;
    auto next=map?map->uiMovie.get():nullptr;
    if(movie.get()!=next){
        if(movie&&faded){
            Value bar;
            if(movie->GetVariable(&bar,faded)&&bar.IsDisplayObject()){
                Value::DisplayInfo info;
                info.SetAlpha(original);
                bar.SetDisplayInfo(info);
            }
        }
        pointer.restore(movie.get());
        movie=nullptr;faded=nullptr;
        if(next)movie=map->uiMovie;
    }
    if(!movie)return;
    pointer.suspend(movie.get());
    for(auto path:{"_root.bottomBar","_root._bottomBar","_root.WorldMap._bottomBar","_root.ButtonPanel"}){
        if(faded&&std::string_view(faded)!=path)continue;
        Value bar;
        Value::DisplayInfo current;
        if(!movie->GetVariable(&bar,path)||!bar.IsDisplayObject()||!bar.GetDisplayInfo(&current))continue;
        if(current.GetAlpha()==0)return;
        if(!faded)original=current.GetAlpha();
        Value::DisplayInfo invisible;
        invisible.SetAlpha(0);
        if(bar.SetDisplayInfo(invisible))faded=path;
        return;
    }
}
int targetIndex=-1,playerIndex=-1;
std::string targetLabel;
int lastSource=-1;
bool get(const Value& val,const char* name,Value& out){
    return val.IsObject() && val.GetMember(name,&out);
}
float number(const Value& val,const char* name,float fallback=0){
    Value v;
    return get(val,name,v)&&v.IsNumber()&&std::isfinite(v.GetNumber())?float(v.GetNumber()):fallback;
}
bool matches(const Value& marker){
    Value name;
    return !targetLabel.empty()&&get(marker,"label",name)&&name.IsString()&&name.GetString()&&targetLabel==name.GetString();
}
screen::Pins read(Map* m,bool initial){
    screen::Pins pins;
    Value map;
    if(!m->uiMovie||!m->uiMovie->GetVariable(&map,"_root.WorldMap")||!map.IsObject())return pins;
    auto w=number(map,"_mapWidth"),h=number(map,"_mapHeight");
    if(!(w>0&&h>0&&w/h>.1f&&w/h<16))return pins;
    pins.aspect=w/h;
    auto pin=[&](const Value& obj)->std::optional<screen::XY>{
        Value visible;
        if(get(obj,"_visible",visible)&&visible.IsBool()&&!visible.GetBool())return {};
        Value::DisplayInfo display;
        screen::XY p{};
        if(obj.IsDisplayObject()&&obj.GetDisplayInfo(&display))
            p={float(display.GetX())/w,float(display.GetY())/h};
        else p={number(obj,"_x",-w)/w,number(obj,"_y",-h)/h};
        if(!screen::visible(p))return {};
        return p;
    };
    Value player,holder;
    if(get(map,"YouAreHereMarker",player)&&get(player,"_parent",holder))
        pins.start=pin(holder);
    Value list;
    if(!get(map,"_markerList",list)||!list.IsArray())return pins;
    auto count=list.GetArraySize();
    if(!pins.start){
        auto type=number(map,"PlayerLocationMarkerType",-1);
        auto readPlayer=[&](unsigned index){
            Value obj;
            if(index>=count||!list.GetElement(index,&obj)||number(obj,"markerType",-2)!=type)return false;
            playerIndex=int(index);pins.start=pin(obj);
            return true;
        };
        if(type>=0 && playerIndex!=-2 && !readPlayer(unsigned(playerIndex))){
            playerIndex=-2;
            for(unsigned i=0;i<count;i++)if(readPlayer(i))break;
        }
    }
    auto readIndex=[&](unsigned index){
        Value obj;
        if(index>=count||!list.GetElement(index,&obj)||!matches(obj))return false;
        targetIndex=int(index);
        pins.end=pin(obj);
        return true;
    };
    if(targetIndex>=0&&readIndex(unsigned(targetIndex)))return pins;
    // The selection gets cleared after the vanilla confirmation callback.
    Value selected;
    if(get(map,"_selectedMarker",selected)&&matches(selected)){
        auto index=number(selected,"index",-1);
        if(index>=0&&index<count&&readIndex(unsigned(index)))return pins;
        pins.end=pin(selected);
    }
    if(initial||targetIndex==-1){
        targetIndex=-2;
        for(unsigned i=0;i<count;i++)if(readIndex(i)&&pins.end)break;
    }
    return pins;
}
RE::NiCamera* findCamera(RE::NiNode* root,int depth=0){
    if(!root||depth>3)return nullptr;
    for(auto& child:root->GetChildren())if(child)
        if(auto c=netimmerse_cast<RE::NiCamera*>(child.get()))return c;
    for(auto& child:root->GetChildren())if(child)
        if(auto c=findCamera(child->AsNode(),depth+1))return c;
    return nullptr;
}
}
prompts::Device promptDevice;
// Suppress the cursor's draw call, including replacement CursorMenu movies.
// Never force visibility on exit or touch Windows' shared ShowCursor counter.
std::atomic<bool> hidCursor=false;
void cursorHidden(bool hide){
    if(!hide&&!hidCursor.exchange(false))return;
    if(hide)hidCursor.store(true);
    static RE::GPtr<RE::GFxMovieView> hidden;
    auto ui=RE::UI::GetSingleton();
    auto menu=ui?ui->GetMenu<RE::CursorMenu>():nullptr;
    auto movie=menu?menu->uiMovie.get():nullptr;
    // Only restore a movie we actually hid. A replacement menu owns its own state.
    if(hidden.get()!=movie)hidden=nullptr;
    if(!movie)return;
    if(hide&&movie->GetVisible()){
        hidden=menu->uiMovie;
        movie->SetVisible(false);
    }else if(!hide&&hidden){
        movie->SetVisible(true);
        hidden=nullptr;
    }
}
void drawCursor(RE::CursorMenu*);
REL::Relocation<decltype(drawCursor)> displayCursor;
void drawCursor(RE::CursorMenu* menu){
    if(!hidCursor.load())displayCursor(menu);
}
double focusDelay=0;
int cameraReport=-1;
void follow(Map* m,double dt){
    if(!followCamera||!trip||trip->state==Phase::preview||trip->state==Phase::ready)return;
    auto& cam=m->camera;
    auto current=cam.currentState.get();
    if(!current)return;
    auto state=skyrim_cast<RE::MapCameraStates::World*>(current);
    if(!state)return;
    auto eye=mapui::findCamera(cam.cameraRoot.get());
    if(!eye)return;
    auto sample=[&](Point pt,screen::XY& result){
        float x=0,y=0,z=0;
        if(!RE::NiCamera::WorldPtToScreenPt3(eye->worldToCam,eye->port,world(pt),x,y,z,1e-5f))return false;
        result={x,1-y};return screen::usable(result);
    };
    auto q=screen::focus(trip->route,trip->elapsed,trip->cfg.seconds/trip->tales.speed());
    screen::XY center,east,north;
    if(!sample(q,center)||!sample({q.x+1024,q.y,q.z},east)||!sample({q.x,q.y+1024,q.z},north))return;
    auto shift=screen::pan(center,east,north,dt);
    int progress=int(4*trip->elapsed/trip->route.total());
    if(cameraReport!=progress){
        cameraReport=progress;
        spdlog::info("session {} follow {}% icon {:.3f},{:.3f} pan {:.1f},{:.1f} cursor hidden {}",
            serial,progress*25,center.x,center.y,shift.x,shift.y,hidCursor.load());
    }
    // Let the map keep its own zoom, rotation, terrain height and world bounds.
    state->currentPosition.x+=shift.x;
    state->currentPosition.y+=shift.y;
}
void project(Map* m,Ref* initial=nullptr,double dt=0){
    if(!trip)return;
    auto previous=currentHud.load();
    auto next=std::make_shared<HudFrame>();
    if(initial||!previous||previous->journey->id!=serial){
        previous.reset();clearHud();focusDelay=0;cameraReport=-1;
        next->journey=std::make_shared<HudTrip>(HudTrip{serial,trip->route,trip->cfg,sourceName,destination,startHour,simulate,trip->tales.revision});
    }else if(previous->journey->revision!=trip->tales.revision){
        next->journey=std::make_shared<HudTrip>(HudTrip{serial,trip->route,trip->cfg,sourceName,destination,startHour,simulate,trip->tales.revision});
        previous.reset();tracking={};
    }else next->journey=previous->journey;
    if(trip->cfg.stories.tuning.effects){
        auto& t=trip->tales;
        using enum HudFrame::Glyph;
        const auto& j=t.ledger.journal;
        auto show=[&](bool yes,const char* key,HudFrame::Glyph glyph=star,int level=0){
            if(yes)next->effects.push_back({key,glyph,level});
        };
        show(j.has(Parcel),"roadMail",parcel);show(j.has(Family),"roadKin",ring);
        show(j.purse>0,"purseHeld",coins);show(j.has(Stone),"stoneHeld",gem);
        show(j.has(Haunted),"spiritNear",gem);show(j.has(DarkGift),"roadHaunt",gem);
        show(j.has(Seal),"sealHeldPass",papers);show(j.has(Forged),"forgedHeld",papers);
        show(j.has(Ally),"friendNear");show(j.has(Revenge),"debtNear");
        show(j.has(Rematch),"diceNear",coins);
        show(t.ledger.memory<0,"huntNear");show(t.ledger.memory>0,"watchFriend");
        show(t.escort,"pilgrim");show(t.companyUntil>trip->elapsed,"caravan");
        show(t.allowance!=0,t.allowance>0?"busier":"quieter",encounters,std::abs(t.allowance));
        show(t.timeSteps()!=0,t.timeSteps()<0?"roadFast":"roadSlower",pace);
        show(t.shortcutFrom>=0,"roadTrip",pace);show(t.warning||t.nextRisk<0,"roadGuard");
        show(t.nextRisk>0,"roadRisk");show(t.wet,"roadWet");show(t.insight,"roadFocus");
        show(trip->fever(),"feverHeld");show(t.campLead,"roadLead");
    }
    if(style.png&&style.pictures)next->artwork=illustrations::select(*trip);
    next->passed=trip->clockElapsed();
    next->eta=trip->tales.arrival(trip->route.total());
    next->stopExtra=trip->tales.extra(trip->route.steps[trip->last].minutes);
    if(trip->state==Phase::scene){
        next->card=trip->card();
        next->bounty=(trip->tales.active==Tale::checkpoint&&trip->tales.link==Link::none)||trip->tales.active==Tale::bountyMan||trip->tales.active==Tale::bigWrit?trip->localFine():0;
    }
    next->state=trip->state;next->elapsed=trip->elapsed;next->last=trip->last;
    next->vanilla=trip->vanilla;next->threat=trip->threat;next->group=trip->group;
    if(trip->state==Phase::activity){
        next->work=trip->work;
        next->awaitingChoice=trip->tales.beat!=Beat::receipt;
    }
    next->pad=promptDevice.pad;
    next->keys=prompts::layout(style,next->state,next->last!=0,next->card,next->work.ending!=nullptr);
    if(!showRoute){currentHud.store(next);return;}
    auto& projected=next->points;
    if(initial){
        auto data=initial->extraList.GetByType<RE::ExtraMapMarker>();
        auto name=data&&data->mapData?data->mapData->locationName.GetFullName():nullptr;
        mapui::targetLabel=name?name:"";
        mapui::targetIndex=mapui::playerIndex=-1;mapui::lastSource=-1;
    }
    auto pins=mapui::read(m,initial!=nullptr);
    // The ship icons are offshore. Align to the pier/canyon, never to the remote pin.
    if(passage.crossing)pins.end.reset();
    auto& path=trip->route;
    if(auto camera=mapui::findCamera(m->camera.cameraRoot.get())){
        projected.reserve(path.steps.size());
        for(auto& s:path.steps){
            float x,y,z;
            if(!RE::NiCamera::WorldPtToScreenPt3(camera->worldToCam,camera->port,world(s.pos),x,y,z,1e-5f)){
                projected.push_back(screen::missing);continue;
            }
            projected.push_back({x,1-y});
        }
    }
    auto mode=screen::stabilize(path,pins,projected,tracking,dt,previous?&previous->points:nullptr);
    currentHud.store(next);
    if(int(mode)!=mapui::lastSource){
        mapui::lastSource=int(mode);
        const char* names[]={"unavailable","camera","aligned","icons","partial","held"};
        spdlog::info("session {} map {} player={} destination={} points={}",serial,names[int(mode)],pins.start.has_value(),pins.end.has_value(),projected.size());
    }
}
namespace hud {
using smf::Vec;
constexpr unsigned shadow=0xe51a1611;
const unsigned &gold=style.accent,&cream=style.cream,&muted=style.muted;
enum Image { panelSkin,eventSkin,travellerSkin,stopSkin,progressSkin,sunSkin,moonSkin,daySkin,duskSkin,nightSkin };
constexpr const char* files[]={"Panel","Encounter","Traveller","Stop","Progress","Sun","Moon","SkyDay","SkyDusk","SkyNight"};
static_assert(std::size(files)==nightSkin+1);
constexpr size_t sheetStart=std::size(files)+6;
constexpr size_t sealSheet=sheetStart+illustrations::sheets;
std::array<void*,sealSheet+1> textures{};
std::array<Vec,illustrations::sheets> sheetSizes{};
void loadImages(){
    if(!smf::refreshTextures)return;
    smf::refreshTextures=false;
    if(!smf::loadTexture||!smf::drawImage||!smf::disposeTexture)return;
    for(size_t i=0;i<textures.size();i++){
        auto name=i==sealSheet?std::string("Encounters/Insignia"):
            i>=sheetStart?std::string("Encounters/Sheet")+std::to_string(1+i-sheetStart):
            i<std::size(files)?std::string(files[i]):
            std::string("Buttons/")+prompts::art[(i-std::size(files))/3][(i-std::size(files))%3].file;
        auto path=std::string("Data/Interface/RoadsBetween/Textures/")+name+".png";
        if(textures[i])smf::disposeTexture(path.c_str());
        textures[i]=nullptr;
        if(!style.png||(i>=sheetStart&&!style.pictures)||!std::ifstream(path,std::ios::binary))continue;
        Vec size{};
        textures[i]=smf::loadTexture(path.c_str(),&size);
        if(i>=sheetStart&&i<sealSheet){
            sheetSizes[i-sheetStart]=size;
            spdlog::info("Illustration sheet {}: {}x{} scale {}%",i-sheetStart+1,size.x,size.y,style.artScale);
        }
        spdlog::info("UI {}: {}",name,textures[i]?"PNG":"fallback");
    }
}
struct Board {
    void* draw;
    float x,y,w,h,k;
    bool picture(Image id,Vec a,Vec b,unsigned tint=0xffffffff){
        if(!textures[id])return false;
        smf::drawImage(draw,textures[id],a,b,{0,0},{1,1},tint);
        return true;
    }
    bool icon(Image id,Vec p,float radius){
        float r=radius*k;
        return picture(id,{p.x-r,p.y-r},{p.x+r,p.y+r},style.iconTint);
    }
    void bar(Vec a,Vec b,unsigned c,float thickness){smf::line(draw,a,b,c,thickness*k);}
    void dot(Vec a,float r,unsigned c){
        smf::circle(draw,a,(r+1.6f)*k,shadow,16);smf::circle(draw,a,r*k,c,16);
    }
    void box(Vec a,Vec b){smf::rect(draw,a,b,style.bg,6*k,0);}
    void label(float mid,float top,float size,float width,const std::string& str,unsigned color){
        Vec dim{};
        smf::measure(&dim,str.c_str(),nullptr,false,-1);
        if(dim.x<=0)return;
        float ratio=std::min(size*k/smf::fontSize(),width/dim.x);
        smf::drawText(draw,nullptr,smf::fontSize()*ratio,{mid-dim.x*ratio/2,top},color,str.c_str(),nullptr,0,nullptr);
    }
    void route(const HudFrame& s){
        const auto& projected=s.points;
        const auto& path=s.journey->route.steps;
        static std::uint64_t dashSession=0;
        static double dashPeriod=0;
        if(dashSession!=s.journey->id){dashPeriod=0;dashSession=s.journey->id;}
        if(path.empty()||projected.size()!=path.size())return;
        auto pixel=[&](Vec p){return Vec{x+w*p.x,y+h*p.y};};
        Vec now=projected.front();
        if(dashPeriod<=0){
            double length=0;
            for(size_t i=1;i<projected.size();i++){
                if(!screen::usable(projected[i-1])||!screen::usable(projected[i]))continue;
                auto a=pixel(projected[i-1]),b=pixel(projected[i]);
                length+=std::hypot(a.x-b.x,a.y-b.y)/k;
            }
            if(length<1)return;
            dashPeriod=s.journey->route.total()/std::clamp(length/11.,1.,4096.);
        }
        for(size_t i=1;i<path.size();i++){
            auto a=projected[i-1],b=projected[i];
            float part=float(std::clamp((s.elapsed-path[i-1].minutes)/(path[i].minutes-path[i-1].minutes),0.,1.));
            if(!screen::usable(a)||!screen::usable(b)){
                if(part>0)now=part==1?b:screen::missing;
                continue;
            }
            auto split=screen::mix(a,b,part);
            float lo,hi;
            if(part>0){
                now=split;
                if(screen::clip(a,split,lo,hi)){
                    auto u=pixel(screen::mix(a,split,lo)),v=pixel(screen::mix(a,split,hi));
                    bar(u,v,shadow,style.line+2);bar(u,v,gold,style.line);
                }
            }
            if(part==1||!screen::clip(a,b,lo,hi))continue;
            screen::dashes(path[i-1].minutes,path[i].minutes,s.elapsed,dashPeriod,lo,hi,[&](float u,float v){
                auto begin=pixel(screen::mix(a,b,u)),end=pixel(screen::mix(a,b,v));
                bar(begin,end,0x381a1611,style.line+.55f);bar(begin,end,cream,style.line*.7f);
            });
        }
        auto last=projected.front();
        for(size_t i=1;style.stops&&i+1<path.size();i++){
            auto p=projected[i];
            if((path[i].halt||safe(path[i].node))&&screen::visible(p)&&
               std::hypot((p.x-last.x)*w,(p.y-last.y)*h)>13*k){
                if(!icon(stopSkin,pixel(p),4.6f))dot(pixel(p),2.3f,muted);
                last=p;
            }
        }
        if(screen::visible(now)){
            auto p=pixel(now);
            float r=std::max(6.f,style.radius*1.55f);
            if(icon(travellerSkin,p,r*1.8f))return;
            dot(p,r,gold);
            float unit=r*k;
            smf::circle(draw,{p.x,p.y-unit*.34f},unit*.26f,shadow,16);
            smf::rect(draw,{p.x-unit*.51f,p.y+unit*.02f},{p.x+unit*.51f,p.y+unit*.55f},
                      shadow,.24f*unit,0);
        }
    }
    void heading(float mid,float top,float width,const std::string& from,const std::string& to){
        Vec a{},b{};
        smf::measure(&a,from.c_str(),nullptr,false,-1);
        smf::measure(&b,to.c_str(),nullptr,false,-1);
        float font=smf::fontSize();
        float scale=std::min(style.title*k/font,width/(a.x+b.x+2*font));
        float left=mid-(a.x+b.x+2*font)*scale*.5f;
        float unit=scale*font;
        smf::drawText(draw,nullptr,unit,{left,top},cream,from.c_str(),nullptr,0,nullptr);
        float cx=left+a.x*scale+unit,cy=top+unit*.53f;
        bar({cx-.55f*unit,cy},{cx+.55f*unit,cy},gold,2);
        for(float sign:{-1.f,1.f})bar({cx+.55f*unit,cy},{cx+.25f*unit,cy+sign*.26f*unit},gold,2);
        smf::drawText(draw,nullptr,unit,{cx+unit,top},cream,to.c_str(),nullptr,0,nullptr);
    }
    void backdrop(const HudFrame& s,Image skin,float left,float top){
        float width=s.keys.w,height=s.keys.h;
        auto at=[&](float u,float v){return Vec{left+k*u,top+k*v};};
        if(!picture(skin,at(0,0),at(width,height),(style.bg&0xff000000)|style.panelTint))
            box(at(0,0),at(width,height));
    }
    float measure(const std::string& text,float size)const{
        Vec dim{};
        smf::measure(&dim,text.c_str(),nullptr,false,-1);
        return dim.x*size/smf::fontSize();
    }
    void caption(float cx,float cy,float size,float measured,float room,const std::string& text,unsigned color){
        if(measured<=0)return;
        float font=size*k*std::min(1.f,room/measured);
        float start=cx-.5f*k*std::min(measured,room);
        smf::drawText(draw,nullptr,font,{start,cy-.5f*font},color,text.c_str(),nullptr,0,nullptr);
    }
    void keycap(const HudFrame& s,int key,float cx,float cy){
        const auto& button=prompts::art[s.pad][key];
        float r=prompts::keyWidth(s.pad,key)*.5f;
        auto tex=textures[std::size(files)+3*int(s.pad)+key];
        Vec a{cx-r*k,cy-12*k},b{cx+r*k,cy+12*k};
        bool enabled=s.keys.slots[key].enabled;
        auto color=enabled?style.iconTint:(style.iconTint&0xffffff)|0x70000000;
        if(tex)smf::drawImage(draw,tex,a,b,{0,0},{1,1},color);
        else{
            smf::rect(draw,a,b,enabled?cream:muted,(s.pad?12:4)*k,0);
            label(cx,cy-8*k,16,(2*r-3)*k,button.cap,0xff181615);
        }
    }
    void hints(const HudFrame& s,float left,float top,float rowY,
               int key1,const std::string& first,unsigned tint,int key2,const std::string& second){
        auto column=[&](int key,const std::string& text){
            return prompts::Column{prompts::keyWidth(s.pad,key),measure(text,style.hint)};
        };
        auto a=column(key1,first),b=column(key2,second);
        auto row=prompts::centered(s.keys.w,a,b);
        float cy=top+rowY*k;
        auto item=[&](float start,prompts::Column c,float original,int key,const std::string& text,unsigned color){
            if(c.key>0)keycap(s,key,left+(start+c.key*.5f)*k,cy);
            float mid=left+(start+c.prefix()+c.text*.5f)*k;
            caption(mid,cy,style.hint,original,c.text,text,color);
        };
        item(row.left,row.first,a.text,key1,first,tint);
        item(row.right,row.second,b.text,key2,second,cream);
    }
    void roadChoice(const HudFrame& s){
        const auto& card=s.card;
        const auto& journey=*s.journey;
        double eta=journey.hour*60+s.eta;
        auto area=prompts::panelBox(style,s.keys,w,h);
        k=area.scale;
        float width=s.keys.w*k,left=x+area.left,top=y+area.top,mid=left+width*.5f,right=left+width;
        backdrop(s,textures[eventSkin]?eventSkin:panelSkin,left,top);
        std::string title=tr(card.title);
        if(journey.previewOnly)title="["+tr("sim")+"]  "+title;
        if(s.bounty>0)title+="    "+tr("fine")+" "+std::to_string(s.bounty);
        label(mid-60*k,top+10*k,style.title,width-160*k,title,gold);
        label(right-75*k,top+13*k,style.hint,125*k,tr("eta")+"  "+timeText(eta),muted);
        label(mid,top+40*k,style.text,width-42*k,tr(card.body),cream);
        bar({left+22*k,top+65*k},{right-22*k,top+65*k},0x668d9ba6,1);
        // Use the widest action and cost for the whole card so each key and
        // reward stays in its own column, even when the middle option is absent.
        const Option options[]={card.first,card.second,card.third};
        std::string names[prompts::count],costs[prompts::count];
        float nameWidths[prompts::count]{},costWidths[prompts::count]{};
        prompts::Column action{},price{};
        for(int i=0;i<prompts::count;i++){
            const auto& opt=options[i];
            if(!opt.label)continue;
            auto& name=names[i];auto& cost=costs[i];
            name=tr(opt.label);
            if(opt.success>=0){
                auto key=std::string_view(opt.label)=="pickRoot"?"redSuccess":"success";
                name+=smf::divider()+tr(key)+" "+percentage(opt.success);
            }
            if(!opt.available)cost=tr("roadNeed");
            else{
                if(opt.minutes||opt.saved){
                    if(!cost.empty())cost+="    ";
                    if(opt.minutes)cost+="+"+std::to_string(opt.minutes)+tr("min")+"    ";
                    cost+=timeText(eta+opt.minutes-opt.saved);
                }
            }
            action.key=std::max(action.key,prompts::keyWidth(s.pad,i));
            nameWidths[i]=measure(name,style.text);costWidths[i]=measure(cost,style.hint);
            action.text=std::max(action.text,nameWidths[i]);
            price.text=std::max(price.text,costWidths[i]);
        }
        auto row=prompts::centered(s.keys.w,action,price);
        for(int i=0;i<prompts::count;++i){
            const auto& slot=s.keys.slots[i];
            if(!slot.used())continue;
            float cy=top+slot.y*k;
            keycap(s,i,left+(row.left+row.first.key*.5f)*k,cy);
            float nameWidth=std::min(row.first.text,nameWidths[i]);
            caption(left+(row.left+row.first.prefix()+nameWidth*.5f)*k,cy,style.text,
                    nameWidths[i],nameWidth,names[i],slot.enabled?cream:muted);
            if(costs[i].empty())continue;
            float costWidth=std::min(row.second.text,costWidths[i]);
            caption(left+(row.right+row.second.text-costWidth*.5f)*k,cy,style.hint,
                    costWidths[i],costWidth,costs[i],slot.enabled?gold:muted);
        }
    }
    void workPanel(const HudFrame& s){
        const auto& a=s.work;
        auto area=prompts::panelBox(style,s.keys,w,h);
        k=area.scale;
        float width=s.keys.w*k,left=x+area.left,top=y+area.top,mid=left+width*.5f,right=left+width;
        backdrop(s,textures[eventSkin]?eventSkin:panelSkin,left,top);
        std::string title=tr(a.title);
        if(s.journey->previewOnly)title="["+tr("sim")+"]  "+title;
        label(mid-65*k,top+10*k,style.title,width-178*k,title,gold);
        label(right-84*k,top+13*k,style.hint,138*k,tr("eta")+"  "+timeText(s.journey->hour*60+a.eta),muted);
        std::string line=tr(a.line().c_str());
        label(mid,top+44*k,style.text,width-46*k,line,cream);
        float f=float(a.fraction()),ybar=top+81*k,lo=left+27*k,hi=right-27*k,pos=lo+(hi-lo)*f;
        bar({lo,ybar},{hi,ybar},0x9945433d,5);
        if(f>0)bar({lo,ybar},{pos,ybar},gold,4);
        if(!icon(progressSkin,{pos,ybar},7))dot({pos,ybar},3.5f,gold);
        if(a.ending){
            auto status=tr("workDone")+"     +"+std::to_string(a.minutes)+tr("min");
            const char* hint=a.after==Phase::ready?"goToScene":a.after==Phase::running?"resumeRoad":
                s.awaitingChoice?"nextChoice":"resumeRoad";
            hints(s,left,top,s.keys.slots[prompts::confirm].y,prompts::count,status,gold,prompts::confirm,tr(hint));
            return;
        }
        auto status=tr("working")+"  "+std::to_string(std::min(99,int(f*100)))+"%";
        label(mid,top+97*k,style.hint,width-42*k,status+"     +"+std::to_string(a.minutes)+tr("min"),gold);
    }
    #include "sky_panel.hpp"
    void illustration(const HudFrame& s,float stripHeight){
        auto uv=illustrations::tile(s.artwork);
        if(uv.sheet<0)return;
        const auto painting=illustrations::resolve(s.artwork,textures[sheetStart+uv.sheet]!=nullptr);
        uv=illustrations::tile(painting.id);
        if(uv.sheet<0)return;
        auto image=textures[sheetStart+uv.sheet];
        if(!image)return;
        const auto pixels=sheetSizes[uv.sheet];
        uv=illustrations::tile(painting.id,pixels.x,pixels.y);
        auto frame=illustrations::bounds(style,s.keys,w,h,stripHeight,uv.nativeHeight);
        if(frame.w<=0)return;
        k=std::min(w/1280.f,h/720.f);
        float l=std::round(x+frame.x),t=std::round(y+frame.y),r=l+frame.w,b=t+frame.h;
        // Thin brass fillets sit outside the painted area. No text on the art.
        auto surround=[&](float gap,unsigned color){
            float pad=gap*k;
            smf::rect(draw,{l-pad,t-pad},{r+pad,b+pad},color,pad,0);
        };
        surround(5,0xae12100d);
        surround(3,opacity(gold,.72f));
        surround(2,0xff211b14);
        smf::drawImage(draw,image,{l,t},{r,b},{uv.left,uv.top},{uv.right,uv.bottom},0xffffffff);
        if(painting.seal>=0&&textures[sealSheet]){
            float u=(painting.seal%9)/9.f,v=(painting.seal/9)/6.f;
            float size=frame.h*.34f,margin=frame.h*.055f;
            smf::drawImage(draw,textures[sealSheet],{l+margin,b-margin-size},{l+margin+size,b-margin},
                           {u,v},{u+1.f/9,v+1.f/6},0xffffffff);
        }
        for(int side:{-1,1})for(int row:{-1,1}){
            Vec corner{side==1?l-3*k:r+3*k,row==1?t-3*k:b+3*k};
            bar(corner,{corner.x+side*26*k,corner.y},gold,1.6f);
            bar(corner,{corner.x,corner.y+row*15*k},gold,1.6f);
        }
    }
    void panel(const HudFrame& s){
        if(s.state==Phase::activity){workPanel(s);return;}
        if(s.state==Phase::scene){roadChoice(s);return;}
        const auto& path=s.journey->route;
        const auto& cfg=s.journey->cfg;
        const auto startHour=s.journey->hour;
        auto minutes=[](double v){return std::to_string(std::lround(v))+tr("min");};
        std::string title;
        auto from=s.journey->from;
        auto to=s.journey->to;
        if(s.journey->previewOnly)from="["+tr("sim")+"]  "+from;
        auto detail=timeText(startHour*60+s.passed)+"      "+tr("elapsed")+" "+minutes(s.passed)+"      "+tr("left")+" "+minutes(s.eta-s.passed);
        auto buttons=[](std::string yes,std::string no){return std::pair{yes,no};};
        auto hint=buttons(tr("start"),tr("cancel"));
        if(s.state==Phase::choice){
            if(s.vanilla){
                title=tr("vanillaPrompt");
                hint=buttons(tr("look"),tr("pass")+smf::divider()+tr("success")+" "+percentage(cfg.avoid*100));
            }else{
                title=tr("ambush")+"    |    "+threatText(s.threat,s.group);
                hint=buttons(tr("face"),tr("avoid")+smf::divider()+tr("success")+" "+percentage(cfg.avoid*100));
            }
            detail=tr("sneak")+" "+std::to_string(cfg.sneak)+"     "+detail;
        }else if(s.state==Phase::stopPrompt){
            auto stop=path.steps[s.last];stop.minutes+=s.stopExtra;
            title=tr("stopName")+"    "+minutes(stop.minutes)+"    "+timeText(startHour*60+stop.minutes);
            hint=buttons(tr("land"),tr("keep"));
        }else if(s.state==Phase::running){
            hint=buttons(tr(s.last?"stop":"none"),tr("cancel"));
        }
        auto area=prompts::panelBox(style,s.keys,w,h);
        k=area.scale;
        float width=s.keys.w*k,left=x+area.left,top=y+area.top,right=left+width;
        auto background=s.state==Phase::choice&&textures[eventSkin]?eventSkin:panelSkin;
        backdrop(s,background,left,top);
        float mainWidth=width-(style.times?172:36)*k,center=left+18*k+mainWidth*.5f;
        if(title.empty())heading(center,top+10*k,mainWidth,from,to);
        else label(center,top+10*k,style.title,mainWidth,title,gold);
        if(style.times){
            label(center,top+40*k,style.text,mainWidth,detail,muted);
            float eta=right-73*k;
            bar({right-143*k,top+12*k},{right-143*k,top+57*k},0x558d9ba6,1);
            label(eta,top+10*k,style.text-1,120*k,tr("eta"),muted);
            label(eta,top+30*k,25,120*k,timeText(startHour*60+s.eta),gold);
        }
        float track=top+(style.times?65:40)*k;
        float start=left+15*k,end=right-15*k;
        float progress=start+(end-start)*float(s.elapsed/path.total());
        bar({start,track},{end,track},0x558d9ba6,2);
        if(progress>start)bar({start,track},{progress,track},gold,2);
        if(!icon(progressSkin,{progress,track},6))smf::circle(draw,{progress,track},3*k,gold,16);
        if(style.hints){
            bool wait=s.state==Phase::running&&!s.last;
            int key=wait?prompts::count:(s.state==Phase::running?prompts::secondary:prompts::confirm);
            hints(s,left,top,s.keys.slots[prompts::cancel].y,key,hint.first,wait?muted:cream,prompts::cancel,hint.second);
        }
    }
};
}
void __stdcall renderTravel(){
    auto view=smf::viewport();
    if(!view||!(view->size.x>300&&view->size.y>200))return;
    hudReady=true;
    if(smf::blocking())return;
    auto snapshot=currentHud.load();
    std::string rest;
    if(snapshot&&!hidCursor.load())return;
    if(!snapshot){
        std::unique_lock lock(guard,std::try_to_lock);
        if(!lock)return;
        if(pending){queueTick();return;}
        if(Clock::now()>=horseNoticeUntil)return;
        rest=horseNotice;
    }
    hud::Board board{smf::foreground(),view->pos.x,view->pos.y,view->size.x,view->size.y,
                     std::min(view->size.x/1280.f,view->size.y/720.f)};
    if(!board.draw)return;
    if(!snapshot){
        float mid=board.x+board.w*.5f,top=board.y+board.h*.15f,k=board.k;
        board.box({mid-248*k,top},{mid+248*k,top+48*k});
        board.label(mid,top+13*k,20,470*k,rest,style.cream);
        return;
    }
    if(smf::mouseCursor&&hidCursor.load())smf::mouseCursor(-1);
    hud::loadImages();
    board.route(*snapshot);
    if(style.sky){
        auto skyBoard=board;
        skyBoard.k*=style.skyScale*.01f;
        skyBoard.skyDial(*snapshot);
    }
    board.panel(*snapshot);
    float stripHeight=board.statusStrip(*snapshot);
    if(snapshot->artwork)board.illustration(*snapshot,stripHeight);
}
