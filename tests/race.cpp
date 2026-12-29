#include "race.hpp"

#include <cassert>
#include <iostream>

using namespace office;
using namespace office::race;

namespace {

bool blocked(const Level &level, V point, float radius=0) {
    for (const Bounds &box : level.solids) {
        const V p = box.pose.local(point);
        if (std::abs(p.x)<box.size.x/2+radius && std::abs(p.z)<box.size.z/2+radius &&
            std::abs(p.y)<box.size.y/2) return true;
    }
    return false;
}

void hall(const Level &level) {
    assert(level.landmarks.size()==1 && level.landmarks[0].title=="Chair racing");
    assert(!blocked(level,level.landmarks[0].eye.pos,.4f));
    for (float x=11.1f;x<33;x+=.25f) {
        assert(blocked(level,{x,2,62.1f}) && blocked(level,{x,2,84.9f}));
        for (float z=62.1f;z<85;z+=.25f) {
            assert(blocked(level,{x,-.01f,z}));
            assert(blocked(level,{x,5.21f,z}));
        }
    }
    for (float z=62.1f;z<85;z+=.25f) assert(blocked(level,{32.9f,2,z}));
    for (float z=76.1f;z<80;z+=.25f) for (float x=11;x<14;x+=.25f)
        for (float y=.1f;y<3.1f;y+=.25f) assert(!blocked(level,{x,y,z}));
    assert(level.objects.size()==2);
    const auto &chair = level.objects[0];
    assert(chair.key=="race.chair" && chair.use==Use::Seat && chair.mass>0 && chair.person.empty());
    Pose pose = chair.bounds.pose;
    assert(Vector3Distance(pose.point(front*3.5f),gates[0])<.001f);
    assert(!blocked(level,pose.pos,.5f));
    const auto &reset = level.objects[1];
    assert(reset.use==Use::Research && reset.value==100 && reset.bounds.pose.pos.z>80);
    int fixed = tessellate(level.fixed).opaque.triangles();
    int total = fixed;
    for (auto &object : level.objects) total += tessellate(object.parts).opaque.triangles();
    std::cout << "Hall: " << fixed << " fixed, " << total << " total triangles.\n";
    assert(fixed<4000 && total<16000);
}

float drive(const Level &level, Lap &lap, float speed) {
    V at{14.1f,.515f,75};
    vector<Transition> events;
    for (V end : {V{14.1f,.515f,68.1f},V{17.1f,.515f,65.1f},V{26.9f,.515f,65.1f},
                  V{29.9f,.515f,68.1f},V{29.9f,.515f,78.9f},V{26.9f,.515f,81.9f},
                  V{17.1f,.515f,81.9f},V{14.1f,.515f,78.9f},V{14.1f,.515f,73}}) {
        const V start = at;
        const int steps = int(std::ceil(Vector3Distance(start,end)*120/speed));
        for (int i=1;i<=steps;++i) {
            V to = Vector3Lerp(start,end,float(i)/steps);
            assert(!blocked(level,to,.48f) && !blocked(level,to+up,.48f));
            Transition event = lap.step(at,to,Vector3Distance(at,to)/speed);
            if (event!=Transition::None) events.push_back(event);
            at = to;
        }
    }
    assert((events==vector<Transition>{Transition::Start,Transition::Gate,Transition::Gate,
                                      Transition::Gate,Transition::Finish}));
    assert(lap.finished && !lap.running && lap.next==0);
    const float length = 65.2f-12*(2-std::sqrt(2.f));
    assert(std::abs(lap.elapsed*speed-length)<.002f);
    return lap.elapsed;
}

void errors() {
    Lap lap;
    const V before = gates[0]-front*.1f, after = gates[0]+front*.1f;
    assert(lap.step(after,before,.04f)==Transition::None);
    assert(lap.step(before,gates[0],.02f)==Transition::Start);
    assert(lap.step(gates[0],after,.02f)==Transition::None);
    assert(lap.step(after,before,.04f)==Transition::None);
    assert(lap.step(before,after,.04f)==Transition::None && lap.next==1);
    assert(lap.step(after,after,4)==Transition::None && lap.elapsed>4);
    assert(lap.step(after,gates[1],.01f)==Transition::Cancel);
    assert(!lap.running && !lap.finished && !lap.elapsed);
    assert(lap.step(before,after,.04f)==Transition::Start);
    assert(lap.step(gates[1]-V{.1f,0,0},gates[1],.02f)==Transition::Cancel);
    assert(lap.step(before,after,.04f)==Transition::Start);
    assert(lap.step(after,{11,.515f,78},.4f)==Transition::Cancel);
    assert(lap.step(before,after,.04f)==Transition::Start);
    assert(lap.step(after,{16.9f,.515f,68.1f},.6f)==Transition::None);
    assert(lap.step({16.9f,.515f,68.1f},{17.3f,.515f,67.9f},.04f)==Transition::Cancel);
    assert(lap.step(before,after,.04f)==Transition::Start);
    assert(lap.step(after,{14.1f,.515f,81.9f},.5f)==Transition::None);
    assert(lap.step({14.1f,.515f,81.9f},gates[3],.5f)==Transition::None);
    assert(lap.step(gates[3],{29.9f,.515f,81.9f},.5f)==Transition::None);
    assert(lap.step({29.9f,.515f,81.9f},gates[2],.5f)==Transition::None);
    assert(lap.step(gates[2],{29.9f,.515f,65.1f},.5f)==Transition::None);
    assert(lap.step({29.9f,.515f,65.1f},gates[1],.5f)==Transition::None);
    const V wrong = gates[1]-V{.2f,0,0};
    assert(lap.step(gates[1],wrong,.04f)==Transition::None);
    assert(lap.next==1 && !lap.finished);
    assert(lap.step(wrong,wrong,2)==Transition::None);
    assert(lap.step(wrong,gates[1],.04f)==Transition::Gate);
    assert(lap.next==2 && lap.running);
    assert(lap.step(gates[1],wrong,.04f)==Transition::None);
    assert(lap.step(wrong,gates[1],.04f)==Transition::None && lap.next==2);
}

} // namespace

int main() {
    Level level;
    race::build(level);
    hall(level);
    Lap lap;
    const float first = drive(level,lap,6);
    assert(first==lap.best);
    drive(level,lap,4);
    assert(lap.best==first);
    const float fastest = drive(level,lap,8);
    assert(lap.best==fastest && fastest<first);
    lap.cancel();
    assert(!lap.finished && lap.best==fastest && lap.elapsed==0);
    errors();
    std::cout << "Chair racing tests passed.\n";
}
