#pragma once

namespace rb::runtime {
struct Call {unsigned id,offset;};
struct Target {
    unsigned game,skse;
    const char* version;
    const char* addressFile;
    Call travel,frame,wait;
    constexpr bool accepts(unsigned exe,unsigned loader,bool editor)const{
        return !editor&&exe==game&&loader==skse;
    }
    // Respect a compatible calendar hook only when another known caller
    // reaches the same implementation. Never try the other runtime's addresses.
    template<class Resolve>
    auto clock(Resolve resolve)const{
        auto update=resolve(travel);
        if(update&&(update==resolve(frame)||update==resolve(wait)))return update;
        return decltype(update){};
    }
};
// Calendar::Update call sites per Engine Fixes, calendar_skipping.h.
inline constexpr Target se{0x01050610,0x02000140,"1.5.97",
    "Data/SKSE/Plugins/version-1-5-97-0.bin",{39373,0x2B1},{35567,0x3A},{39410,0x78}};
inline constexpr Target ae{0x01064920,0x02020060,"1.6.1170",
    "Data/SKSE/Plugins/versionlib-1-6-1170-0.bin",{40445,0x268},{36566,0x3A},{40485,0x78}};
}
