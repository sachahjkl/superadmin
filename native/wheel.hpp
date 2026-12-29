#pragma once

#include "text.hpp"

namespace office {

enum class WheelAction { None, Equip, Place, Equipment, Camera, Noclip, Executive, Attention, Back, Note, Help };
struct WheelChoice {
    WheelAction action = WheelAction::None;
    Tool tool = Tool::Hands;
    string prop;
};

class Wheel {
public:
    void begin(bool gamepad);
    bool open() const { return visible; }
    bool controller() const { return pad; }
    void point(Vector2 stick);
    void move(Vector2 delta, float shortSide);
    void page(int direction);
    void cancel();
    WheelChoice finish();
    void draw(const Type &type, Tool current, bool executive) const;
private:
    int slots() const;
    int propStart() const;
    void aim(Vector2 direction);

    bool visible = false, pad = false, awaitCentre = false;
    int group = 0, selected = -1;
    Vector2 pointer{};
    vector<string> props = propNames();
};

} // namespace office
