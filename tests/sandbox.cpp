#include "sandbox.hpp"
#include "hit_marker.hpp"
#include "renderer.hpp"
#include <cassert>

using namespace office;

void checkMuzzle(Tool tool,V tip) {
    office::Frame frame;
    frame.tool=tool;
    frame.eye={{3,1.6f,7},ry(-.55f)};
    frame.weapon={{.04f,-.015f,.02f},rx(.12f)};
    const auto model=frame.weapon*equipment::viewFrame(tool);
    const V local=model.point(tip);
    for (float fov:{48.f,65.f,83.f}) {
        frame.fov=fov;
        const V at=frame.eye.local(frame.muzzlePoint());
        const float ratio=std::tan(equipment::field*.5f*DEG2RAD)/std::tan(fov*.5f*DEG2RAD);
        assert(Vector3Distance({at.x*ratio,at.y*ratio,at.z},local)<.00001f);
    }
    frame.avatar.emplace();
    frame.avatar->tool={{.6f,1,-2},ry(.26f)};
    const Pose outside=frame.avatar->tool*equipment::viewFrame(tool);
    assert(Vector3Distance(frame.muzzlePoint(),outside.point(tip))<.00001f);
    frame.travel=.062f;
    const auto slide=frame.slidePose(frame.avatar->tool)*equipment::viewFrame(tool);
    assert(Vector3Distance(slide.pos,outside.point({0,0,.062f}))<.00001f);
}

int main() {
    HitMarker marker;
    for (auto kind:{HitKind::Miss,HitKind::Wall,HitKind::Object}) {
        marker.record({kind,0,Head},0);
        assert(marker.opacity(0)==0 && !marker.head);
    }
    marker.record({HitKind::Person,0,Head},1);
    marker.record({HitKind::Person,1,Chest},1);
    assert(marker.head && marker.opacity(1)==1 && marker.opacity(1.06)==1);
    marker.record({HitKind::Object,0},1.1);
    assert(marker.head && std::abs(marker.opacity(1.15)-.5f)<.0001f);
    assert(marker.opacity(1.24)==0);
    marker.record({HitKind::Person,0,Chest},2);
    assert(!marker.head && marker.opacity(2)==1 && marker.opacity(2.24)==0);
    marker.record({HitKind::Person,1,Head},2);
    assert(marker.head);
    marker={};
    assert(marker.opacity(2)==0);

    checkMuzzle(Tool::Shotgun,equipment::shotgunTip);
    checkMuzzle(Tool::Cannon,equipment::cannonTip);
    int calls=0,hits=0;
    SandboxShot pellets;
    float width=0;
    pellets.sweep(0,27,.103f,11,[&](Ray ray,float length) {
        ++calls;
        assert(length>=27 && length<28);
        width=std::max(width,std::abs(ray.direction.x));
        return Hit{HitKind::Person,2,Chest,ray.direction};
    },[&](const Hit &contact,V direction) {
        assert(contact.index==2 && direction.z<-.99f);
        ++hits;
    });
    assert(calls==11 && hits==1 && width>.08f);

    SandboxShot wave;
    wave.active=true;
    int people=0,props=0;
    calls=0;
    auto pick=[&](Ray ray,float length) {
        ++calls;
        assert(length>=1 && length<1.02f);
        if (ray.position.z>-2) return Hit{};
        if (ray.direction.x>0) return Hit{HitKind::Object,2,Chest,ray.position};
        return Hit{HitKind::Person,2,Chest,ray.position};
    };
    auto apply=[&](const Hit &contact,V) {
        marker.record(contact,3);
        if (contact.kind==HitKind::Person) ++people;
        if (contact.kind==HitKind::Object) ++props;
    };
    wave.advance(.1f,pick,apply);
    assert(marker.opacity(3)==0);
    assert(people==0 && props==0 && calls==SandboxShot::lanes);
    wave.advance(.1f,pick,apply);
    assert(marker.opacity(3)==1 && !marker.head);
    assert(people==1 && props==1 && calls==3*SandboxShot::lanes);
    wave.advance(2,pick,apply);
    assert(!wave.active && people==1 && props==1 && calls==3*SandboxShot::lanes);

    SandboxShot wall;
    wall.active=true;
    wall.advance(1,[](Ray,float) { return Hit{HitKind::Wall}; },apply);
    assert(!wall.active && wall.swept==1 && people==1 && props==1);
    SandboxShot empty;
    empty.active=true;
    calls=0;
    empty.advance(5,[&](Ray,float) { ++calls; return Hit{}; },apply);
    assert(!empty.active && calls==SandboxShot::lanes*SandboxShot::reach);
}
