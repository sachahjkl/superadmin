#pragma once
#include "physics.hpp"

namespace office {

struct SandboxShot {
    static constexpr int lanes=17;
    static constexpr float reach=12, speed=19;
    Pose origin;
    float distance=0;
    int swept=0;
    std::array<Hit,lanes> contacts{};
    std::array<bool,lanes> handled{};
    bool active=false;

    // Sweep each lane once per metre. A moving target can enter the front after launch.
    template<class Pick,class Apply>
    void sweep(float start,float length,float spread,int count,Pick pick,Apply apply) {
        for (int i=0;i<count;++i) {
            if (contacts[i].kind!=HitKind::Miss) continue;
            const float a=i*2.39996323f;
            const float r=spread*std::sqrt(float(i)/(count-1));
            const V path=rotate(origin.rot,{r*std::cos(a),r*std::sin(a),-1});
            const Ray ray{origin.pos+path*start,Vector3Normalize(path)};
            contacts[i]=pick(ray,length*Vector3Length(path));
        }
        // Resolve all contacts after the queries. Breaking glass cannot expose a second target.
        for (int i=0;i<count;++i) {
            auto &contact=contacts[i];
            if (contact.kind!=HitKind::Object && contact.kind!=HitKind::Person) continue;
            if (handled[i]) continue;
            bool duplicate=false;
            for (int j=0;j<lanes;++j)
                if (handled[j] && contacts[j].kind==contact.kind && contacts[j].index==contact.index) duplicate=true;
            if (!duplicate) apply(contact,Vector3Normalize(contact.point-origin.pos));
            handled[i]=true;
        }
    }

    template<class Pick,class Apply>
    void advance(float dt,Pick pick,Apply apply) {
        if (!active) return;
        distance=std::min(reach,distance+speed*dt);
        while (swept+1<=distance) {
            sweep(float(swept),1,.17f,lanes,pick,apply);
            ++swept;
            if (contacts[0].kind==HitKind::Wall || swept>=reach) {
                active=false;
                break;
            }
        }
    }
};

} // namespace office
