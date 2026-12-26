#pragma once
#include "road.hpp"

namespace rb::screen {
struct XY {float x,y;};
// Local game minutes drive both orbits, including long trips across midnight.
// Fade over a short interval on either side of the horizon.
struct Orbit { float x,height,light; };
inline Orbit orbit(double minute,bool moon){
    double phase=std::remainder(minute-(moon?0.:720.),1440.)/720.;
    double edge=std::abs(phase);
    double light=std::clamp((.545-edge)/.09,0.,1.);
    return {float(phase*2.),float(std::cos(phase*3.141592653589793)),float(light*light*(3-2*light))};
}
// Twilight sits behind the day or night layer. Keep the centre of the
// feathered landscape at 80% coverage even while both layers are visible.
struct SkyBlend { float twilight,foreground; bool night; };
inline SkyBlend skyBlend(float elevation){
    float t=std::min(1.f,std::abs(elevation)*2.f);
    float front=.8f*t*t*(3.f-2.f*t);
    return {(.8f-front)/(1.f-front),front,elevation<0};
}
struct Pins {
    std::optional<XY> start,end;
    float aspect=16.f/9;
};
constexpr XY missing{64,64};
inline XY mix(XY a,XY b,float t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t};}
inline bool usable(XY q){return std::isfinite(q.x)&&std::isfinite(q.y)&&std::abs(q.x)<32&&std::abs(q.y)<32;}
inline bool visible(XY q){return q.x>=0 && q.x<=1 && q.y>=0 && q.y<=1;}

// Use a short, symmetric part of the route for camera tracking. The pawn
// still follows the exact route including tight bends and changes in height.
inline Point focus(const Plan& path,double minute,double duration){
    double radius=std::min({minute,path.total()-minute,path.total()*.085/duration,3.});
    Point p=path.at(minute);
    if(radius<=0)return p;
    auto left=path.at(minute-radius),right=path.at(minute+radius);
    auto mid=lerp(left,right,.5);
    return lerp(p,mid,std::min(.55,320./std::max(1.,distance(mid,p))));
}
// Invert two world-space camera probes to pan in XY only. Works with rotated maps.
inline XY pan(XY target,XY east,XY north,double dt){
    double ex=east.x-target.x,ey=east.y-target.y,nx=north.x-target.x,ny=north.y-target.y;
    double det=ex*ny-nx*ey;
    if(!std::isfinite(det)||std::abs(det)<1e-10||!usable(target)||!(dt>0))return {};
    auto x=target.x-.5,y=target.y-.5;
    if(std::hypot(x,y)<.0012)return {};
    double dx=1024*(x*ny-y*nx)/det,dy=1024*(y*ex-x*ey)/det;
    double len=std::hypot(dx,dy);
    if(!std::isfinite(len)||len<10)return {};
    dt=std::min(dt,.06);
    double ratio=std::min({1-std::exp(-10*dt),.45,300000*dt/len});
    return {float(dx*ratio),float(dy*ratio)};
}
// Dash indices are fixed to trip distance, independent of the moving head and screen clipping.
template<class Draw>
inline void dashes(double begin,double end,double elapsed,double period,float lo,float hi,Draw draw){
    if(!(end>begin&&period>0))return;
    auto span=end-begin;
    auto first=std::max(elapsed,begin+lo*span),last=begin+hi*span;
    if(last<=first)return;
    for(double base=std::floor(first/period)*period;base<last;base+=period){
        double a=std::max(first,base),b=std::min(last,base+.52*period);
        if(b>a)draw(float((a-begin)/span),float((b-begin)/span));
    }
}

