#include "sip.hpp"
#include "mug.hpp"
#include <cassert>
#include <map>

using namespace office;

namespace {
void check(const Parts &parts,ceramic::Cup cup) {
    assert(parts.marks.size()==2);
    for (const Imprint &mark:parts.marks) {
        assert(mark.face==Imprint::Face::Print && mark.text=="Froment Software");
        assert(mark.radius*1000>cup.wall(mark.pose.pos.y*1000));
        assert(mark.taper==cup.taper);
    }
    const bool filled=!parts.pieces.empty();
    assert(parts.surfaces.size()==(filled ? 3 : 2));
    size_t triangles=0;
    for (const Surface &surface:parts.surfaces) {
        const bool liquid=&surface==&parts.surfaces.back() && filled;
        assert(surface.finish==(liquid ? Finish::Ink : Finish::Ceramic));
        const auto &v=surface.vertices;
        const auto &indices=surface.indices;
        std::map<std::pair<int,int>,int> edges;
        triangles+=indices.size()/3;
        for (auto index:indices) {
            assert(index<v.size());
            assert(std::abs(Vector3Length(v[index].normal)-1)<.0001f);
        }
        for (size_t i=0;i<indices.size();i+=3) {
            const auto &a=v[indices[i]],&b=v[indices[i+1]],&c=v[indices[i+2]];
            const V face=Vector3CrossProduct(b.point-a.point,c.point-a.point);
            assert(Vector3DotProduct(face,a.normal+b.normal+c.normal)>0);
            for (int j=0;j<3;++j) {
                int x=indices[i+j],y=indices[i+(j+1)%3];
                ++edges[std::minmax(x,y)];
            }
        }
        int upper=0,lower=0;
        for (const auto &[edge,count]:edges) {
            if (count==2) continue;
            assert(count==1);
            const V p=v[edge.first].point*1000;
            if (liquid) {
                assert(p.y>43 && std::hypot(p.x-cup.centre,p.z)>=cup.inner(p.y));
                continue;
            }
            assert(&surface==&parts.surfaces[1]);
            const float distance=std::hypot(p.x-cup.centre,p.z);
            assert(distance<cup.wall(p.y)-.25f && distance>cup.wall(p.y)-2);
            assert(v[edge.first].normal.x>.8f);
            if (p.y>0) ++upper;
            else ++lower;
        }
        if (&surface==&parts.surfaces[1]) assert(upper==lower && upper>=10);
    }
    if (cup.grip<80) assert(triangles<1600);
}
}

int main() {
    Parts desk;
    deskMug(desk);
    assert(desk.pieces.empty() && desk.surfaces.size()==2);
    check(desk,ceramic::desk);
    ceramic::coffeeSurface(desk,ceramic::desk,20,4);
    check(desk,ceramic::desk);
    const auto empty=equipment::emptyCup();
    assert(empty.pieces.empty() && empty.lofts.empty());
    check(empty,ceramic::held);
    check(equipment::coffee(),ceramic::held);
}
