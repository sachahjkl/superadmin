#pragma once
#include "scene.hpp"

namespace office {

enum class Sound {
    Step, Carpet, Jump, Land, Hit, Punch, Gun, Casing, Shatter, Thud,
    Equip, Grab, Drop, WinchRelease, Portal, Page, Click, Success, Error, Request, Lift,
    Mug, Coffee, Flush, Water, Dryer, Switch, Vending, Bell, Bin, Copier, Stamp,
    Door, Key, Printer, Alarm, WinchPush, DoorFit, DoorUnfit, Chuckle, Mop, Cups,
    ShortCircuit, Defibrillator, Slosh, Spill, Slap, Gulp, Pump, Charge, Impulse, Count
};
struct Ambience {
    float office = 0, outside = 0, washroom = 0, busy = 0;
    bool radio = false, grab = false, alarm = false;
    V radioPosition{};
    float motor = 0;
};
class Audio {
public:
    explicit Audio(bool enabled);
    ~Audio();
    void update(Pose listener, Ambience ambience, float dt);
    void sound(Sound sound, float volume = 1);
    void at(Sound sound, V pos, float volume = 1);
    void volume(float gain);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace office
