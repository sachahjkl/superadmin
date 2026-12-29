#include "../native/wheel.hpp"
#include <cassert>
#include <limits>

namespace {

using namespace office;

Vector2 direction(float position,int count,float travel=1) {
    const float angle=position*(2*PI)/count;
    return {std::sin(angle)*travel,-std::cos(angle)*travel};
}

void empty(Wheel &wheel) {
    const auto choice=wheel.finish();
    assert(choice.action==WheelAction::None && choice.prop.empty());
    assert(!wheel.open());
}

void tool(Wheel &wheel,int index) {
    const auto choice=wheel.finish();
    assert(choice.action==WheelAction::Equip && choice.tool==Tool(index) && choice.prop.empty());
    empty(wheel);
}

void everySector() {
    Wheel wheel;
    constexpr float shortSide=400;
    constexpr int tools=int(Tool::Count);
    for (int i=0;i<tools;++i) {
        wheel.begin(true);
        assert(wheel.open() && wheel.controller());
        wheel.point(direction(i,tools));
        tool(wheel,i);

        wheel.begin(false);
        assert(wheel.open() && !wheel.controller());
        wheel.move(direction(i,tools,120),shortSide);
        tool(wheel,i);
    }

    const auto props=propNames(), printer=printNames();
    assert(printer.size()==props.size()+2 && props.size()>12);
    for (size_t i=0;i<props.size();++i) {
        wheel.begin(true);
        wheel.page(1);
        const bool second=i>=12;
        if (second) wheel.page(1);
        wheel.point(direction(i-(second ? 12 : 0),second ? int(props.size())-12 : 12));
        const auto choice=wheel.finish();
        assert(choice.action==WheelAction::Place && choice.prop==props[i]);
        assert(std::find(printer.begin(),printer.end(),choice.prop)!=printer.end());
        empty(wheel);
    }

    constexpr WheelAction actions[] = {
        WheelAction::Equipment, WheelAction::Camera, WheelAction::Noclip, WheelAction::Executive,
        WheelAction::Attention, WheelAction::Back, WheelAction::Note, WheelAction::Help,
    };
    for (size_t i=0;i<std::size(actions);++i) {
        wheel.begin(false);
        wheel.page(-1);
        wheel.move(direction(i,std::size(actions),120),shortSide);
        const auto choice=wheel.finish();
        assert(choice.action==actions[i] && choice.prop.empty());
        empty(wheel);
    }
}

void boundaries() {
    Wheel wheel;
    constexpr int count=int(Tool::Count);
    for (int i=0;i<count;++i) {
        const int next=(i+1)%count;
        wheel.begin(true);
        wheel.point(direction(i+.49f,count));
        tool(wheel,i);
        wheel.begin(true);
        wheel.point(direction(i+.51f,count));
        tool(wheel,next);

        wheel.begin(true);
        wheel.point(direction(i,count));
        wheel.point(direction(i+.56f,count));
        tool(wheel,i);
        wheel.begin(true);
        wheel.point(direction(i,count));
        wheel.point(direction(i+.69f,count));
        tool(wheel,next);

        wheel.begin(true);
        wheel.point(direction(next,count));
        wheel.point(direction(i+.44f,count));
        tool(wheel,next);
        wheel.begin(true);
        wheel.point(direction(next,count));
        wheel.point(direction(i+.31f,count));
        tool(wheel,i);
    }

    wheel.begin(true);
    wheel.point({0,-.8f});
    wheel.point({.1f,0});
    empty(wheel);
    wheel.begin(true);
    wheel.point({.05f,.05f});
    empty(wheel);
}

void paging() {
    Wheel wheel;
    wheel.begin(true);
    wheel.point({0,-1});
    wheel.page(1);
    wheel.point({0,-1});
    empty(wheel);

    wheel.begin(true);
    wheel.point({0,-1});
    wheel.page(1);
    wheel.point({1,0});
    wheel.page(1);
    wheel.point({0,-1});
    empty(wheel);

    wheel.begin(true);
    wheel.point({0,-1});
    wheel.page(1);
    wheel.page(-1);
    wheel.point({.03f,0});
    wheel.point({0,-1});
    tool(wheel,0);

    wheel.begin(true);
    for (int i=0;i<4;++i) wheel.page(1);
    wheel.point({0,-1});
    wheel.page(0);
    tool(wheel,0);
    wheel.begin(true);
    for (int i=0;i<4;++i) wheel.page(-1);
    wheel.point({0,-1});
    tool(wheel,0);

    wheel.begin(false);
    wheel.move({0,-120},400);
    wheel.page(1);
    wheel.move({0,0},400);
    empty(wheel);
    wheel.begin(false);
    wheel.move({0,120},400);
    wheel.page(1);
    wheel.move({0,-18},400);
    wheel.move({0,-27},400);
    assert(wheel.finish().prop==propNames().front());
}

void rejectedMotion() {
    Wheel wheel;
    constexpr auto nan=std::numeric_limits<float>::quiet_NaN();
    constexpr auto inf=std::numeric_limits<float>::infinity();
    wheel.begin(true);
    wheel.point({nan,-1});
    wheel.move({0,-120},400);
    empty(wheel);
    wheel.begin(true);
    wheel.point({0,-1});
    wheel.point({inf,0});
    tool(wheel,0);

    wheel.begin(true);
    wheel.point({0,-1});
    wheel.page(1);
    wheel.point({nan,0});
    wheel.point({0,-1});
    empty(wheel);
    wheel.begin(false);
    wheel.point({0,-1});
    wheel.move({0,-120},0);
    wheel.move({0,-120},-400);
    wheel.move({0,-120},inf);
    wheel.move({0,-120},nan);
    wheel.move({0,nan},400);
    empty(wheel);
    wheel.begin(false);
    wheel.move({0,-20},400);
    wheel.move({0,-20},400);
    wheel.move({inf,0},400);
    tool(wheel,0);

    wheel.begin(false);
    wheel.move({0,-110},400);
    wheel.move({0,107},400);
    empty(wheel);
    wheel.begin(false);
    constexpr float maximum=std::numeric_limits<float>::max();
    wheel.move({0,-maximum},1);
    wheel.move({1,.38f},1);
    tool(wheel,int(Tool::Count)/4);
}

void cancellation() {
    Wheel wheel;
    empty(wheel);
    wheel.begin(false);
    empty(wheel);
    wheel.begin(true);
    empty(wheel);

    wheel.begin(true);
    wheel.point({0,-1});
    wheel.cancel();
    wheel.cancel();
    wheel.point({0,-1});
    wheel.move({0,-120},400);
    wheel.page(1);
    empty(wheel);

    wheel.begin(true);
    wheel.point({0,-1});
    wheel.page(1);
    wheel.begin(true);
    empty(wheel);
}

} // namespace

int main() {
    everySector();
    boundaries();
    paging();
    rejectedMotion();
    cancellation();
}
