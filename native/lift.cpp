#include "game.hpp"

namespace office {
namespace {
using lift::Phase;

using lift::Deck;

int number(Deck deck,int staff,int count) {
    return deck==Deck::Research ? -1 : deck==Deck::Executive ? count : std::max(0,staff);
}

bool matches(const Level &level,const LiftStop &stop) {
    return level.floor==stop.number && level.projectID==stop.project;
}
}

void Game::slideLift() {
    const auto &doors=floor->level.liftDoors[int(car.deck)];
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
    freight.load.clear();
    retire(std::move(landing));
    car.open();
}

void Game::useLift(const Entity &button) {
    const Deck deck=lift::deckAt(button.bounds.pose.pos);
    const auto at=lift::sill(deck);
    const auto local=player.eye().pos-at;
    const auto &stops=state->landings;
    const LiftStop here{floor->level.projectID,floor->level.floor};
    if (car.phase==Phase::Moving) return;
    if (car.deck!=deck || car.phase==Phase::Closed) {
        if (car.aperture>0) {
            if (!freight.clearLanding(*floor,car.deck)) {
                notify("The lift is blocked at the other landing.",true);
                return;
            }
            car.aperture=0;
            slideLift();
        }
        car.deck=deck;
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
    const auto target=button.value==lift::Office ? Deck::Executive :
                      button.value==lift::Research ? Deck::Research : Deck::Staff;
    if (target!=Deck::Staff || (!count && deck!=Deck::Staff)) car.selected=here;
    else if (choice<0) {
        notify("Select an occupied floor.",true);
        return;
    }
    if (deck==target && here==car.selected) {
        car.open();
        return;
    }
    if (floor->physics.holding() || floor->pushing>=0 || !freight.board(*floor,deck)) {
        car.open();
        notify("Let go of the cart. Keep its load inside and the doors clear.",true);
        return;
    }
    ++ticket;
    preparing=false;
    returning.reset();
    car.close(number(deck,current,count),number(target,choice,count),target);
    audio.at(Sound::Slider,at+up,.73f);
    if (here==car.selected) return;
    liftSession=stops[choice].session;
    if (freight.load.empty()) for (auto it=cache.begin();it!=cache.end();++it) {
        if (!matches((*it)->level,car.selected) || !(*it)->station(liftSession)) continue;
        landing=std::move(*it);
        cache.erase(it);
        return;
    }
    preparing=true;
    builder.prepare({state,liftSession,true,floor->signature,ticket,freight.prepare(*floor,lift::sill(target)-at)});
}

void Game::tickLift(float dt) {
    if (car.phase==Phase::Closed) return;
    const V at=lift::sill(car.deck);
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
        const bool stale=remote && (!person || person->archived || person->root!=person->id ||
            person->floorIndex()!=car.selected.number || person->department()!=car.selected.project ||
            (!preparing && !landing));
        const bool departed=remote && std::ranges::any_of(freight.load.people,[&](int i) {
            if (i==floor->grumbo.index) return false;
            const auto *guest=state->find(floor->level.stations[i].id);
            return !guest || guest->archived;
        });
        if (stale || departed || !state->online || (car.phase==Phase::Loading && car.elapsed>20)) {
            cancelLift();
            notify("The destination is unavailable.",true);
        } else if (!lift::inside(local) || player.flying() || seated || floor->physics.holding() ||
                   floor->pushing>=0 || (car.phase==Phase::Closing && lift::threshold(local)) ||
                   !freight.secure(*floor,car.deck) ||
                   ((!remote || landing) && !freight.clearLanding(landing ? *landing : *floor,car.target))) {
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
    const V delta=lift::sill(car.target)-at;
    if (!freight.transfer(*floor,landing ? *landing : *floor,delta)) {
        cancelLift();
        notify("The lift load changed. Check the cart.",true);
        return;
    }
    if (!freight.load.empty()) {
        if (landing) builder.save(floor->save(),landing->save());
        else builder.save(floor->save());
        changed=false;
    }
    if (landing) {
        focus=std::exchange(liftSession,{});
        activate(std::move(landing),true);
        pendingLayout=true;
    }
    freight.load.clear();
    if (car.deck!=car.target) cup.stop();
    player.translate(delta);
    car.deck=car.target;
    car.open();
    chase={};
    hit={};
    aim={};
    touch.cancel();
    fingers={};
    lastTravel=clock;
    audio.at(Sound::Lift,lift::sill(car.deck)+up*2);
}

} // namespace office
