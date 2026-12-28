#include "scene.hpp"
#include <cassert>
#include <iostream>
#include <set>

using namespace office;

namespace {
constexpr V eye{0,1.39f,37};

bool crosses(V from,V to,const Bounds &box) {
    V a=box.pose.local(from),b=box.pose.local(to),h=box.size*.5f;
    float start=0,end=1;
    auto slab=[&](float x,float y,float half) {
        if (std::abs(y-x)<.00001f) return std::abs(x)<=half;
        float first=(-half-x)/(y-x),last=(half-x)/(y-x);
        start=std::max(start,std::min(first,last));
        end=std::min(end,std::max(first,last));
        return start<=end;
    };
    return slab(a.x,b.x,h.x) && slab(a.y,b.y,h.y) && slab(a.z,b.z,h.z);
}

void accessible(const Level &level,V from,const Entity &target) {
    V to=target.bounds.pose.pos;
    assert(Vector3Distance(from,to)<2.2f);
    for (auto &box:level.solids) assert(!crosses(from,to,box));
    for (auto &other:level.objects)
        if (&other!=&target) assert(!crosses(from,to,other.bounds));
}
}

int main() {
    Level level;
    addThrone(level);
    Parts scene=level.fixed;
    std::set<string> keys;
    std::set<int> steps;
    int seats=0;
    for (const Entity &object:level.objects) {
        assert(keys.insert(object.key).second);
        assert(object.solid && object.mass==0);
        Pose pose=object.bounds.pose;
        scene.add(object.parts,pose);
        if (object.use==Use::Throne) {
            ++seats;
            assert(object.key=="executive.throne");
            assert(Vector3Distance(pose.pos,{0,.6f,37})<.001f && pose.rot.w==1);
            for (float x:{-1.1f,1.1f}) accessible(level,{x,1.68f,37},object);
        } else {
            assert(object.use==Use::Page && steps.insert(object.value).second);
            assert(object.parts.marks.size()==1);
            assert(object.parts.marks.front().text==(object.value<0 ? "Previous" : "Next"));
            assert(pose.pos.x*object.value>0);
            assert(Vector3DotProduct(rotate(pose.rot,{0,0,1}),Vector3Normalize(eye-pose.pos))>.95f);
            accessible(level,eye,object);
        }
    }
    assert(seats==1 && steps==std::set<int>({-1,1}));
    for (int i=-2;i<=2;++i) {
        V tile{i*3.f,1.5f,26.6f};
        for (auto &box:level.solids) assert(!crosses(eye,tile,box));
        for (auto &object:level.objects) assert(!crosses(eye,tile,object.bounds));
    }
    Geometry mesh=tessellate(scene);
    int count=mesh.opaque.triangles()+mesh.glass.triangles();
    std::cout << count << " triangles" << std::endl;
    assert(count<75000);
    float seat=0,top=0;
    const auto &v=mesh.opaque.vertices;
    for (size_t i=0;i<v.size();i+=3) {
        V point{v[i],v[i+1],v[i+2]};
        assert(point.y>=.0239f && Vector3Distance(eye,point)>.20f);
        if (point.z<36.7f) assert(point.y<eye.y);
        if (point.z>36.6f && point.z<37.2f && std::abs(point.x)<.36f)
            seat=std::max(seat,point.y);
        top=std::max(top,point.y);
    }
    assert(std::abs(seat-.57f)<.001f && top>2.4f);
}
