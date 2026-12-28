#pragma once
#include "physics.hpp"
#include <algorithm>

namespace office {

struct HitMarker {
    double started=-1;
    bool head=false;

    void record(const Hit &contact,double now) {
        if (contact.kind!=HitKind::Person) return;
        // All contacts in one frame share a pulse, with priority for a head hit.
        head=contact.bone==Head || (started==now && head);
        started=now;
    }

    float opacity(double now) const {
        if (started==-1 || now<started || now>=started+.24) return 0;
        return std::min(1.f,float((started+.24-now)/.18));
    }
};

} // namespace office
