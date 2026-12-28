#pragma once
#include "building.hpp"
#include "effects.hpp"
#include "audio.hpp"

namespace office {

// A blocked chair stays pending after the employee recovers.
bool recoverEmployee(Floor &floor,int index,V eye,int seatIndex);

// Only the active floor gets a tick. The game steps physics after posing the employees.
void updateStaff(Floor &floor,const Snapshot &state,Pose eye,double time,float dt,int heldPerson,
                 Effects &effects,Audio &audio,int seatIndex=-1);

} // namespace office
