#include "../native/visibility.hpp"
#include <cassert>
#include <cstdio>

using namespace office;

namespace {
void movement() {
    VisibilityIndex index;
    index.build();
    index.query([](V,float) { return true; },[](int) { assert(false); });
    struct Sphere { V p; float radius; };
    vector<Sphere> items;
    for (int i=0;i<4099;++i) {
        V p{float(i%67-33)*2.5f,float(i%9-2),float(i/67-30)*3.f};
        const float radius=i%109==0 ? 48.f : float(1+i%15)*.15f;
        items.push_back({p,radius});
        index.add(p,radius,i);
    }
    index.build();
    for (int frame=0;frame<100;++frame) {
        const Pose eye{{float(frame%4-2)*40,1.7f,float(frame%7-3)*20},
                       compose(ry(frame*1.17f),rx(std::sin(frame*.43f)))};
        const View view(eye,frame%2 ? 110.f : 39.f,frame%3 ? 3.8f : .45f);
        const V half=view.movingExtent(2.25f);
        const float limit=frame%2 ? 36.f : farPlane;
        auto accept=[&](V p,float r) {
            return view.sees(p,r,limit) || (frame%3==0 && view.casts(p,r));
        };
        vector<int> visited(items.size());
        index.query(accept,[&](int i) {
            ++visited.at(i);
            assert(visited[i]==1);
        });
        for (size_t i=0;i<items.size();++i) {
            const auto [p,r]=items[i];
            if (accept(p,r)) assert(visited[i]);
            const V d=p-eye.pos;
            if (r<=2.25f && (view.sees(p,r,objectRange) || view.sees(p,2.4f,11) ||
                             view.casts(p,r) || Vector3Length(d)<=staffRange))
                assert(std::abs(d.x)<=half.x && std::abs(d.y)<=half.y && std::abs(d.z)<=half.z);
        }
    }
}

void edge() {
    const View view({},90,4);
    const Pose sign{{134,0,-34}};
    assert(view.reads(sign,{1,.15f},36));
    assert(!view.reads(sign.at({},ry(PI)),{1,.15f},36));
    const V extent=view.movingExtent(.5f);
    assert(extent.x>sign.pos.x);
    VisibilityIndex index;
    for (int i=0;i<64;++i) index.add({134+float(i),0,-34},1,i);
    index.build();
    bool found=false;
    index.query([&](V p,float r) { return view.sees(p,r,36); },
                [&](int i) { if (i==0) found=true; });
    assert(found);
}

void corridor(int count) {
    VisibilityIndex index;
    for (int i=0;i<count;++i) index.add({0,1,float(i-count/2)},.5f,i);
    index.build();
    View view({{0,1,0}},69.f,1.7f);
    int nodes=0,candidates=0;
    bool shadow=false;
    index.query([&](V p,float r) {
        ++nodes;
        return view.sees(p,r,36) || view.casts(p,r);
    },[&](int i) {
        ++candidates;
        if (i==count/2+26) shadow=true;
    });
    assert(shadow && nodes<80 && candidates<=80);
    std::printf("%d entries: %d nodes, %d candidates\n",count,nodes,candidates);
}

void walk() {
    ScreenSlots slots;
    std::array<int,ScreenSlots::capacity> contents{};
    for (int floor=1;floor<=3;++floor) {
        slots.panels.fill(-1);
        for (int step=0;step<500;++step) {
            const int start=step*19;
            const int count=step%7==0 ? 200 : step%59;
            for (int i=count-1;i>=0;--i) slots.consider(start+i,float(i/2));
            slots.select([&](int slot) { contents.at(slot)=floor*100000+slots.panels.at(slot); });
            assert(slots.visible==std::min(count,ScreenSlots::capacity));
            for (int i=0;i<slots.visible;++i) {
                const int slot=slots.order.at(i);
                assert((i<ScreenSlots::detailed)==(slot<ScreenSlots::detailed));
                assert(contents.at(slot)==floor*100000+start+i);
            }
            for (int i=0;i<count;++i) slots.consider(start+i,float(i/2));
            slots.select([](int) { assert(false); });
        }
    }
}
}

int main() {
    movement();
    edge();
    corridor(1024);
    corridor(65536);
    walk();
}
