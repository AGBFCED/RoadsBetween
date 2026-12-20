// Game thread only. Use symbols exported by the player's own map movie.
// No GFx objects cross into the SKSE Menu Framework draw callback.
namespace mapbuttons {
using namespace rb::prompts;
using Value=RE::GFxValue;
using Info=RE::GFxValue::DisplayInfo;
Device device;
std::atomic<std::uint64_t> screenSize{};
constexpr char layerName[]="__roadsBetweenKeys";
struct Cache {
    RE::GPtr<RE::GFxMovieView> movie;
    int mask=-1;
    bool pad=false,ready=false;
    std::uint64_t size=0;
} cache;
void remove(){
    if(cache.movie){
        Value group;
        if(cache.movie->GetVariable(&group,"_root.__roadsBetweenKeys")&&group.IsDisplayObject())
            group.Invoke("removeMovieClip");
    }
    cache={};
}
bool place(Value& group,const Art& button,const Slot& slot,float maxWidth,float sx,float sy){
    Value clip;
    bool native=group.AttachMovie(&clip,button.symbol,button.file)&&clip.IsDisplayObject();
    if(!native){
        if(!group.AttachMovie(&clip,"ButtonArt",button.file)||!clip.IsDisplayObject())return false;
        Value frame(static_cast<double>(button.frame));
        if(!clip.Invoke("gotoAndStop",nullptr,&frame,1)||
           mapui::number(clip,"_currentframe",-1)!=button.frame)return false;
    }
    Value bounds;
    if(!clip.Invoke("getBounds",&bounds,&clip,1)||!bounds.IsObject())return false;
    float l=mapui::number(bounds,"xMin"),r=mapui::number(bounds,"xMax");
    float t=mapui::number(bounds,"yMin"),b=mapui::number(bounds,"yMax");
    if(!(r-l>=3&&r-l<240&&b-t>=3&&b-t<150))return false;
    float zoom=std::min(maxWidth/(r-l),23.f/(b-t));
    Info info;
    info.SetScale(100*sx*zoom,100*sy*zoom);
    info.SetPosition((slot.x-(r+l)*zoom*.5f)*sx,(slot.y-(b+t)*zoom*.5f)*sy);
    info.SetAlpha(slot.enabled?100:45);
    info.SetVisible(true);
    return clip.SetDisplayInfo(info);
}
bool sync(Map* m,const Layout& layout,bool pad){
    auto size=screenSize.load();
    if(!style.gameButtons||!m||!m->uiMovie||!size){remove();return false;}
    int mask=int(layout.h)*64;
    for(int i=0;i<count;i++)if(auto& s=layout.slots[i];s.used())mask|=(s.enabled?1:2)<<(2*i);
    if(cache.movie.get()==m->uiMovie.get()&&cache.size==size&&cache.pad==pad&&cache.mask==mask)return cache.ready;
    remove();
    if(!(mask&63))return false;
    cache={m->uiMovie,mask,pad,false,size};
    auto movie=m->uiMovie.get();
    auto frame=movie->GetVisibleFrameRect();
    float w=float(size>>32),h=float(size&0xffffffff);
    float x=(frame.right-frame.left)/w,y=(frame.bottom-frame.top)/h;
    if(!(x>.02&&x<8&&y>.02&&y<8&&std::isfinite(frame.left)&&std::isfinite(frame.top)))return false;
    auto box=panelBox(style,layout,w,h);
    Value root,group;
    if(!movie->GetVariable(&root,"_root")||!root.IsDisplayObject()||
       !root.CreateEmptyMovieClip(&group,layerName)||!group.IsDisplayObject())return false;
    Info pos;
    pos.SetPosition(frame.left+x*box.left,frame.top+y*box.top);
    pos.SetVisible(false);
    if(!group.SetDisplayInfo(pos))return false;
    for(int i=0;i<count;i++)if(layout.slots[i].used()){
        if(!place(group,art[pad][i],layout.slots[i],!pad&&i==cancel?40.f:24.f,x*box.scale,y*box.scale)){
            group.Invoke("removeMovieClip");
            spdlog::info("session {} map button unavailable, using local button icons",serial);
            return false;
        }
    }
    pos.SetVisible(true);
    cache.ready=group.SetDisplayInfo(pos);
    spdlog::info("session {} map buttons {} device {}",serial,cache.ready,pad?"gamepad":"keyboard");
    return cache.ready;
}
}
