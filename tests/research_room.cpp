#include "physics.hpp"
#include "research.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <set>

int main() {
    using namespace office;
    using namespace office::research;
    Level level;
    build(level);
    assert(level.landmarks.empty());
    const auto label=[&](string_view text) -> const Label & {
        const auto it=std::ranges::find(level.signs,text,&Label::text);
        assert(it!=level.signs.end() && it->align==0);
        return *it;
    };
    const auto &title=label("R&D");
    const auto &city=label("PARIS");
    const auto &warning=label("RESTRICTED ACCESS");
    const auto top=title.pose.local(city.pose.pos);
    const auto bottom=title.pose.local(warning.pose.pos);
    assert(std::abs(top.x)<.001f && std::abs(bottom.x)<.001f);
    assert(std::abs(top.z)<.001f && std::abs(bottom.z)<.001f);
    const float above=top.y-(title.size.y+city.size.y)*.5f;
    const float below=-bottom.y-(title.size.y+warning.size.y)*.5f;
    assert(above>0 && below>0 && std::abs(above-below)<.01f);
    assert(level.screens.size()==2 && level.screens[0].slot==0 && level.screens[1].slot==1);
    for (const auto &screen:level.screens) {
        assert(screen.content==Display::Research);
        assert(screen.size.x==2 && screen.size.y==1);
    }
    const auto model=tessellate(level.fixed);
    int triangles=model.opaque.triangles()+model.glass.triangles();
    Physics physics;
    physics.reset(level);
    std::set<string> keys;
    std::set<int> controls;
    for (int i=0;i<int(level.objects.size());++i) {
        const auto &e=level.objects[i];
        assert(e.use==Use::Research && !e.label.empty());
        assert(e.key.starts_with("research.") && keys.insert(e.key).second);
        assert(e.value>=Gravity && e.value<=Print && controls.insert(e.value).second);
        triangles+=tessellate(e.parts).opaque.triangles();
        const auto eye=e.bounds.pose.point({0,1.62f-e.bounds.pose.pos.y,1.25f});
        const auto cap=e.bounds.pose.point({-.175f,0,.063f});
        auto hit=physics.pick({eye,Vector3Normalize(cap-eye)},1.5f);
        assert(hit.kind==HitKind::Object && hit.index==i);
    }
    assert(controls.size()==6);
    assert(physics.passage(-1,{0,0,85.5f},{0,0,71},1.8f,.35f));
    assert(physics.passage(-1,{-11.5f,0,78},{11.5f,0,78},1.8f,.35f));
    assert(!physics.occupied({0,1.225f,85},{1.39f,1.215f,.3f}));
    for (float s:{-1.f,1.f}) {
        assert(!physics.occupied({11*s,1.55f,78},{.3f,1.54f,1.99f}));
        V gate=s<0?west:east;
        assert(!physics.occupied(gate-V{s,0,0},{1,portalHeight/2-.01f,portalWidth/2-.01f}));
        auto wall=physics.pick({gate,{s,0,0}},.2f);
        assert(wall.kind==HitKind::Wall);
    }
    assert(!physics.occupied(bed+up*1.01f,{.825f,1,.825f}));
    auto plate=physics.pick({bed+up,{0,-1,0}},1.1f);
    assert(plate.kind==HitKind::Wall && std::abs(plate.point.y-bed.y)<.001f);
    auto hoist=physics.pick({magnet-up,up},1.1f);
    assert(hoist.kind==HitKind::Wall && std::abs(hoist.point.y-magnet.y)<.001f);
    std::printf("Research: %d triangles, %zu solids, %zu controls\n",triangles,level.solids.size(),controls.size());
}
