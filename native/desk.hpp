#pragma once
#include <array>
#include <algorithm>
#include "gamepad.hpp"

namespace office {

struct Desk {
    static constexpr int rows=3, columns=5, count=rows*columns, travel=6, rise=10;
    struct Mount {
        int feed=0, x=0, y=0, extension=0;
        constexpr bool operator==(const Mount &) const = default;
    };
    std::array<Mount,count> mounts{};
    int height=0;
    constexpr Desk() {
        for (int i=0;i<count;++i) mounts[i].feed=i;
    }
    constexpr bool operator==(const Desk &) const = default;
    bool valid() const {
        std::array<bool,count> used{};
        int extended=0;
        for (auto m:mounts) {
            if (m.feed<0 || m.feed>=count || used[m.feed] || m.x < -2 || m.x>2 ||
                m.y < -2 || m.y>2 || m.extension<0 || m.extension>travel) return false;
            used[m.feed]=true;
            extended+=m.extension>0;
        }
        return extended<=1 && height>=0 && height<=rise;
    }
    void adjust(int slot,int dx,int dy,int depth) {
        auto &m=mounts[slot];
        m.x=std::clamp(m.x+dx,-2,2);
        m.y=std::clamp(m.y+dy,-2,2);
        if (depth>0) for (auto &other:mounts) if (&other!=&m) other.extension=0;
        m.extension=std::clamp(m.extension+depth,0,travel);
    }
};

enum class DeskControl {
    Lower, Raise, Previous, Next, Reset, Done, Left, Right, Down, Up, Far, Near, Home, Read,
    None, Back, FocusLeft, FocusRight, FocusDown, FocusUp
};

struct DeskPad {
    int focus=Desk::count/2;

    void block() {
        blocked=true;
        resetRepeat();
    }

    void resetRepeat() {
        repeated=DeskControl::None;
    }

    bool changedOwner(const PadFrame &pad) {
        const bool changed=pad.cancelled || (owner>=0 && pad.id!=owner);
        owner=pad.id;
        if (changed) block();
        return changed;
    }

    bool ready(const PadFrame &pad) {
        if (pad.cancelled) return false;
        if (!pad.buttons && !pad.left.x && !pad.left.y && !pad.right.x && !pad.right.y) blocked=false;
        return !blocked && pad.id>=0;
    }

    bool navigate(const PadFrame &pad,float dt) {
        using enum DeskControl;
        const int x=int(pad.held(PadButton::Right))-int(pad.held(PadButton::Left));
        const int y=int(pad.held(PadButton::Down))-int(pad.held(PadButton::Up));
        if (!x && !y) return false;
        const auto direction=y ? (y>0 ? FocusDown : FocusUp) : (x>0 ? FocusRight : FocusLeft);
        if (repeat(direction,dt)!=None) {
            const int row=std::clamp(focus/Desk::columns+y,0,Desk::rows-1);
            const int column=std::clamp(focus%Desk::columns+(y ? 0 : x),0,Desk::columns-1);
            focus=row*Desk::columns+column;
        }
        return true;
    }

    DeskControl repeat(DeskControl control,float dt) {
        if (control==DeskControl::None || control!=repeated) {
            repeated=control;
            remaining=.30f;
            return control;
        }
        remaining-=std::min(dt,.05f);
        if (remaining>0) return DeskControl::None;
        remaining=.14f;
        return control;
    }

private:
    int owner=-1;
    bool blocked=true;
    DeskControl repeated=DeskControl::None;
    float remaining=0;
};

} // namespace office