// A missing or behind-camera point must never invalidate unrelated segments.
enum class Source {none,camera,aligned,icons,partial,held};
struct Tracking {
    XY start{},end{};
    bool initialized=false;
    double lost=0;
};
inline Source align(const Plan& path,const Pins& pins,std::vector<XY>& points,
                    Tracking* track=nullptr,double delta=0){
    if(path.steps.size()<2||!(path.total()>0))return Source::none;
    if(points.size()==path.steps.size()){
        size_t good=0;
        for(size_t i=0;i<points.size();++i){
            if(usable(points[i])){++good;continue;}
            points[i]=missing;
            if(i&&i+1<points.size()&&usable(points[i-1])&&usable(points[i+1])){
                const auto& steps=path.steps;
                double span=steps[i+1].minutes-steps[i-1].minutes;
                if(span>0&&span<3){
                    points[i]=mix(points[i-1],points[i+1],float((steps[i].minutes-steps[i-1].minutes)/span));
                    ++good;
                }
            }
        }
        // A replacement map may expose an unrelated scene camera. Fall back
        // only before acquiring a valid camera, never on a single late marker.
        bool unrelated=false;
        if(good==points.size()&&pins.start&&pins.end&&(!track||!track->initialized)){
            auto span=[&](XY a,XY b){return std::hypot((a.x-b.x)*pins.aspect,a.y-b.y);};
            auto apart=span(*pins.start,*pins.end);
            auto tolerance=std::max(.08f,apart*.4f);
            unrelated=span(points.front(),*pins.start)>tolerance||
                span(points.back(),*pins.end)>tolerance||span(points.front(),points.back())<apart*.35f;
        }
        if(good>=2&&!unrelated){
            // Smooth only the marker-to-camera discrepancy. Filtering absolute
            // pixel positions would make the road lag behind a moving map.
            auto offset=[&](XY point,const std::optional<XY>& pin){
                if(!pin||!visible(*pin)||!usable(point))return XY{};
                XY d{pin->x-point.x,pin->y-point.y};
                if(std::hypot(d.x*pins.aspect,d.y)>.09f)return XY{};
                return d;
            };
            XY a=offset(points.front(),pins.start),b=offset(points.back(),pins.end);
            if(track){
                float amount=track->initialized?float(1-std::exp(-14*std::clamp(delta,0.,.05))):1.f;
                a=track->start=mix(track->start,a,amount);
                b=track->end=mix(track->end,b,amount);
                track->initialized=true;
            }
            const auto reach=std::min(45.,path.total()*.5);
            for(size_t i=0;i<points.size();i++){
                if(!usable(points[i]))continue;
                const double t=path.steps[i].minutes;
                auto d=t<reach?mix(a,{},float(t/reach)):
                    t>path.total()-reach?mix(b,{},float((path.total()-t)/reach)):XY{};
                points[i].x+=d.x;points[i].y+=d.y;
            }
            if(good<points.size())return Source::partial;
            return pins.start||pins.end?Source::aligned:Source::camera;
        }
    }
    points.clear();
    if(!pins.start||!pins.end||!(pins.aspect>0))return Source::none;
    // Map XY onto the observed icon vector in screen pixels. Preserve rotation,
    // bends and aspect ratio even when a UI replacement hides the scene camera.
    auto first=path.steps.front().pos,last=path.steps.back().pos;
    double dx=last.x-first.x,dy=first.y-last.y,den=dx*dx+dy*dy;
    if(den<1)return Source::none;
    auto a=*pins.start,b=*pins.end;
    double u=(b.x-a.x)*pins.aspect,v=b.y-a.y;
    double c=(dx*u+dy*v)/den,s=(dx*v-dy*u)/den;
    for(auto& step:path.steps){
        double x=step.pos.x-first.x,y=first.y-step.pos.y;
        XY q{a.x+float((x*c-y*s)/pins.aspect),a.y+float(x*s+y*c)};
        if(!usable(q)){points.clear();return Source::none;}
        points.push_back(q);
    }
    points.front()=a;points.back()=b;
    return Source::icons;
}
// Reuse only a recent frame from the same trip, never a previous destination.
inline Source stabilize(const Plan& path,const Pins& pins,std::vector<XY>& points,
                        Tracking& tracking,double dt,const std::vector<XY>* previous){
    auto mode=align(path,pins,points,&tracking,dt);
    if(mode!=Source::none){
        tracking.lost=0;
        return mode;
    }
    tracking.lost+=std::max(0.,dt);
    if(tracking.lost<=.35&&previous&&previous->size()==path.steps.size()){
        points=*previous;return Source::held;
    }
    return mode;
}
// Intersect a segment with the visible map before emitting dashes.
inline bool clip(XY a,XY b,float& lo,float& hi){
    if(!usable(a)||!usable(b))return false;
    lo=0;hi=1;
    auto axis=[&](float x,float d){
        if(d==0)return x>=0&&x<=1;
        float t=-x/d,u=(1-x)/d;
        if(t>u)std::swap(t,u);
        lo=std::max(lo,t);hi=std::min(hi,u);
        return lo<=hi;
    };
    return axis(a.x,b.x-a.x)&&axis(a.y,b.y-a.y);
}
}
