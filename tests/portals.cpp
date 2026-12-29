#include "portals.hpp"
#include "research.hpp"
#include "cart.hpp"

#include <cassert>
#include <iostream>

namespace {
using namespace office;
using namespace office::research;
constexpr float tick = 1.f/120;
constexpr V boxSize{.4f,.4f,.4f};

Entity block(V centre, V size = boxSize, float mass = 2) {
    Entity entity;
    entity.bounds = {{centre},size};
    entity.mass = mass;
    return entity;
}

struct Lab {
    Physics physics;
    Player player;
    class research::Portals portals;

    Lab() {
        Level level;
        research::build(level);
        physics.reset(level);
        portals.gates.laboratory(physics,true);
        assert(portals.gates.linked(2));
        player.warp({arrival});
    }

    void step(int held = -1, int driven = -1) {
        physics.step(tick);
        portals.step(physics,player,held,driven,tick);
    }

    void empty() const { assert(portals.crossings().empty()); }

    void crossed(int index, V from, V to) const {
        const auto events = portals.crossings();
        assert(events.size()==1 && events[0].index==index);
        assert(Vector3Distance(events[0].from,from)<.0001f);
        assert(Vector3Distance(events[0].to,to)<.0001f);
        assert(std::abs(from.y-to.y)<.0001f && std::abs(from.x-to.x)>18);
    }
};

void walkThrough() {
    Lab lab;
    lab.player.warp({{west.x+1.5f,1.62f,west.z+.35f},ry(PI/2)});
    for (int direction : {-1,1}) {
        Motion input;
        input.forward=-direction;
        input.run=true;
        const int gate=direction<0 ? 2 : 3;
        const Link link=lab.portals.gates.link(gate);
        bool passed=false;
        for (int i=0;i<120;++i) {
            const Pose before=lab.player.eye();
            const auto event=lab.player.step(lab.physics,input,tick,&lab.portals.gates);
            lab.step();
            if (event.portal<0) continue;
            const Pose after=lab.player.eye();
            assert(event.portal==gate);
            assert(link.entry.distance(before.pos)<.056f);
            assert(link.exit.distance(after.pos)<.056f);
            assert(Vector3Distance(link.point(before.pos),after.pos)<.056f);
            assert(std::abs(after.pos.z-before.pos.z+4*direction)<.0001f);
            assert(Vector4DotProduct(before.rot,after.rot)>.99999f);
            assert(std::abs(lab.player.speed()-6.6f)<.01f);
            for (int n=0;n<12;++n)
                assert(lab.player.step(lab.physics,input,tick,&lab.portals.gates).portal<0);
            assert((lab.player.eye().pos.x-after.pos.x)*direction>.64f);
            passed=true;
            break;
        }
        assert(passed);
    }
}

void playerRestrictions() {
    Lab lab;
    const V start{west.x+1.2f,1.62f,west.z};
    auto push=[&](V at,bool allow) {
        lab.player.warp({at,ry(PI/2)});
        for (int n=0;n<80;++n) {
            const auto event=lab.player.step(lab.physics,{.forward=1},tick,allow ? &lab.portals.gates : nullptr);
            lab.step();
            assert(event.portal<0);
        }
        return lab.player.eye().pos.x;
    };
    assert(push(start,false)>west.x+.23f);
    assert(push(start+V{0,0,.96f},true)>west.x+.23f);
    for (float mass:{0.f,1.f}) {
        const int box=lab.physics.addObject(block({east.x-.6f,.2f,east.z},boxSize,mass));
        assert(push(start,true)>west.x);
        lab.physics.removeObject(box);
    }
    lab.player.warp({{west.x+.18f,1.62f,west.z}});
    for (int n=0;n<120;++n)
        assert(lab.player.step(lab.physics,{},tick,&lab.portals.gates).portal<0);
    lab.portals.gates.laboratory(lab.physics,false);
    assert(!lab.portals.gates.active() && push(start,true)>west.x+.23f);
}

void throwThrough(float speed) {
    Lab lab;
    auto e = block({east.x-1.6f,1.7f,east.z-.3f},{.6f,.28f,.42f});
    e.bounds.pose.rot = ry(.43f);
    const int id = lab.physics.addObject(e);
    lab.physics.push({HitKind::Object,id,Chest,e.bounds.pose.pos+up*.006f},{speed*e.mass,0,0});
    for (int i=0; i<120; ++i) {
        lab.physics.step(tick);
        const Pose before = lab.physics.object(id);
        const V v = lab.physics.pointVelocity(id,before.pos);
        const V corner = lab.physics.pointVelocity(id,before.point(boxSize*.5f));
        lab.portals.step(lab.physics,lab.player,-1,-1,tick);
        if (lab.portals.crossings().empty()) continue;
        const Pose after = lab.physics.object(id);
        lab.crossed(id,before.pos,after.pos);
        assert(std::abs(after.pos.z-west.z+.3f)<.0001f);
        assert(std::abs(Vector4DotProduct(before.rot,after.rot))>.99999f);
        assert(v.x>.95f*speed && Vector3Distance(lab.physics.pointVelocity(id,after.pos),v)<.001f);
        assert(Vector3Distance(lab.physics.pointVelocity(id,after.point(boxSize*.5f)),corner)<.001f);
        std::cout << "Throw: " << v.x << " m/s, x " << before.pos.x << " -> " << after.pos.x << '\n';
        lab.step();
        lab.empty();
        assert(lab.physics.object(id).pos.x>after.pos.x);
        return;
    }
    assert(false);
}

void exclusions() {
    Lab lab;
    const V start{west.x+.26f,.2f,west.z};
    const int id = lab.physics.addObject(block(start));
    assert(lab.physics.grab({HitKind::Object,id,Chest,start}));
    lab.step(id);
    lab.empty();
    lab.physics.release({});
    lab.step(-1,id);
    lab.empty();
    const int load = lab.physics.addObject(block(start+up*.4f));
    lab.step();
    lab.empty();
    lab.physics.removeObject(load);
    lab.player.warp({{east.x-.5f,1.62f,east.z}});
    lab.step();
    lab.empty();
    lab.player.warp({arrival});
    for (float mass : {0.f,1.f}) {
        const int obstacle = lab.physics.addObject(block({east.x-.53f,.2f,east.z},boxSize,mass));
        lab.step();
        lab.empty();
        lab.physics.removeObject(obstacle);
    }
    Skeleton pose;
    std::array<V,BoneCount> sizes;
    sizes.fill({.12f,.12f,.12f});
    for (auto &part : pose) part.pos = {east.x-1.5f,1,east.z};
    pose[LForearm].pos = {east.x-.52f,.25f,east.z};
    lab.physics.staff(0,pose,sizes);
    lab.step();
    lab.empty();
    pose[LForearm].pos = pose[Hips].pos;
    lab.physics.staff(0,pose,sizes);
    const V before = lab.physics.object(id).pos;
    lab.step();
    assert(lab.portals.crossings().size()==1 && lab.portals.crossings()[0].index==id);
    assert(lab.physics.object(id).pos.x>9 && before.x< -9);
    for (int i=0; i<120; ++i) {
        lab.step();
        lab.empty();
    }
}

void oversized() {
    for (V size : {V{.4f,.4f,2.52f},V{.4f,2.8f,.4f},V{3,.4f,.4f}}) {
        Lab lab;
        lab.physics.addObject(block({west.x+size.x*.5f+.06f,size.y*.5f,west.z},size));
        lab.step();
        lab.empty();
    }
}

void nearFrame() {
    for (const bool fromWest : {true,false}) {
        Lab lab;
        const V entry = fromWest ? west : east;
        const V exit = fromWest ? east : west;
        const float inward = fromWest ? 1.f : -1.f;
        const V start{entry.x+inward*.30f,.9f,entry.z+.97f};
        const V target{exit.x-inward*.46f,start.y,exit.z+.97f};
        const int id = lab.physics.addObject(block(start));
        const int obstacle = lab.physics.addObject(block(target,{.08f,.08f,.08f},0));
        lab.step();
        lab.empty();
        assert(std::abs(lab.physics.object(id).pos.x-start.x)<.001f);
        lab.physics.removeObject(obstacle);

        lab.step();
        const V end = lab.physics.object(id).pos;
        lab.crossed(id,{start.x,end.y,start.z},end);
        assert(std::abs(end.x-target.x)<.001f && std::abs(end.z-target.z)<.001f);
        lab.step();
        lab.empty();
    }
}

void simultaneous() {
    Lab lab;
    for (int i=0; i<10; ++i) {
        const V spot{west.x+.12f,.4f,west.z-.9f+.2f*i};
        lab.physics.addObject(block(spot,{.1f,.1f,.1f}));
    }
    lab.step();
    assert(lab.portals.crossings().size()==8);
    lab.step();
    assert(lab.portals.crossings().size()==2);
    lab.step();
    lab.empty();
}

void cartLoad() {
    Lab lab;
    const V centre{west.x+cart::size.x*.5f+.06f,-cart::floor,west.z};
    auto cartBody = block(centre,cart::size,cart::mass);
    cartBody.use = Use::Cart;
    const int id = lab.physics.addObject(cartBody);
    lab.step(-1,id);
    lab.empty();
    const int box = lab.physics.addObject(block(centre+up*(cart::deck+.2f)));
    lab.step();
    lab.empty();
    lab.physics.removeObject(box);
    lab.step();
    assert(lab.portals.crossings().size()==1 && lab.portals.crossings()[0].index==id);
}
struct Room {
    Level level;
    Physics physics;
    Player player;
    Portals portals;
    PortalSet &gates=portals.gates;
    Pose a{{0,0,-5}},b;

