#include "comparison_room.hpp"
#include "physics.hpp"
#include "research.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using namespace office;
    Level level;
    comparisonRoom(level);
    assert(level.landmarks.size()==1 && level.landmarks.front().title=="Fork room");
    const Pose eye=level.landmarks.front().eye;
    assert(level.screens.size()==1);
    const Panel screen=level.screens.front();
    assert(screen.content==Display::Forks && screen.size.x==2*screen.size.y);
    assert(Vector3DotProduct(rotate(eye.rot,front),Vector3Normalize(screen.pose.pos-eye.pos))>.999f);

    auto triangles=[](const Parts &parts) {
        const auto mesh=tessellate(parts);
        return mesh.opaque.triangles()+mesh.glass.triangles();
    };
    int fixed=triangles(level.fixed),chairs=0;
    const int count=int(level.objects.size());
    research::build(level);
    Physics physics;
    physics.reset(level);
    assert(physics.passage(-1,{-23.5f,0,78},{-9,0,78},1.8f,.35f));
    assert(physics.passage(-1,{-23.5f,0,78},{eye.pos.x,0,eye.pos.z},1.8f,.35f));
    auto pick=[&](V from,V target,float reach) {
        auto hit=physics.pick({from,Vector3Normalize(target-from)},reach);
        assert(hit.kind==HitKind::Object);
        return hit.index;
    };
    int display=pick(eye.pos,screen.pose.pos,7);
    assert(pick({-11.1f,1.62f,78},screen.pose.pos,20)==display);
    assert(pick(screen.pose.point({0,0,1.35f}),screen.pose.pos,1.5f)==display);
    int seats=0,buttons=0;
    for (int i=0;i<count;++i) {
        const Entity &item=level.objects[i];
        const Pose at=item.bounds.pose;
        if (item.use==Use::Seat) {
            assert(item.model=="Office chair" && item.mass>0 && item.solid);
            assert(pick(at.point({0,1.105f,1}),at.point({0,.245f,.224f}),1.6f)==i);
            assert(pick(at.pos+up*.72f,screen.pose.pos,12)==display);
            chairs+=triangles(item.parts);
            ++seats;
        } else {
            assert(item.use==Use::Forks && item.label=="Compare forks");
            if (i==display) {
                assert(item.key=="forks.screen");
            } else {
                assert(item.key=="forks.compare");
                const V from=at.point({0,1.62f-at.pos.y,1.25f});
                assert(physics.passage(-1,{-16,0,74.5f},{from.x,0,from.z},1.8f,.35f));
                assert(pick(from,at.point({-.303f,0,.245f}),1.5f)==i);
                ++buttons;
            }
            fixed+=triangles(item.parts);
        }
    }
    assert(seats==2 && buttons==1);
    std::printf("Fork room: %d fixed triangles + %d chair triangles = %d\n",fixed,chairs,fixed+chairs);
}
