using G=RE::GFxValue;
struct XY {double x,y;};
std::string timeText(double minute){
    int t=clockMinute(minute);
    return std::format("{:02}:{:02}",t/60,t%60);
}
bool invoke(G& g,const char* fn,std::initializer_list<G> args) {
    return g.Invoke(fn,nullptr,args.begin(),uint32_t(args.size()));
}
void removeOverlay(Map* m){
    G g;
    if(m->uiMovie&&m->uiMovie->GetVariable(&g,"_root.rbTravel")&&g.IsDisplayObject())
        g.Invoke("removeMovieClip");
}
struct Board {
    G clip;
    double w,h,x,y,scale;
    RE::NiCamera* camera=nullptr;
    bool inset=false;
    bool open(Map* m){
        auto movie=m->uiMovie.get();
        if(!movie)return false;
        auto r=movie->GetVisibleFrameRect();
        w=r.right-r.left;h=r.bottom-r.top;x=r.left;y=r.top;
        if(w<500||h<300||w>7000||h>4000)return false;
        scale=std::min(w/1280,h/720);
        G root;
        if(!movie->GetVariable(&root,"_root")||!root.IsDisplayObject())return false;
        if(!root.GetMember("rbTravel",&clip)||!clip.IsDisplayObject()){
            if(!root.CreateEmptyMovieClip(&clip,"rbTravel",9017))return false;
        }
        if(!clip.Invoke("clear"))return false;
        auto node=m->camera.cameraRoot.get();
        if(node)for(auto& child:node->GetChildren()){
            if(child && (camera=netimmerse_cast<RE::NiCamera*>(child.get())))break;
        }
        return true;
    }
    XY project(Point p){
        if(camera&&!inset){
            float a=0,b=0,c=0;
            if(RE::NiCamera::WorldPtToScreenPt3(camera->worldToCam,camera->port,world(p),a,b,c,1e-5f)
                &&std::isfinite(a)&&std::isfinite(b))return {x+a*w,y+(1-b)*h};
            return {-10000,-10000};
        }
        return {x+150*scale+(p.x-25000)*.008*scale,y+h*.43-(p.y+24600)*.008*scale};
    }
    void line(XY a,XY b,double width,unsigned color,int alpha=100){
        invoke(clip,"lineStyle",{width*scale,color,alpha});
        invoke(clip,"moveTo",{a.x,a.y});invoke(clip,"lineTo",{b.x,b.y});
    }
    void rect(double l,double t,double width,double height){
        invoke(clip,"lineStyle",{1.3*scale,0xa49476,95});
        invoke(clip,"beginFill",{0x11191c,94});invoke(clip,"moveTo",{l,t});
        for(auto p:{XY{l+width,t},XY{l+width,t+height},XY{l,t+height},XY{l,t}})invoke(clip,"lineTo",{p.x,p.y});
        clip.Invoke("endFill");
    }
    bool label(const char* id,int depth,double l,double t,double width,double size,const std::string& text,const char* color){
        G f;
        if(!clip.GetMember(id,&f)||!f.IsDisplayObject()){
            if(!invoke(clip,"createTextField",{id,depth,l,t,width,scale*(size+14)}) ||
                !clip.GetMember(id,&f)||!f.IsDisplayObject())return false;
            f.SetMember("selectable",false);f.SetMember("html",true);f.SetMember("embedFonts",true);
        }
        f.SetMember("_x",l);f.SetMember("_y",t);f.SetMember("_width",width);
        auto html=std::format("<p align='center'><font face='$EverywhereFont' size='{}' color='#{}'>{}</font></p>",
            int(std::lround(size*scale)),color,text);
        return f.SetTextHTML(html.c_str());
    }
    void dot(XY pt,double r,unsigned color){
        line(pt,pt,2*r+3,0x11191c);
        line({pt.x-.2,pt.y},{pt.x+.2,pt.y},2*r,color);
    }
    void path(XY a,XY b,bool done){
        if(done){
            line(a,b,5,0x171812);line(a,b,2.8,0xf4c36b);return;
        }
        double length=std::hypot(b.x-a.x,b.y-a.y);
        int n=std::clamp(int(length/(9*scale)),1,60);
        auto at=[&](double u){return XY{a.x+u*(b.x-a.x),a.y+u*(b.y-a.y)};};
        for(int i=0;i<n;i++){
            auto from=at(double(i)/n),to=at((i+.56)/n);
            line(from,to,4,0x101315,85);line(from,to,2,0xfff6d9,88);
        }
    }
};
bool draw(Map* m){
    Board g;
    if(!g.open(m))return false;
    auto& s=*trip;
    auto& r=s.route;
    double k=g.scale,mid=g.x+g.w/2;
    g.inset=!g.camera;
    auto onScreen=[&](XY p){return p.x>g.x+10&&p.x<g.x+g.w-10&&p.y>g.y+12&&p.y<g.y+g.h-140*k;};
    for(auto& step:r.steps)if(!onScreen(g.project(step.pos))){g.inset=true;break;}
    auto first=g.project(r.steps.front().pos),last=g.project(r.steps.back().pos);
    if(std::hypot(first.x-last.x,first.y-last.y)<40*k)g.inset=true;
    if(g.inset)g.rect(g.x+22*k,g.y+g.h*.43-215*k,256*k,430*k);
    if(!g.label("legend",4,g.x+22*k,g.y+g.h*.43-210*k,256*k,18,g.inset?tr("map"):"","E6D9BC"))return false;
    auto now=g.project(r.at(s.elapsed));
    for(size_t i=1;i<r.steps.size();i++){
        auto& a=r.steps[i-1];auto& b=r.steps[i];
        auto p=g.project(a.pos),q=g.project(b.pos);
        if(a.minutes<s.elapsed&&b.minutes>s.elapsed){g.path(p,now,true);g.path(now,q,false);}
        else g.path(p,q,b.minutes<=s.elapsed);
        if(safe(b.node))g.dot(q,3,0xdbd7bd);
    }
    g.dot(g.project(r.steps.front().pos),5,0xe2b260);
    auto end=g.project(r.steps.back().pos);
    g.line(end,{end.x,end.y-19*k},3,0xe9e3d5);
    g.line({end.x,end.y-17*k},{end.x+10*k,end.y-14*k},6,0xffdc88);
    g.dot(now,8,0xffbd4a);g.dot(now,3,0xfff6df);
    auto minutes=[&](double v){return std::to_string(std::lround(v))+tr("min");};
    std::string destination=tr(destID==cityID?"toGate":"toRiver");
    auto source=tr("here");
    if(distance(origin,road[river])<1600)source=tr("toRiver");
    if(distance(origin,road[gate])<800)source=tr("toGate");
    auto title=source+"  →  "+destination+"    |    "+tr("walk")+"  "+minutes(r.total())+"    |    "+tr("eta")+" "+timeText(startHour*60+r.total());
    if(mode==1)title="["+tr("sim")+"]  "+title;
    auto detail=timeText(startHour*60+s.elapsed)+"     "+tr("elapsed")+" "+minutes(s.elapsed)+"     "+tr("left")+" "+minutes(r.total()-s.elapsed);
    auto buttons=[&](std::string yes,std::string no){return "[E / A]  "+yes+"          [Esc / B]  "+no;};
    std::string hint=buttons(tr("start"),tr("cancel"));
    if(s.state==Phase::choice){
        title=tr("ambush")+"   ·   "+std::to_string(s.group)+tr("people");
        hint=buttons(tr("face"),tr("avoid")+"  "+std::to_string(s.cfg.avoid)+"%");
    }else if(s.state==Phase::stopPrompt){
        auto stop=r.steps[s.last];
        title=tr("stopName")+" #"+std::to_string(stop.node)+"    "+minutes(stop.minutes)+"    "+timeText(startHour*60+stop.minutes);
        hint=buttons(tr("land"),tr("keep"));
    }else if(s.state==Phase::running){
        hint=(s.last?"[R / X]  "+tr("stop"):tr("none"))+"        [Esc / B]  "+tr("cancel");
    }
    double top=g.y+g.h-161*k,l=mid-445*k,w=890*k;
    g.rect(l,top,w,112*k);
    g.line({l,top},{l+w,top},3,0x635f54);
    g.line({l,top},{l+w*s.elapsed/r.total(),top},3,0xf9c166);
    return g.label("heading",1,l,top+6*k,w,23,title,"F5D49D") &&
           g.label("status",2,l,top+41*k,w,19,detail,"F0F1EA") &&
           g.label("keys",3,l,top+73*k,w,18,hint,"E9D6B4");
}