    explicit Room(float yaw=PI/2) : b{{-6,0,3},ry(yaw)} {
        level.wall({}, {0,-.1f,0},{35,.2f,35},WHITE);
        for (Pose wall:{a,b}) level.wall(wall,{0,1.5f,-.08f},{6,3,.16f},WHITE);
        physics.reset(level);
        player.warp({{1,1.62f,0}});
    }
    PortalAim aim(Pose wall,float x=0) const {
        return gates.aim(level,physics,physics.pick({wall.point({x,1.62f,2}),rotate(wall.rot,front)},5));
    }
    void place() {
        auto first=aim(a);
        assert(first.fits(0) && first.fits(1));
        gates.ends[0]=first.opening;
        assert(!gates.active());
        auto second=aim(b);
        assert(second.fits(1));
        gates.ends[1]=second.opening;
        assert(gates.active() && gates.linked(1));
    }
};

void placement() {
    Room r;
    assert(!r.gates.aim(r.level,r.physics,{}).allowed);
    const auto floor=r.physics.pick({{0,1,0},{0,-1,0}},2);
    assert(!r.gates.aim(r.level,r.physics,floor).allowed);
    const auto edge=r.aim(r.a,2.4f);
    assert(edge.opening.placed() && !edge.allowed && edge.error);
    for (float mass:{0.f,1.f}) {
        const int id=r.physics.addObject(block(r.a.point({.5f,.5f,.44f}),boxSize,mass));
        assert(!r.aim(r.a).allowed);
        r.physics.removeObject(id);
    }
    r.place();
    const auto same=r.aim(r.a,.18f);
    assert(same.fits(0) && !same.fits(1));
    const auto opposite=r.aim(r.b,-.18f);
    assert(!opposite.fits(0) && opposite.fits(1));
    const auto old=r.gates.ends[0].pose;
    assert(!r.aim(r.b,2.25f).allowed);
    assert(Vector3Distance(old.pos,r.gates.ends[0].pose.pos)<1e-6f);
    auto &solids=r.level.solids;
    std::swap(solids[1],solids[2]);
    r.physics.reset(r.level);
    r.gates.resume(r.level,r.physics);
    assert(r.gates.linked(0) && r.gates.ends[0].wall==2 && r.gates.ends[1].wall==1);
    solids.pop_back();
    r.physics.reset(r.level);
    r.gates.resume(r.level,r.physics);
    assert(!r.gates.active() && !r.gates.ends[0].placed() && r.gates.ends[1].placed());
    r.gates.clear();
    assert(!r.gates.labelled());
}

void turnCorner(float angle,bool crouch) {
    Room r(angle);
    r.place();
    auto &gates=r.gates;
    auto &player=r.player;
    const Link link=gates.link(0);
    player.warp({r.a.point({.34f,1.62f,2.1f}),rx(-.24f)});
    bool crossed=false;
    for (int i=0;i<240;++i) {
        const auto before=player.eye();
        const float phase=player.stride();
        const Step step=player.step(r.physics,{.forward=1,.crouch=crouch},tick,&gates);
        r.physics.step(tick);
        const auto after=player.eye();
        if (step.portal<0) {
            assert(Vector3Distance(before.pos,after.pos)<(crouch ? .19f : .07f));
            continue;
        }
        assert(step.portal==0 && std::abs(link.entry.distance(before.pos))<.035f);
        const auto mapped=link.pose(before);
        const float speed=crouch ? 1.65f : 3.95f;
        const V expected=mapped.pos+link.exit.normal()*(speed*tick);
        assert(Vector3Distance(expected,after.pos)<.001f);
        assert(std::abs(Vector4DotProduct(mapped.rot,after.rot))>.99999f);
        assert(std::abs(player.speed()-speed)<.012f);
        assert(!step.jumped && !step.land && player.grounded() && player.crouched()==crouch);
        assert(std::abs(std::remainder(player.stride()-phase,2*PI))<.18f);
        assert(gates.straddles(after.pos));
        for (int j=0;j<36;++j) {
            assert(player.step(r.physics,{.forward=1,.crouch=crouch},tick,&gates).portal<0);
            r.physics.step(tick);
        }
        assert(link.exit.distance(player.eye().pos)>.45f);
        assert(!gates.straddles(player.eye().pos));
        crossed=true;
        break;
    }
    assert(crossed);
}

void rotatedThrow() {
    Room r;
    r.place();
    const Link link=r.gates.link(0);
    const V origin=r.a.point({.29f,1.33f,2});
    const int id=r.physics.addObject(block(origin,{.4f,.36f,.25f},1));
    r.physics.push({HitKind::Object,id,Chest,origin+up*.02f},{0,0,-60});
    for (int n=0;n<24;++n) {
        r.physics.step(tick);
        auto before=r.physics.object(id);
        const V corner{.18f,.15f,.12f};
        const V v=r.physics.pointVelocity(id,before.point(corner));
        r.portals.step(r.physics,r.player,-1,-1,tick);
        if (r.portals.crossings().empty()) continue;
        auto after=r.physics.object(id);
        assert(std::abs(Vector4DotProduct(after.rot,link.pose(before).rot))>.99999f);
        assert(Vector3Distance(rotate(link.turn,v),r.physics.pointVelocity(id,after.point(corner)))<.001f);
        assert(std::abs(link.exit.pose.local(after.pos).x+.29f)<.005f);
        assert(r.physics.pointVelocity(id,after.pos).x>57);
        return;
    }
    assert(false);
}
} // namespace

int main() {
    placement();
    for (float yaw:{0.f,PI/2,-PI/2,PI,.72f}) {
        turnCorner(yaw,false);
        turnCorner(yaw,true);
    }
    rotatedThrow();
    walkThrough();
    playerRestrictions();
    throwThrough(5);
    throwThrough(60);
    exclusions();
    oversized();
    nearFrame();
    simultaneous();
    cartLoad();
    std::cout << "Portal tests passed\n";
}
