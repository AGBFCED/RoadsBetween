// Board methods, in logical units. All primitives are drawn on the existing
// framework draw list. No per-frame texture creation or game object access.
static unsigned opacity(unsigned c,float alpha){
    return (c&0xffffffu)|(unsigned((c>>24)*std::clamp(alpha,0.f,1.f)+.5f)<<24);
}
void skyDial(const HudFrame& s){
    const auto minutes=s.journey->hour*60+s.passed;
    float cx=x+w*.5f,horizon=y+87*k;
    auto at=[&](float u,float v){return Vec{cx+k*u,horizon-k*v};};
    auto stroke=[&](float a,float b,float c,float d,unsigned col,float weight=1.f){
        bar(at(a,b),at(c,d),col,weight);
    };
    auto disk=[&](float u,float v,float r,unsigned tint){
        smf::circle(draw,at(u,v),k*r,tint,32);
    };
    auto sun=screen::orbit(minutes,false);
    const unsigned blue=0xffffdfbd,amber=0xff74ceff;
    const float day=std::clamp(sun.height*2.f,0.f,1.f);
    // The texture occupies only the region above the map centre. Its edges
    // dissolve into the map. Missing textures leave the clock usable.
    if(textures[daySkin]&&textures[duskSkin]&&textures[nightSkin]){
        auto sky=screen::skyBlend(sun.height);
        auto layer=[&](Image image,float weight){
            if(weight>0)picture(image,at(-210,87),at(210,-67),opacity(0xffffffff,weight));
        };
        layer(duskSkin,sky.twilight);
        layer(sky.night?nightSkin:daySkin,sky.foreground);
    }
    constexpr float span=145,altitude=46;
    for(int i=-40;i<40;++i){
        float u=i/40.f,v=(i+1)/40.f;
        auto elev=[](float t){return 46.f*std::cos(t*1.57079633f);};
        float l=elev(u),r=elev(v);
        stroke(span*u,l,span*v,r,opacity(blue,.88f-.6f*day),1.4f);
        if(day>0)stroke(span*u,l,span*v,r,opacity(gold,day),1.4f);
        if(i%5==0&&i!=-40)stroke(span*u,l-3,span*u,l-(i%10?6.f:9.f),opacity(cream,.65f));
    }
    for(int side:{-1,1}){
        float d=float(side);
        for(int i=0;i<14;i++){
            float a=36+10.f*i;
            stroke(d*a,0,d*(a+10),0,opacity(gold,1.f-i*.055f),1.1f);
        }
        stroke(29*d,0,37*d,6,gold);stroke(29*d,0,37*d,-6,gold);
        if(day<1)for(int i=0;i<4;i++){
            float u=d*(21.f+23*i),v=21.f+float((i*17+side*3+8)%10)-i*3;
            auto color=opacity(blue,(1-day)*(.45f+i*.14f));
            stroke(u-2,v,u+2,v,color);stroke(u,v-2.6f,u,v+2.6f,color);
        }
    }
    auto body=[&](screen::Orbit o,bool moon){
        if(o.light<=0)return;
        float u=o.x*span,v=o.height*altitude,alpha=o.light;
        unsigned tint=moon?blue:amber;
        for(int r=4;r>0;r--)disk(u,v,10+3.f*r,opacity(tint,.075f*alpha));
        if(picture(moon?moonSkin:sunSkin,at(u-16,v+16),at(u+16,v-16),opacity(0xffffffff,alpha)))return;
        disk(u,v,11,opacity(0xff20170f,alpha));
        if(moon){
            disk(u,v,9.5f,opacity(blue,alpha));disk(u+3,v+2,8.4f,opacity(0xff39281e,alpha));
            disk(u+4,v+3,1.3f,opacity(cream,alpha));
        }else{
            for(int i=0;i<12;i++){
                float a=i*.523598776f,dx=std::cos(a),dy=std::sin(a),r=i%2?13.f:16.f;
                stroke(u+dx*10,v+dy*10,u+dx*r,v+dy*r,opacity(amber,alpha),1.6f);
            }
            disk(u,v,8.5f,opacity(amber,alpha));disk(u,v,6.5f,opacity(0xffc6f5ff,alpha));
        }
    };
    body(sun,false);body(screen::orbit(minutes,true),true);
    smf::rect(draw,at(-29,12),at(29,-12),opacity(style.bg,.52f),4*k,0);
    label(cx,horizon-8*k,16,52*k,timeText(minutes),cream);
}
void badge(Vec p,HudFrame::Glyph kind){
    auto at=[&](float u,float v){return Vec{p.x+u*k,p.y+v*k};};
    auto line=[&](float a,float b,float c,float d){bar(at(a,b),at(c,d),gold,1.35f);};
    auto gemMark=[&](float r){
        for(int side:{-1,1}){line(0,-r,side*r*.72f,0);line(0,r,side*r*.72f,0);}
    };
    using enum HudFrame::Glyph;
    switch(kind){
    case parcel:
        for(int sign:{-1,1}){line(-6,sign*5.f,6,sign*5.f);line(sign*6.f,-5,sign*6.f,5);}
        line(0,-5,0,5);line(-6,-1,6,-1);break;
    case coins:case ring:
        smf::circle(draw,at(0,1),5.5f*k,gold,20);smf::circle(draw,at(0,1),3.7f*k,shadow,20);
        if(kind==ring){line(-2,-5,0,-7);line(0,-7,2,-5);}else line(0,-1,0,3);
        break;
    case papers:
        line(-4,-6,-4,6);line(4,-6,4,6);line(-4,-6,4,-6);line(-4,6,4,6);
        line(-2,-2,2,-2);line(-2,1,1,1);break;
    case gem:gemMark(7);line(0,-6,0,5);break;
    case pace:
        for(float a:{-4.f,1.f}){line(a,-4,a+4,0);line(a+4,0,a,4);}break;
    case encounters:line(-6,0,0,0);line(0,0,5,-5);line(0,0,5,5);break;
    default:gemMark(6);smf::circle(draw,p,1.5f*k,gold,12);
    }
}
float statusStrip(const HudFrame& s){
    if(s.effects.empty())return 0;
    auto area=prompts::panelBox(style,s.keys,w,h);
    const float edge=x+area.left+s.keys.w*area.scale,limit=s.keys.w*area.scale;
    k=area.scale;
    // Reserve the space over the right edge, including over taller dialogue cards.
    // Wrap toward the sky and scale the entire group only if several rows need it.
    auto paint=[&](bool drawNow){
        float right=edge,top=y+area.top-31*k;
        for(auto e:s.effects){
            std::string text=tr(e.label);
            if(e.level)text+=" "+std::to_string(e.level);
            float width=std::min(limit,measure(text,14)*k+35*k);
            if(right-width<edge-limit-.1f){right=edge;top-=27*k;}
            if(drawNow){
                float left=right-width;
                smf::rect(draw,{left,top},{right,top+23*k},style.bg,4*k,0);
                badge({left+12*k,top+11.5f*k},e.glyph);
                label((left+right+13*k)*.5f,top+4*k,14,width-29*k,text,cream);
            }
            right-=width+5*k;
        }
        return y+area.top-top;
    };
    float room=area.top-(style.sky?154*style.skyScale*.01f+8:8)*std::min(w/1280.f,h/720.f);
    float needed=paint(false);
    if(room>0&&needed>room)k*=room/needed;
    return paint(true);
}
