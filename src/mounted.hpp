#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>

namespace rb {
inline bool horseRace(unsigned id,std::string_view editor){
    if(id==0x131fd||id==0xde505)return true;
    // Custom horse races often extend the vanilla editor ID.
    return editor.find("Horse")!=std::string_view::npos||
           editor.find("horse")!=std::string_view::npos||editor.find("HORSE")!=std::string_view::npos;
}
struct MountedCooldown {
    // Only the completed arrival day is saved. Confirmations are transient.
    double arrival=-1;
    bool waiting=false;
    int remaining(double day,int hours)const{
        if(hours<=0||arrival<0||!std::isfinite(day)||!std::isfinite(arrival))return 0;
        const double passed=std::max(0.,(day-arrival)*1440.);
        // Ignore sub-microsecond noise when rounding up at an exact minute.
        return int(std::ceil(std::max(0.,hours*60.-passed-1e-8)));
    }
    int confirm(double day,int hours){
        int left=remaining(day,hours);
        waiting=hours>0&&!left&&std::isfinite(day)&&day>=0;
        return left;
    }
    bool finish(double day){
        if(!waiting)return false;
        waiting=false;
        if(!std::isfinite(day)||day<0)return false;
        arrival=day;
        return true;
    }
};
}
