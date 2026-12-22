#pragma once
#include "road.hpp"

namespace rb {
// References used to draw the road can be in a different world from the
// selected map marker and from the actual, linked fast-travel landing.
struct Passage {
    unsigned start=0,via=0,landing=0;
    unsigned roadWorld=0,landingWorld=0;
    bool crossing=false;
    Point destination{};
    void finish(Arrival& ticket)const{
        if(ticket.endpoint)ticket.target.pos=destination;
    }
};
struct Portals {
    unsigned dragonborn=0,dawnguard=0; // runtime prefixes, never fixed DLC indices
    static unsigned cityArrival(unsigned marker){
        // Vanilla XMarkerHeading references for unloaded city markers.
        switch(marker){
            case 0x162ce:return 0xc07ef;
            case 0x1c390:return 0xc07d2;
            case 0x1c38a:return 0x47015;
            case 0x105f3a:return 0x105f3b;
            case 0xc44ab:case 0xc44ad:case 0xc44af:case 0xc44b1:case 0xc44b3:return marker+1;
            default:return 0;
        }
    }
    static unsigned cityGate(unsigned world){
        switch(world){
            case 0x1A26F:return 0xE732C;
            case 0x1691D:return 0xE732D;
            case 0x16BB4:return 0xE732E;
            case 0x37EDF:return 0xE7330;
            case 0x16D71:return 0xE7396;
            default:return 0;
        }
    }
    Passage select(unsigned origin,unsigned markerWorld,unsigned marker)const{
        constexpr unsigned tamriel=60;
        Passage r;
        r.landingWorld=markerWorld;
        if(cityGate(markerWorld))r.landing=cityArrival(marker);
        if(origin!=markerWorld){
            r.start=cityGate(origin);
            r.via=cityGate(markerWorld);
            if(r.start||r.via)r.roadWorld=tamriel;
        }
        if(dawnguard){
            unsigned canyon=dawnguard|0x1db8;
            if(origin==canyon&&markerWorld!=canyon){
                r.start=dawnguard|0x110b5;
                r.roadWorld=tamriel;
            }
            if(markerWorld==canyon){
                if(marker==(dawnguard|0x13f21))r.landing=dawnguard|0x13f22;
                if(marker==(dawnguard|0xfc6c))r.landing=dawnguard|0xd915;
            }
            if(markerWorld==canyon&&origin!=canyon){
                r.via=dawnguard|0x110b5;
                r.roadWorld=tamriel;
                r.crossing=true;
            }
            if(markerWorld==tamriel&&marker==(dawnguard|0xba4d)){
                r.via=dawnguard|0x8e42;
                r.landing=dawnguard|0xba4e;
                r.roadWorld=tamriel;
                r.crossing=true;
            }
        }
        if(dragonborn){
            unsigned island=dragonborn|0x800;
            if(markerWorld==tamriel&&marker==(dragonborn|0x16fe7))
                return {r.start,dragonborn|0x18fe2,dragonborn|0x18fe1,tamriel,island,true};
            if(markerWorld==island&&marker==(dragonborn|0x16fe6))
                return {0,dragonborn|0x18fe1,dragonborn|0x16fe4,island,tamriel,true};
        }
        return r;
    }
};
}
