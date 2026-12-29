#include "toys.hpp"

namespace office {
namespace {

constexpr float tick = 1.f/120;
constexpr int maxBounces = 2;

bool finite(V v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// Gravity acts on all four flights. The glider loses lift as its airspeed falls.
float flight(Missile &m) {
    auto &v = m.velocity;
    switch (m.tool) {
        case Tool::Stapler:
            v.y -= 9.81f*tick;
            return .36f;
        case Tool::Band:
            v -= (v*.58f+up*9.81f)*tick;
            return 1.65f;
        case Tool::Plane: {
            const V level{v.x,0,v.z};
            const float lift = std::clamp((Vector3Length(level)-3.f)/2.f,0.f,1.f);
            const float glide = -.52f+.42f*std::cos(m.age*6.2f);
            const V bank = Vector3CrossProduct(level,up)*(.19f*std::cos(m.age*4.8f));
            v += (bank-level*.27f)*tick;
            v.y += Lerp(-9.81f,(glide-v.y)*3.6f,lift)*tick;
            return 3.2f;
        }
        case Tool::Extinguisher: {
            // Light foam approaches the room draft as the jet slows.
            constexpr V wind{1.15f,.34f,.23f};
            v += ((wind-v)*2.1f-up*7.4f)*tick;
            return .78f;
        }
        default: return 0;
    }
}

} // namespace

bool Toys::launch(Tool tool, V muzzle, V unitDirection) {
    const size_t needed = tool == Tool::Extinguisher ? 3 : 1;
    const float length = Vector3Length(unitDirection);
    if (count+needed > capacity || !finite(muzzle) || !std::isfinite(length) || length < .0001f) return false;
    const V aim = unitDirection*(1/length);
    auto emit = [&](V velocity) { missiles[count++] = {tool,muzzle,velocity,muzzle}; };
    switch (tool) {
        case Tool::Stapler: emit(aim*27.f); break;
        case Tool::Band: emit(aim*18.f); break;
        case Tool::Plane: emit(aim*8.4f); break;
        case Tool::Extinguisher: {
            // Keep a dense core. Rotate the two outer streams by the golden angle.
            const V side = Vector3Normalize(Vector3CrossProduct(aim,std::abs(aim.y) < .95f ? up : front));
            const V radial = side*std::cos(sprayAngle)+Vector3CrossProduct(side,aim)*std::sin(sprayAngle);
            emit(aim*14.f);
            emit(aim*13.f+radial*1.65f);
            emit(aim*12.f-radial*1.32f);
            sprayAngle = std::fmod(sprayAngle+2.399963f,2*PI);
            break;
        }
        default: return false;
    }
    return true;
}

bool Toys::advance(const Physics &physics, Missile &m) {
    m.previous = m.point;
    const float lifetime = flight(m);
    m.age += tick;
    float remaining = tick;
    while (remaining > 0) {
        const float distance = Vector3Length(m.velocity)*remaining;
        if (distance < 1.e-7f) break;
        const Hit hit = physics.pick({m.point,m.velocity},distance);
        if (hit.kind == HitKind::Miss) {
            m.point += m.velocity*remaining;
            break;
        }

        const float inward = Vector3DotProduct(m.velocity,hit.normal);
        const V reflected = (m.velocity-hit.normal*(2*inward))*.69f;
        const bool bounce = m.tool == Tool::Band && hit.kind != HitKind::Person &&
                            m.bounces < maxBounces && inward < 0 && Vector3LengthSqr(reflected) > 4;
        contacts[hits++] = {m.tool,hit,m.velocity,bounce};
        if (!bounce) return false;
        ++m.bounces;
        // Cast the unused part of the tick too, including a second wall in a corner.
        remaining *= std::clamp(1-hit.distance/distance,0.f,1.f);
        m.previous = m.point = hit.point+hit.normal*.0005f;
        m.velocity = reflected;
    }
    return m.age < lifetime;
}

void Toys::step(const Physics &physics, float dt) {
    hits = 0;
    if (!std::isfinite(dt) || dt <= 0) return;
    remainder += std::min(dt,8*tick);
    while (remainder >= tick) {
        remainder -= tick;
        size_t kept = 0;
        for (size_t i = 0; i < count; ++i) {
            if (!advance(physics,missiles[i])) continue;
            if (kept != i) missiles[kept] = missiles[i];
            ++kept;
        }
        count = kept;
    }
}

void Toys::clear() {
    count = hits = 0;
    remainder = sprayAngle = 0;
}

} // namespace office
