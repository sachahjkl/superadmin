#pragma once
#include "scene.hpp"

namespace office::lift {

enum Button { Call, Previous, Next, Go, Office, Open, Research };
enum class Deck { Staff, Executive, Research };
enum class Phase { Closed, Opening, Open, Closing, Loading, Moving };

inline constexpr V sill(Deck deck) {
    if (deck==Deck::Research) return {0,0,85};
    if (deck==Deck::Executive) return {0,0,45.55f};
    return {-4.3f,0,14.35f};
}
inline constexpr Deck deckAt(V point) {
    return point.z>56 ? Deck::Research : point.z>26 ? Deck::Executive : Deck::Staff;
}
inline constexpr const char *prefix(Deck deck) {
    return deck==Deck::Staff ? "amenities.lift." : deck==Deck::Executive ? "executive.lift." : "research.lift.";
}
inline bool inside(V p) {
    return std::abs(p.x)<1.17f && p.z>.30f && p.z<2.32f && p.y>0 && p.y<2.56f;
}
inline bool threshold(V p) {
    return std::abs(p.x)<1.03f && std::abs(p.z)<=.36f && p.y>0 && p.y<2.56f;
}
inline int index(const vector<Landing> &stops,const LiftStop &stop) {
    auto it=std::ranges::lower_bound(stops,stop,{},&Landing::stop);
    return it!=stops.end() && it->stop==stop ? int(it-stops.begin()) : -1;
}

struct Car {
    Phase phase=Phase::Closed;
    Deck deck=Deck::Staff, target=Deck::Staff;
    LiftStop selected;
    float aperture=0, elapsed=0, duration=0;
    int start=0, end=0;
    bool busy() const {
        return phase==Phase::Closing || phase==Phase::Loading || phase==Phase::Moving;
    }
    void open() {
        elapsed=0;
        phase=Phase::Opening;
    }
    void close(int from,int to,Deck destination) {
        start=from;
        end=to;
        target=destination;
        duration=2.2f+.62f*std::min(12,std::abs(end-start));
        elapsed=0;
        phase=Phase::Closing;
    }
    float fraction() const {
        return phase==Phase::Moving ? std::min(1.f,elapsed/duration) : 0;
    }
    float progress() const {
        const float t=fraction();
        return t*t*(3-2*t);
    }
    float speed() const { return 4*fraction()*(1-fraction()); }
    float travel() const { return 4*(end-start)*progress(); }
    float offset() const { return .69f*aperture*aperture*(3-2*aperture); }
    void step(float dt,bool ready) {
        elapsed+=dt;
        if (phase==Phase::Opening) {
            aperture=std::min(1.f,aperture+dt*1.15f);
            if (aperture==1) phase=Phase::Open;
        } else if (phase==Phase::Closing) {
            aperture=std::max(0.f,aperture-dt*1.15f);
            if (!aperture) phase=Phase::Loading;
        }
        if (phase==Phase::Loading && ready) {
            phase=Phase::Moving;
            elapsed=0;
        }
    }
};

} // namespace office::lift
