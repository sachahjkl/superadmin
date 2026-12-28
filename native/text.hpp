#pragma once
#include "icons.hpp"

namespace office {

struct Type {
    Font regular{}, bold{}, mono{};
    Icons icons;
};
inline float width(Font font, const string &s, float size, float spacing = 0) {
    return MeasureTextEx(font,s.c_str(),size,spacing).x;
}
inline void write(Font font, const string &s, float x, float y, float size, Color tint, float spacing = 0) {
    DrawTextEx(font,s.c_str(),{std::round(x),std::round(y)},size,spacing,tint);
}
inline Color ink(Duty d) {
    switch (d) {
        case Duty::Question: case Duty::Permission: return rgb(0xffbf55);
        case Duty::Testing: return rgb(0x70d7f0);
        case Duty::Working: return rgb(0x8be4b4);
        case Duty::Retrying: return rgb(0xff9d64);
        case Duty::Failed: return rgb(0xff7564);
        case Duty::Interrupted: return rgb(0xe697a4);
        default: return rgb(0xb3c6d6);
    }
}

} // namespace office
