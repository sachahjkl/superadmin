#include "liquid.hpp"
#include "mug.hpp"
#include <cassert>

using namespace office;

namespace {
// Reference the tapered wall independently of the shader's closed form.
V intersection(const ceramic::Cup &cup,Vector2 q,V surface,float wave,float time) {
    const float r=Vector2Length(q);
    const float curl=std::max(0.f,(r-.93f)/.07f);
    const float lift=wave*(.00075f*std::sin(6*q.x+3*q.y)*std::cos(4.3f*time)
                         +.00046f*std::sin(-4*q.x+8*q.y)*std::cos(5.7f*time));
    const float centre=surface.z+lift+.00135f*curl*curl;
    float y=centre;
    Vector2 xz{};
    for (int step=0;step<6;++step) {
        xz=q*(cup.inner(1000*y)*.001f+.00012f*curl);
        y=std::min(.050f,centre+surface.x*xz.x+surface.y*xz.y);
    }
    return {xz.x,y,xz.y};
}
}

int main() {
    const auto geometry=liquid::mesh();
    const auto &m=geometry.opaque;
    const size_t count=m.vertices.size()/3;
    assert(count>0 && count%3==0 && geometry.glass.triangles()==0);
    assert(m.normals.size()==3*count && m.colors.size()==4*count);
    assert(m.uv.size()==2*count && m.edges.size()==2*count);
    float area=0;
    for (size_t i=0;i<count;i+=3) {
        Vector2 q[3];
        for (size_t j=0;j<3;++j) {
            const size_t k=i+j;
            q[j]={m.uv[2*k],m.uv[2*k+1]};
            assert(Vector2Length(q[j])<=1.000001f);
            assert(std::abs(m.vertices[3*k]-.04394f*q[j].x)<1e-7f);
            assert(m.vertices[3*k+1]==.042f && m.normals[3*k+1]==1);
            assert(std::abs(m.vertices[3*k+2]-.04394f*q[j].y)<1e-7f);
        }
        area+=.5f*Vector2CrossProduct(q[2]-q[0],q[1]-q[0]);
        for (auto cup:{ceramic::held,ceramic::desk})
        for (V surface:{V{0,0,.042f},V{.6f,0,.042f},V{-.36f,.48f,.001f},V{0,-.55f,.019f}}) {
            for (float wave:{0.f,.5f,1.f}) for (float time:{0.f,.47f,1.9f}) {
                V v[3];
                for (int j=0;j<3;++j) {
                    v[j]=intersection(cup,q[j],surface,wave,time);
                    const V p=v[j];
                    assert(p.y>=-.028f && p.y<=.050f);
                    if (Vector2Length(q[j])==0) assert(p.y==surface.z);
                    if (Vector2Length(q[j])>.999f) {
                        const float wall=cup.inner(1000*p.y)*.001f;
                        const float edge=std::sqrt(p.x*p.x+p.z*p.z);
                        assert(edge>=wall && edge<wall+.00013f);
                    }
                }
                const V normal=Vector3CrossProduct(v[1]-v[0],v[2]-v[0]);
                assert(std::isfinite(Vector3Length(normal)) && normal.y>0);
            }
        }
    }
    assert(area>3.13f && area<=PI);
}
