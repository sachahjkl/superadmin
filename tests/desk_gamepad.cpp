#include "desk.hpp"
#include <cassert>

namespace {
using namespace office;
using enum DeskControl;
using B=PadButton;

void grid() {
    DeskPad desk;
    const auto move=[&](B button) {
        return desk.navigate(PadFrame{.buttons=padBit(button)},.05f);
    };
    assert(desk.focus==7);
    for (int i=0;i<10;++i) assert(move(B::Right));
    assert(desk.focus==9);
    for (int i=0;i<10;++i) assert(move(B::Up));
    assert(desk.focus==4);
    for (int i=0;i<20;++i) assert(move(B::Left));
    assert(desk.focus==0);
    for (int i=0;i<10;++i) assert(move(B::Down));
    assert(desk.focus==10);
}

void navigation() {
    DeskPad desk;
    PadFrame diagonal{.buttons=padBit(B::Right)|padBit(B::Up)|padBit(B::South),
                      .presses=padBit(B::South)};
    assert(desk.navigate(diagonal,.05f));
    assert(desk.focus==2);
    diagonal.presses=0;
    assert(desk.navigate(diagonal,.05f));
    assert(desk.focus==2);
    const PadFrame south{.buttons=padBit(B::South),.presses=padBit(B::South)};
    assert(!desk.navigate(south,.05f));
}

void neutralGate() {
    DeskPad desk;
    const PadFrame neutral{.id=0};
    const PadFrame enter{.id=0,.buttons=padBit(PadButton::RightBumper)};
    const PadFrame adjust{.id=0,.right={1,0}};
    assert(!desk.changedOwner(enter));
    assert(!desk.ready(enter));
    assert(desk.ready(neutral));
    assert(desk.ready(adjust));

    desk.block();
    assert(!desk.ready(adjust));
    assert(desk.ready(neutral));
    const PadFrame lost{.cancelled=true};
    assert(desk.changedOwner(lost));
    assert(!desk.ready(lost));
    assert(!desk.ready(adjust));
    assert(!desk.changedOwner(neutral));
    assert(desk.ready(neutral));

    auto other=adjust;
    other.id=1;
    assert(desk.changedOwner(other));
    assert(!desk.ready(other));
    assert(desk.ready(PadFrame{.id=1}));
}

void repeat() {
    DeskPad desk;
    assert(desk.repeat(FocusRight,.05f)==FocusRight);
    assert(desk.repeat(FocusRight,5)==None);
    for (int i=0;i<4;++i) assert(desk.repeat(FocusRight,.05f)==None);
    assert(desk.repeat(FocusRight,.04f)==None);
    assert(desk.repeat(FocusRight,.02f)==FocusRight);
    assert(desk.repeat(FocusRight,.05f)==None);
    assert(desk.repeat(FocusRight,.05f)==None);
    assert(desk.repeat(FocusRight,.05f)==FocusRight);
    assert(desk.repeat(FocusLeft,.05f)==FocusLeft);
    assert(desk.repeat(None,.05f)==None);
    assert(desk.repeat(FocusLeft,.05f)==FocusLeft);
    assert(desk.repeat(Raise,.05f)==Raise);
    assert(desk.repeat(Raise,.05f)==None);
    desk.resetRepeat();
    assert(desk.repeat(Raise,.05f)==Raise);
    assert(desk.repeat(Lower,.05f)==Lower);
    assert(desk.repeat(Near,.05f)==Near);
    desk.block();
    assert(desk.repeat(Near,.05f)==Near);
}
}

int main() {
    grid();
    navigation();
    neutralGate();
    repeat();
}
