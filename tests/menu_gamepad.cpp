#include "menus/gamepad.hpp"
#include <cassert>

namespace {

using namespace office;
using namespace office::menus;

constexpr Rectangle filter{0, 0, 90, 30};
constexpr Rectangle tab{100, 0, 90, 30};
constexpr Rectangle firstRow{0, 40, 190, 30};
constexpr Rectangle secondRow{0, 70, 190, 30};
constexpr Rectangle visit{200, 70, 100, 30};

PadFrame press(PadButton button) {
    return {.id = 0, .buttons = padBit(button), .presses = padBit(button)};
}

void checkFocus(const Rectangle *actual, Rectangle expected) {
    assert(actual && actual->x == expected.x && actual->y == expected.y && actual->width == expected.width);
}

struct Board {
    MenuPad pad;
    std::string_view execution = "run 7";

    void frame(PadFrame input, Rectangle expected, std::string_view activated = {}, float seconds = .05f) {
        assert(pad.begin(input, seconds) == MenuPad::Exit::None);
        assert(pad.control(filter, "filter", {}, PadControl::Button, true) == (activated == "filter"));
        assert(pad.control(tab, "tab", {}, PadControl::Button, true) == (activated == "tab"));
        assert(pad.control(firstRow, "row 1", {}, PadControl::Button, true) == (activated == "row 1"));
        assert(pad.control(secondRow, "row 2", {}, PadControl::Button, true) == (activated == "row 2"));
        assert(pad.control(visit, "Visit", execution, PadControl::Button, true) == (activated == "Visit"));
        const auto *selected = pad.finish();
        if (expected.width) checkFocus(selected, expected);
        else assert(!selected);
    }
};

void navigation() {
    Board board;
    const PadFrame neutral{.id = 0};
    const PadFrame select = press(PadButton::South);
    board.frame(neutral, {});
    board.frame(select, filter);
    board.frame(neutral, filter);
    board.frame(press(PadButton::Right), tab);
    board.frame(neutral, tab);

    // Neither a direction and South together nor a held South selects a new control.
    PadFrame both = press(PadButton::Down);
    both.buttons |= select.buttons;
    both.presses |= select.presses;
    board.frame(both, firstRow);
    board.frame(select, firstRow);
    board.frame(neutral, firstRow);
    board.frame(select, firstRow, "row 1");
    board.frame(select, firstRow);
    board.frame(neutral, firstRow);

    // One long frame cannot skip the initial repeat delay.
    const PadFrame down{.id = 0, .left = {0, 1}};
    board.frame(down, secondRow, {}, 5);
    board.frame(down, secondRow, {}, 5);
    board.frame(neutral, secondRow);
    board.frame(press(PadButton::Right), visit);
    board.frame(neutral, visit);
    board.execution = "run 8";
    board.frame(select, visit);
    board.frame(neutral, visit);
    board.frame(select, visit, "Visit");
}

void repeatAndExit() {
    Board board;
    const PadFrame neutral{.id = 0};
    const PadFrame down{.id = 0, .left = {.07f, .8f}};
    board.frame(press(PadButton::Start), {});
    board.frame(neutral, {});
    board.frame(press(PadButton::South), filter);
    board.frame(down, firstRow);
    for (int i = 0; i < 7; ++i) board.frame(down, firstRow);
    board.frame(down, secondRow);
    board.frame(press(PadButton::South), secondRow, "row 2");
    assert(board.pad.begin(press(PadButton::East), .02f) == MenuPad::Exit::Back);
    assert(board.pad.begin(press(PadButton::Start), .02f) == MenuPad::Exit::Close);
    board.frame({.id = -1, .buttons = padBit(PadButton::South), .cancelled = true}, {});
    board.frame(press(PadButton::South), {});
    board.frame(neutral, {});
    board.frame(press(PadButton::South), filter);

    auto other = press(PadButton::South);
    other.id = 1;
    board.frame(other, {});
    board.frame({.id = 1}, {});
    board.frame(other, filter);
}

void changedRequest() {
    MenuPad nav;
    const Rectangle allow{0, 0, 100, 30};
    const Rectangle reject{110, 0, 90, 30};
    const PadFrame neutral{.id = 0};
    nav.begin(neutral, .02f);
    assert(!nav.control(allow, "Allow once", "request 1", PadControl::Button, true));
    assert(!nav.finish());

    nav.begin(press(PadButton::South), .02f);
    assert(!nav.control(allow, "Allow once", "request 1", PadControl::Button, true));
    checkFocus(nav.finish(), allow);
    nav.begin(neutral, .02f);
    nav.control(allow, "Allow once", "request 1", PadControl::Button, true);
    nav.finish();

    nav.begin(press(PadButton::South), .02f);
    assert(!nav.control(reject, "Reject", "request 2", PadControl::Button, true));
    assert(!nav.control(allow, "Allow once", "request 2", PadControl::Button, true));
    checkFocus(nav.finish(), allow);
    nav.begin(neutral, .02f);
    nav.control(allow, "Allow once", "request 2", PadControl::Button, true);
    nav.finish();
    nav.begin(press(PadButton::South), .02f);
    assert(nav.control(allow, "Allow once", "request 2", PadControl::Button, true));
    assert(!nav.control(allow, "Allow once", "request 2", PadControl::Button, true));

    nav.forget();
    nav.begin(press(PadButton::South), .02f);
    assert(!nav.control(allow, "Confirm stop", "run 7", PadControl::Button, true));
    checkFocus(nav.finish(), allow);
}

void scrollingAndSliders() {
    MenuPad nav;
    constexpr Rectangle text{0, 40, 180, 130};
    constexpr Rectangle slider{190, 0, 110, 30};
    auto draw = [&] {
        assert(!nav.control(filter, "Tab", {}, PadControl::Button, true));
        assert(!nav.control(slider, "Volume", {}, PadControl::Slider, false));
        assert(!nav.control(text, "Conversation", {}, PadControl::Scroll, false));
        return nav.finish();
    };
    const PadFrame neutral{.id = 0};
    nav.begin(neutral, .05f);
    draw();
    nav.begin(press(PadButton::Down), .05f);
    checkFocus(draw(), filter);
    const PadFrame scroll{.id = 0, .right = {0, 1}};
    nav.begin(scroll, .05f);
    assert(nav.scroll("Conversation", 4) == 0);
    draw();
    nav.begin(scroll, .05f);
    assert(nav.scroll("Conversation", 4) == 1);
    assert(nav.scroll("Other", 4) == 0);
    draw();
    nav.begin(press(PadButton::LeftBumper), .05f);
    assert(nav.scroll("Conversation", 4) == -4);
    draw();
    nav.begin(press(PadButton::Right), .05f);
    checkFocus(draw(), slider);
    nav.begin(press(PadButton::RightBumper), .05f);
    assert(nav.adjustment("Volume") == 1);
    assert(nav.scroll("Conversation", 4) == 0);
    draw();
    nav.begin({.id = 0, .buttons = padBit(PadButton::RightBumper)}, .05f);
    assert(nav.adjustment("Volume") == 0);
    draw();
    nav.begin(press(PadButton::South), .05f);
    checkFocus(draw(), slider);
}

} // namespace

int main() {
    navigation();
    repeatAndExit();
    changedRequest();
    scrollingAndSliders();
}
