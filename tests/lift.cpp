#include "cabin.hpp"
#include "player.hpp"
#include <cassert>

using namespace office;

int main() {
    using lift::Phase;
    lift::Car car;
    car.open();
    car.step(1,true);
    assert(car.phase==Phase::Open && car.offset()>.68f);
    car.close(0,2,lift::Deck::Executive);
    car.step(.35f,false);
    const float gap=car.offset();
    car.open();
    car.step(.14f,true);
    assert(car.phase==Phase::Opening && car.offset()>gap);
    car.step(1,true);
    car.close(0,2,lift::Deck::Executive);
    car.step(1,false);
    assert(car.phase==Phase::Loading && !car.offset());
    car.step(3,false);
    assert(!car.travel());
    car.step(.01f,true);
    assert(car.phase==Phase::Moving && !car.speed());
    car.step(car.duration*.5f,true);
    assert(car.speed()==1 && car.travel()==4);
    car.step(car.duration*.5f,true);
    assert(!car.speed() && car.travel()==8);
    car.close(2,0,lift::Deck::Staff);
    car.step(1,true);
    car.step(car.duration,true);
    assert(car.travel()==-8);

    const vector<Landing> stops{{{"A",0},"a","A 01"},{{"B",2},"b","B 03"}};
    assert(lift::index(stops,{"B",2})==1);
    assert(lift::index(stops,{"B",1})==-1);
    assert(lift::threshold({0,1.62f,.34f}) && !lift::threshold({0,1.62f,.5f}));
    for (auto deck:{lift::Deck::Staff,lift::Deck::Executive,lift::Deck::Research}) {
        Level level;
        const V at=lift::sill(deck);
        assert(lift::deckAt(at)==deck);
        level.wall({at},{0,-.08f,-1},{3,.16f,2},WHITE);
        if (deck==lift::Deck::Staff) level.wall({at},{0,-.08f,1.5f},{3,.16f,3},WHITE);
        lift::cabin(level,deck);
        Physics physics;
        physics.reset(level);
        const V eye=at+V{0,1.62f,.9f};
        auto pick=[&](V target,int code) {
            const auto hit=physics.pick({eye,Vector3Normalize(target-eye)},3.45f);
            assert(hit.kind==HitKind::Object);
            const auto &control=level.objects[hit.index];
            assert(control.use==Use::Lift && control.value==code);
        };
        int buttons=0;
        for (const auto &control:level.objects) {
            if (control.use!=Use::Lift || control.value==lift::Call) continue;
            ++buttons;
            pick(control.bounds.pose.pos,control.value);
            if (control.value!=lift::Office) continue;
            assert(control.bounds.size.x>.75f && control.bounds.size.y>.4f);
            assert(control.parts.marks.size()==1 && control.parts.marks[0].text=="Executive office");
            assert(control.parts.marks[0].size.y>.06f);
            const auto &parts=control.parts.pieces;
            assert(std::ranges::count(parts,Shape::Cylinder,&Piece::shape)>=8);
            assert(parts[0].finish==Finish::Brushed && parts[1].finish==Finish::Enamel);
            for (V point:{V{0,-.045f,-.055f},V{.28f,.137f,.004f},V{-.28f,.137f,.004f}})
                pick(control.bounds.pose.point(point),lift::Office);
        }
        assert(buttons==6);
        Player player;
        player.warp({at+V{0,1.62f,-1},ry(PI)});
        auto walk=[&](float direction) {
            for (int i=0;i<90;++i) player.step(physics,{.forward=direction},1.f/120);
            return player.eye().pos-at;
        };
        assert(walk(1).z<-.3f);
        for (int i:level.liftDoors[int(deck)]) {
            auto door=physics.object(i);
            physics.moveObject(i,door.at({door.pos.x<at.x ? -.69f : .69f,0,0}));
        }
        assert(lift::inside(walk(1)));
        assert(walk(-1).z<0);
        const V centre=at+up;
        const V extent{.7f,1,.25f};
        assert(!physics.occupied(centre,extent));
        Entity box;
        box.bounds={{centre},{.25f,.25f,.25f}};
        box.mass=1;
        const int id=physics.addObject(box);
        assert(physics.occupied(centre,extent));
        physics.moveObject(id,{at+V{0,.4f,1}});
        assert(!physics.occupied(centre,extent));
    }
}
