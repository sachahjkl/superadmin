#include "device.hpp"
#include <cassert>

using office::TouchPoint;
using office::device::detail::MouseInput;

int main() {
    MouseInput input;
    input.move(8, -5);
    input.move(-1, 2);
    input.scroll(.5f);
    input.scroll(1);
    input.buttons(input.primary, true);
    input.buttons(input.primary, true);
    input.beginFrame();
    assert(input.frame.delta.x == 7 && input.frame.delta.y == -3 && input.frame.wheel == 1.5f);
    assert(input.frame.pressed && input.frame.left && !input.frame.right);
    input.beginFrame();
    assert(input.frame.left && !input.frame.pressed && !input.frame.released);
    assert(!input.frame.delta.x && !input.frame.delta.y && !input.frame.wheel);

    input.buttons(input.primary | input.secondary | input.tertiary | input.side, true);
    input.buttons(input.secondary, false);
    input.beginFrame();
    assert(input.frame.right && input.frame.alternate && input.frame.middle && input.frame.back);
    assert(!input.frame.left && !input.frame.pressed && input.frame.released);
    input.beginFrame();
    assert(input.frame.right && !input.frame.alternate && !input.frame.middle && !input.frame.back);

    // A complete click can arrive between two frames.
    input.buttons(0, false);
    input.buttons(input.primary, true);
    input.buttons(0, false);
    input.buttons(0, false);
    input.beginFrame();
    assert(input.frame.pressed && input.frame.released && !input.frame.left && !input.frame.right);

    // A focus change invalidates both the queued press and its eventual release.
    input.buttons(input.primary, true);
    input.move(1, 2);
    input = {};
    input.buttons(0, false);
    input.beginFrame();
    assert(!input.frame.left && !input.frame.pressed && !input.frame.released && !input.frame.delta.x);

    const TouchPoint start[] = {{4, {10, 20}}}, end[] = {{4, {15, 17}}};
    const TouchPoint pair[] = {{4, {10, 20}}, {5, {30, 40}}};
    input.look(start);
    input.look(end);
    assert(!input.frame.delta.x && !input.frame.delta.y);
    input.look({});
    input.look(start);
    input.look(end);
    assert(input.frame.delta.x == 5 && input.frame.delta.y == -3);
    assert(!input.frame.pressed && !input.frame.left && !input.frame.released);
    input.beginFrame();
    input.look(pair);
    input.look(start);
    input.look(end);
    assert(!input.frame.delta.x && !input.frame.delta.y && !input.frame.pressed);

    office::device::detail::TouchQueue queue;
    assert(queue.push(start,false));
    assert(queue.push(start,true));
    assert(queue.push(end,true));
    assert(queue.push(pair,false));
    assert(queue.push({},false));
    queue.beginFrame();
    assert(queue.points().size()==1 && queue.points()[0].position.x==10);
    queue.beginFrame();
    assert(queue.points().size()==1 && queue.points()[0].position.x==15);
    queue.beginFrame();
    assert(queue.points().size()==2);
    queue.beginFrame();
    assert(queue.points().empty());
    for (int i=0;i<32;++i) assert(queue.push(start,false));
    assert(!queue.push({},false));
    queue.clear();
    queue.beginFrame();
    assert(queue.points().empty());
}
