#include "game.hpp"

namespace office {
namespace {
using lift::Phase;

bool obstructed(const Floor &floor,bool executive) {
    return floor.physics.occupied(lift::sill(executive)+V{0,1.2f,1.02f},{1.17f,1.2f,1.33f});
}

bool matches(const Level &level,const LiftStop &stop) {
    return level.floor==stop.number && level.projectID==stop.project;
}
}

void Game::slideLift() {
    const auto &doors=floor->level.liftDoors[car.executive];
    for (int side:{0,1}) {
        const int i=doors[side];
        const Pose home=floor->objects[i].home;
        floor->physics.moveObject(i,home.at({(side ? 1 : -1)*car.offset(),0,0}));
    }
}

void Game::cancelLift() {
    if (!car.busy()) return;
    ++ticket;
    preparing=false;
    pendingLayout=true;
    liftSession.clear();
    retire(std::move(landing));
    car.open();
}

void Game::useLift(const Entity &button) {
    const bool office=button.bounds.pose.pos.z>26;
    const auto at=lift::sill(office);
    const auto local=player.eye().pos-at;
    const auto &stops=state->landings;
    const LiftStop here{floor->level.projectID,floor->level.floor};
    if (car.phase==Phase::Moving) return;
    if (car.executive!=office || car.phase==Phase::Closed) {
        if (car.aperture>0) {
            if (obstructed(*floor,car.executive)) {
                notify("The lift is blocked at the other landing.",true);
                return;
            }
            car.aperture=0;
            slideLift();
        }
        car.executive=office;
        car.selected=here;
        car.open();
    }
    if (button.value==lift::Call || button.value==lift::Open) {
        cancelLift();
        car.open();
        audio.at(Sound::Lift,at+up*2,.68f);
        return;
    }
    if (car.busy()) return;
    if (!lift::inside(local) || lift::threshold(local) || player.flying() || seated) {
        notify("Walk fully into the lift first.");
        return;
    }
    if (!state->online || arriving || !awaitingVisit.empty()) {
        notify("The lift is unavailable.",true);
        return;
    }
    const int count=int(stops.size());
    const int current=lift::index(stops,here);
    int choice=lift::index(stops,car.selected);
    if (button.value==lift::Previous || button.value==lift::Next) {
        if (!count) return;
        const int delta=button.value==lift::Next ? 1 : -1;
        choice=choice<0 ? 0 : (choice+count+delta)%count;
        car.selected=stops[choice].stop;
        audio.sound(Sound::Click);
        return;
    }
    const bool toOffice=button.value==lift::Office;
    if (toOffice || (!count && office)) car.selected=here;
    else if (choice<0) {
        notify("Select an occupied floor.",true);
        return;
    }
    if (office==toOffice && here==car.selected) {
        car.open();
        return;
    }
    if (floor->physics.holding() || obstructed(*floor,office)) {
        car.open();
        notify("Clear the cabin and doorway first.",true);
        return;
    }
    ++ticket;
    preparing=false;
    returning.reset();
    car.close(office ? count : current,toOffice ? count : choice,toOffice);
    audio.at(Sound::Slider,at+up,.73f);
    if (here==car.selected) return;
    liftSession=stops[choice].session;
    for (auto it=cache.begin();it!=cache.end();++it) {
        if (!matches((*it)->level,car.selected) || !(*it)->station(liftSession)) continue;
        landing=std::move(*it);
        cache.erase(it);
        return;
    }
    preparing=true;
    builder.prepare({state,liftSession,true,floor->signature,ticket});
}

void Game::tickLift(float dt) {
    if (car.phase==Phase::Closed) return;
    const V at=lift::sill(car.executive);
    const V local=player.eye().pos-at;
    if (car.phase==Phase::Open) {
        if (lift::inside(local) || lift::threshold(local) ||
            floor->physics.occupied(at+V{0,1.15f,0},{.75f,1.15f,.23f})) car.elapsed=0;
        else if (car.elapsed>6) {
            if (car.aperture==1) audio.at(Sound::Slider,at+up,.73f);
            car.aperture=std::max(0.f,car.aperture-dt*1.15f);
            slideLift();
            if (!car.aperture) car.phase=Phase::Closed;
            return;
        }
        if (car.aperture<1) car.open();
    }
    if (car.busy()) {
        const bool remote=!liftSession.empty();
        const auto *person=remote ? state->find(liftSession) : nullptr;
        const bool stale=remote && (!person || person->archived || person->slot<0 ||
            person->slot/6!=car.selected.number || person->root!=person->id ||
            (person->projectID.empty() ? (person->directory.empty() ? "/" : person->directory) :
                person->projectID)!=car.selected.project || (!preparing && !landing));
        if (stale || !state->online || (car.phase==Phase::Loading && car.elapsed>20)) {
            cancelLift();
            notify("The destination is unavailable.",true);
        } else if (!lift::inside(local) || player.flying() || seated || floor->physics.holding() ||
                   (car.phase==Phase::Closing && lift::threshold(local)) || obstructed(*floor,car.executive) ||
                   ((!remote || landing) && obstructed(landing ? *landing : *floor,car.toOffice))) {
            cancelLift();
            notify("Lift blocked. Doors reopening.",true);
        }
    }
    if (car.phase==Phase::Opening && car.elapsed==0 && car.aperture<1)
        audio.at(Sound::Slider,at+up,.73f);
    const float before=car.aperture;
    car.step(dt,liftSession.empty() || landing!=nullptr);
    if (before!=car.aperture) slideLift();
    if (car.fraction()<1) return;

    // Both cabins have identical colliders. Change the reference frame at zero speed.
    if (landing) {
        focus=std::exchange(liftSession,{});
        activate(std::move(landing),true);
        pendingLayout=true;
    }
    if (car.executive!=car.toOffice) cup.stop();
    player.translate(lift::sill(car.toOffice)-at);
    car.executive=car.toOffice;
    car.open();
    chase={};
    hit={};
    aim={};
    touch.cancel();
    fingers={};
    lastTravel=clock;
    audio.at(Sound::Lift,lift::sill(car.executive)+up*2);
}

} // namespace office
