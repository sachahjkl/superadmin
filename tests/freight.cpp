#include "cart.hpp"
#include "freight.hpp"

#include <cassert>
#include <cstdio>

namespace {
using namespace office;
using namespace office::lift;

constexpr Deck start = Deck::Staff, end = Deck::Executive;
const V delta = sill(end)-sill(start);
const V centre = sill(start)+V{0,0,1.26f};
constexpr float mat = cart::deck-cart::floor;
constexpr float boxHeight = .344f;
constexpr char rider[] = "visitor/12:employee";

void same(Pose actual, Pose before, V shift = {}) {
    assert(Vector3Distance(actual.pos,before.pos+shift)<.00003f);
    assert(Vector3Distance(rotate(actual.rot,front),rotate(before.rot,front))<.00003f);
    assert(Vector3Distance(rotate(actual.rot,up),rotate(before.rot,up))<.00003f);
}

void settle(Floor &floor) {
    for (int i=0; i<180; ++i) floor.physics.step(1.f/120);
}

int add(Floor &floor, string_view model, Pose pose) {
    auto entity = makeFurniture(model,"item/"+std::to_string(floor.objects.size()),pose);
    assert(entity.mass>0);
    floor.objects.emplace_back().home = pose;
    return floor.level.add(std::move(entity));
}

void station(Floor &floor, string id) {
    Person person;
    person.id=id;
    const int i=int(floor.staff.size());
    floor.stationIndex.emplace(id,i);
    floor.level.stations.push_back({id,{centre+V{float(i),0,5}},-1,{}});
    auto &employee=floor.staff.emplace_back();
    employee.sizes=makeStaff(person).sizes;
    employee.bones=animate(person,floor.level.stations.back().seat,0,1,0,0);
}

void build(Floor &floor) {
    for (Deck deck : {start,end})
        floor.level.solids.push_back({{sill(deck)+V{0,-.1f,1}}, {12,.2f,16}});
    floor.physics.reset(floor.level);
    for (size_t i=0; i<floor.staff.size(); ++i)
        floor.physics.staff(int(i),floor.staff[i].bones,floor.staff[i].sizes);
}

void cartOnly() {
    Floor floor;
    const Pose home{centre-up*cart::floor,ry(.31f)};
    add(floor,cart::name,home);
    build(floor);
    Freight freight;
    assert(freight.board(floor,start) && freight.load.objects==vector<int>{0});
    assert(freight.secure(floor,start) && freight.clearLanding(floor,end));
    floor.physics.moveObject(0,{home.pos,rz(PI*.5f)});
    assert(!freight.secure(floor,start));
    assert(!freight.board(floor,start) && freight.load.empty());
    floor.physics.moveObject(0,{home.pos+V{0,0,-.59f}});
    assert(!freight.board(floor,start));
    floor.physics.moveObject(0,{home.pos+delta});
    assert(!freight.clearLanding(floor,end));
    assert(freight.board(floor,start) && freight.load.empty());
    floor.physics.moveObject(0,home);
    assert(!freight.secure(floor,start));
    assert(freight.board(floor,start));
    assert(freight.transfer(floor,floor,delta));
    same(floor.physics.object(0),home,delta);
}

void airborne() {
    Floor floor;
    add(floor,cart::name,{centre-up*cart::floor});
    const Pose resting{centre+up*(mat+.5f*boxHeight)};
    add(floor,"Cardboard box",resting);
    build(floor);
    Freight freight;
    assert(freight.board(floor,start));
    floor.physics.push({HitKind::Object,1,Chest,resting.pos},up);
    assert(!freight.secure(floor,start));
    floor.physics.moveObject(1,{resting.pos+up*.07f});
    assert(!freight.board(floor,start));
    floor.physics.moveObject(1,{centre+V{.8f,2.6f,0}});
    assert(!freight.board(floor,start) && !freight.clearLanding(floor,start));
    floor.physics.moveObject(1,resting);
    assert(freight.board(floor,start));
    floor.physics.removeObject(1);
    assert(!freight.transfer(floor,floor,delta));
    same(floor.physics.object(0),{centre-up*cart::floor});
}

void reserve(Floor &floor, const Delivery &delivery) {
    add(floor,"Traffic cone",{centre+delta+V{4,.3f,0}});
    floor.incoming=int(floor.objects.size());
    for (const auto &item:delivery.cargo) {
        assert(item.key.empty() && item.target.empty() && !item.removed);
        add(floor,item.prop,item.pose);
    }
    for (const auto &id:delivery.guests) station(floor,id);
    build(floor);
}

void stack() {
    Floor floor;
    const Pose base{centre-up*cart::floor};
    add(floor,cart::name,base);
    for (int i=0; i<3; ++i)
        add(floor,"Cardboard box",{centre+up*(mat+(i+.5f)*boxHeight),ry(.1f*i)});
    add(floor,"Cardboard box",{centre+V{3,1,0}});
    build(floor);
    settle(floor);
    Freight freight;
    assert(freight.board(floor,start));
    const vector<int> expected{0,1,2,3};
    assert(freight.load.objects==expected);
    const Pose top=floor.physics.object(3), spare=floor.physics.object(4);
    floor.physics.moveObject(3,spare);
    floor.physics.moveObject(4,top);
    assert(!freight.secure(floor,start) && freight.load.objects==expected);
    floor.physics.moveObject(4,spare);
    assert(!freight.secure(floor,start));
    floor.physics.moveObject(3,top);
    assert(freight.secure(floor,start));
    floor.physics.moveObject(4,{centre+V{.83f,boxHeight*.5f,0}});
    assert(!freight.secure(floor,start) && !freight.board(floor,start));
    floor.physics.moveObject(4,{top.pos+up*(boxHeight+.05f)});
    assert(!freight.board(floor,start));
    floor.physics.moveObject(4,{centre+V{0,2.4f,0}});
    assert(!freight.board(floor,start));
    floor.physics.moveObject(4,spare);
    assert(freight.board(floor,start));
    vector<Pose> poses;
    for (int i:expected) poses.push_back(floor.physics.object(i));
    assert(freight.transfer(floor,floor,delta));
    for (int i:expected) {
        same(floor.physics.object(i),poses[i],delta);
        assert(floor.objects[i].changed);
    }
    assert(freight.secure(floor,end));
    // Two departments can use the same cabin coordinates in separate physics worlds.
    Floor next;
    reserve(next,freight.prepare(floor,{}));
    assert(freight.clearLanding(next,end));
    assert(freight.transfer(floor,next,{}));
    for (int i:expected) {
        assert(!floor.physics.present(i));
        same(next.physics.object(i+1),poses[i],delta);
    }
    assert(freight.board(next,end) && freight.load.objects.size()==expected.size());
}

void furniture() {
    Floor from;
    add(from,cart::name,{centre-up*cart::floor});
    add(from,"suite:chair:2",{centre+up*(mat+.535f),ry(.17f)});
    build(from);
    settle(from);
    Freight freight;
    assert(freight.board(from,start) && freight.load.objects.size()==2);
    const auto request=freight.prepare(from,delta);
    assert(request.cargo.size()==2 && request.guests.empty());
    assert(request.cargo[1].prop=="suite:chair:2");
    for (int i:{0,1}) same(request.cargo[i].pose,from.physics.object(i),delta);
    {
        Floor cancelled;
        reserve(cancelled,request);
        assert(freight.clearLanding(cancelled,end));
        cancelled.physics.moveObject(0,{centre+delta+V{.87f,.3f,0}});
        assert(!freight.clearLanding(cancelled,end));
        freight.load.clear();
        assert(freight.prepare(from,delta).cargo.empty());
    }
    assert(from.physics.present(0) && from.physics.present(1));
    assert(!from.objects[0].changed && !from.objects[1].changed);
    assert(freight.board(from,start));
    {
        Floor missing;
        reserve(missing,request);
        missing.physics.removeObject(2);
        assert(!freight.transfer(from,missing,delta));
        assert(from.physics.present(0) && !from.objects[0].changed);
    }
    Floor to;
    reserve(to,request);
    std::swap(to.level.objects[1].model,to.level.objects[2].model);
    assert(!freight.transfer(from,to,delta));
    std::swap(to.level.objects[1].model,to.level.objects[2].model);
    assert(freight.clearLanding(to,end));
    from.objects[1].switched=true;
    from.objects[1].fill=.013f;
    from.physics.translateObject(1,{.01f,0,0});
    assert(freight.secure(from,start));
    const Pose cartPose=from.physics.object(0), chairPose=from.physics.object(1);
    assert(freight.transfer(from,to,delta));
    assert(to.incoming==-1 && !freight.clearLanding(to,end));
    same(to.physics.object(1),cartPose,delta);
    same(to.physics.object(2),chairPose,delta);
    assert(to.objects[2].switched && to.objects[2].fill==.013f);
    for (int i:{0,1}) {
        assert(!from.physics.present(i) && from.objects[i].changed);
        assert(to.objects[i+1].changed);
    }
}

void lieDown(Floor &from) {
    const auto &body=from.staff[0];
    Person person;
    person.id=rider;
    auto pose=animate(person,{centre+up*mat},0,1,0,0);
    from.physics.staff(0,pose,body.sizes);
    Freight freight;
    assert(!freight.board(from,start));
    const Q lying=rx(-PI*.5f);
    const V hips=pose[Hips].pos;
    for (auto &part:pose)
        part={centre+V{0,mat+.37f,-.1f}+rotate(lying,part.pos-hips),compose(lying,part.rot)};
    from.physics.staff(0,pose,body.sizes);
    from.physics.topple(0,Hips,{});
    settle(from);
    assert(from.physics.onCart(0));
}

void wrongPassenger() {
    Floor floor;
    const V outside{1.7f,0,0};
    add(floor,cart::name,{centre-up*cart::floor});
    add(floor,cart::name,{centre+outside-up*cart::floor});
    station(floor,rider);
    station(floor,"replacement");
    build(floor);
    lieDown(floor);
    Freight freight;
    assert(freight.board(floor,start));
    auto bones=floor.physics.pose(0);
    floor.physics.translatePerson(0,outside);
    assert(floor.physics.onCart(0));
    floor.physics.staff(1,bones,floor.staff[1].sizes);
    floor.physics.topple(1,Hips,{});
    assert(floor.physics.onCart(1));
    assert(!freight.secure(floor,start) && freight.load.people==vector<int>{0});
    assert(freight.board(floor,start) && freight.load.people==vector<int>{1});
    // Only the outside rider's forearm reaches into the cabin.
    assert(floor.physics.recover(0));
    for (auto &part:bones) part.pos+=outside;
    bones[LForearm].pos=centre+V{1.12f,.53f,0};
    floor.physics.staff(0,bones,floor.staff[0].sizes);
    floor.physics.topple(0,Hips,{});
    assert(floor.physics.onCart(0));
    assert(!freight.secure(floor,start) && !freight.board(floor,start));
}

void passenger(bool remote) {
    Floor from;
    add(from,cart::name,{centre-up*cart::floor});
    station(from,rider);
    build(from);
    lieDown(from);
    Freight freight;
    assert(freight.board(from,start) && freight.load.people==vector<int>{0});
    auto &body=from.staff[0];
    body.down=1.36f;
    body.flinch=.45f;
    const auto before=from.physics.pose(0);
    body.damage.hit(Chest,before,before[Chest].pos,up);
    body.damage.update(.12f);
    const auto request=freight.prepare(from,delta);
    assert(request.guests==vector<string>{rider} && request.cargo.size()==1);
    Floor destination;
    Floor &to=remote ? destination : from;
    const int j=remote ? 1 : 0;
    if (remote) {
        station(to,"resident");
        reserve(to,request);
        assert(freight.clearLanding(to,end));
        to.physics.staff(0,animate(Person{},{centre+delta},0,1,0,0),to.staff[0].sizes);
        assert(!freight.clearLanding(to,end));
        to.physics.staff(0,to.staff[0].bones,to.staff[0].sizes);
        assert(freight.clearLanding(to,end));
        to.stationIndex[rider]=0;
        assert(!freight.transfer(from,to,delta));
        to.stationIndex.erase(rider);
        assert(!freight.transfer(from,to,delta));
        assert(from.physics.present(0) && !from.objects[0].changed);
        to.stationIndex.emplace(rider,j);
        const V head=to.staff[j].sizes[Head];
        to.staff[j].sizes[Head]={};
        assert(!freight.transfer(from,to,delta) && from.physics.present(0));
        to.staff[j].sizes[Head]=head;
    }
    const Pose trolley=from.physics.object(0);
    assert(freight.secure(from,start) && freight.transfer(from,to,delta));
    same(to.physics.object(remote ? 1 : 0),trolley,delta);
    assert(to.level.stations[j].id==rider && to.physics.fallen(j) && to.physics.onCart(j));
    if (remote) assert(!to.physics.fallen(0) && !to.staff[0].damage.active());
    const auto &after=to.staff[j];
    assert(after.down==1.36f && after.flinch==.45f && after.damage.active());
    assert(after.damage.openings().front().bone==Chest && after.damage.openings().front().age==.12f);
    if (remote) assert(after.initialized && after.wasFallen);
    const auto solved=to.physics.pose(j);
    static_assert(BoneCount==11);
    for (int i=0; i<BoneCount; ++i) {
        same(solved[i],before[i],delta);
        same(after.bones[i],before[i],delta);
    }
    settle(to);
    assert(to.physics.onCart(j) && freight.board(to,end));
    assert(freight.load.people==vector<int>{j});
}
} // namespace

int main() {
    cartOnly();
    airborne();
    stack();
    furniture();
    wrongPassenger();
    passenger(false);
    passenger(true);
    std::puts("Freight tests passed.");
}
