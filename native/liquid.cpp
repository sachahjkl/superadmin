#include "liquid.hpp"
#include "mug.hpp"

namespace office::liquid {

Geometry mesh() {
    // Extra rings resolve the contact angle within two millimetres of the wall.
    constexpr float rings[]{.10f,.20f,.30f,.40f,.50f,.60f,.70f,.80f,.88f,.93f,.965f,.985f,1.f};
    constexpr int sides=64;
    const float radius=ceramic::held.inner(42)*.001f;
    Geometry geometry;
    auto &mesh=geometry.opaque;
    constexpr int count=3*sides*(2*int(std::size(rings))-1);
    mesh.vertices.reserve(3*count);
    mesh.uv.reserve(2*count);
    mesh.normals.reserve(3*count);
    mesh.colors.resize(4*count,255);
    mesh.edges.resize(2*count);
    auto emit=[&](Vector2 q) {
        mesh.vertices.insert(mesh.vertices.end(),{radius*q.x,.042f,radius*q.y});
        mesh.uv.insert(mesh.uv.end(),{q.x,q.y});
        mesh.normals.insert(mesh.normals.end(),{0,1,0});
    };
    Vector2 circle[sides];
    for (int i=0;i<sides;++i) {
        const float angle=2*PI*i/sides;
        circle[i]={std::cos(angle),std::sin(angle)};
    }
    float inner=0;
    for (float outer:rings) {
        for (int i=0;i<sides;++i) {
            const Vector2 a=circle[i],b=circle[(i+1)%sides];
            emit(a*inner);
            emit(b*outer);
            emit(a*outer);
            if (inner>0) {
                emit(a*inner);
                emit(b*inner);
                emit(b*outer);
            }
        }
        inner=outer;
    }
    return geometry;
}

} // namespace office::liquid
