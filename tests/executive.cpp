#include "physics.hpp"
#include <cassert>
#include <iostream>
#include <set>

using namespace office;

namespace {

constexpr V eye{0,1.39f,37};

bool near(float a, float b) {
    return std::abs(a-b)<.001f;
}

bool inside(const Bounds &box, V point, V padding = {}) {
    const V v = box.pose.local(point);
    const V half = box.size*.5f + padding;
    return std::abs(v.x)<half.x && std::abs(v.y)<half.y && std::abs(v.z)<half.z;
}

void path(const Level &level, V from, V to) {
    constexpr V player{.3f,.88f,.3f};
    for (int step=0;step<=100;++step) {
        V position = Vector3Lerp(from,to,step*.01f);
        position.y = .9f;
        for (const Bounds &wall : level.solids) assert(!inside(wall,position,player));
        for (const Entity &item : level.objects) assert(!item.solid || !inside(item.bounds,position,player));
    }
}

void layout(const Level &level) {
    assert(level.landmarks.size()==1 && level.landmarks.front().title=="Executive office");
    const Pose arrival = level.landmarks.front().eye;
    assert(near(arrival.pos.y,1.62f) && rotate(arrival.rot,front).z<-.9f);
    int lifts=0, thrones=0;
    for (const auto &item : level.objects) {
        if (item.use==Use::Executive) {
            assert(item.solid && item.value==-1 && item.bounds.pose.pos.z>45);
            assert(Vector3Distance(arrival.pos,item.bounds.pose.pos)<2.5f);
            ++lifts;
        }
        if (item.use==Use::Throne) {
            assert(near(item.bounds.pose.pos.x,0) && near(item.bounds.pose.pos.z,37));
            ++thrones;
        }
    }
    assert(lifts==1 && thrones==1);
    for (float x : {-3.4f,3.4f}) {
        path(level,arrival.pos,{x,0,40});
        path(level,{x,0,40},{x,0,28});
        path(level,{x,0,37},{x*.32f,0,37});
    }
    for (V point : {V{0,-.05f,36},V{0,6.85f,36},V{0,1,25.95f},V{0,1,46.05f},
                    V{-10.05f,1,36},V{10.05f,1,36}}) {
        assert(std::any_of(level.solids.begin(),level.solids.end(),[&](const Bounds &b){return inside(b,point);}));
    }
}

void screens(const Level &level) {
    Physics physics;
    physics.reset(level);
    auto cast=[&](V from,V to) {
        return physics.pick({from,Vector3Normalize(to-from)},26);
    };
    auto expect=[&](V from,V to,const Entity &target) {
        const Hit hit=cast(from,to);
        assert(hit.kind==HitKind::Object && &level.objects.at(hit.index)==&target);
        return hit.distance;
    };
    std::set<int> steps;
    std::array<const Entity *,15> tiles{};
    std::set<string> keys;
    for (const auto &item : level.objects) {
        if (item.use==Use::Throne) {
            for (float x : {-1.1f,1.1f})
                assert(expect({x,1.62f,37},item.bounds.pose.pos,item)<3.45f);
        }
        if (item.use==Use::Page) {
            assert(expect(eye,item.bounds.pose.pos,item)<3.45f);
            steps.insert(item.value);
        }
        if (item.use!=Use::Command) continue;
        assert(item.value>=0 && item.value<15 && !tiles[item.value]);
        assert(item.person.empty() && item.solid && keys.insert(item.key).second);
        tiles[item.value]=&item;
    }
    assert((steps==std::set<int>{-1,1}));
    assert(level.screens.size()==15);
    for (int slot=0;slot<15;++slot) {
        const Panel &panel = level.screens[slot];
        assert(tiles[slot] && panel.slot==slot && panel.content==Display::Command && panel.person.empty());
        assert(near(panel.size.x/panel.size.y,16.f/9));
        assert(rotate(panel.pose.rot,front).z<-.999f);
        assert(near(expect(eye,panel.pose.pos,*tiles[slot]),Vector3Distance(eye,panel.pose.pos)));
        assert(cast(panel.pose.point({0,0,-1}),panel.pose.pos).kind==HitKind::Wall);
        for (float side : {-1.f,1.f}) {
            const V gap=panel.pose.point({side*(panel.size.x*.5f+.07f),0,-.015f});
            const Hit edge=cast(gap,tiles[slot]->bounds.pose.pos);
            assert(edge.kind==HitKind::Wall && near(edge.distance,.015f));
            for (V offset : {V{side*(panel.size.x*.5f+.025f),0,0},V{0,side*(panel.size.y*.5f+.025f),0}}) {
                const V bezel=panel.pose.point(offset);
                const Hit hit=cast(eye,bezel);
                assert(hit.kind==HitKind::Wall && near(hit.distance,Vector3Distance(eye,bezel)));
            }
        }
        if (slot%5) assert(panel.pose.pos.x-level.screens[slot-1].pose.pos.x>panel.size.x);
        if (slot>=5) assert(level.screens[slot-5].pose.pos.y-panel.pose.pos.y>panel.size.y);

        if (slot%5==2) {
            for (int i=1;i<500;++i) {
                const V point = Vector3Lerp(eye,panel.pose.pos,i/500.f);
                for (const Piece &piece : level.fixed.pieces)
                    assert(!inside({piece.pose,piece.size},point));
            }
        }
    }
    const V shade{-1.54f,1.24f,35.42f};
    const Hit lamp=cast(eye,shade);
    assert(lamp.kind==HitKind::Wall && Vector3Distance(lamp.point,shade)<.2f);
    // At the same height beside the throne, the shade covers the bottom centre display.
    const V beside{-1.54f,eye.y,eye.z};
    const V behind=level.screens[12].pose.point({-1.54f,-.89f,0});
    const Hit blocked=cast(beside,behind);
    assert(blocked.kind==HitKind::Wall && Vector3Distance(blocked.point,shade)<.2f);
    expect(Vector3Lerp(beside,behind,.2f),behind,*tiles[12]);
}

void passages(const Level &level) {
    Physics physics;
    physics.reset(level);
    const int id=level.clockCase;
    const Entity &clock=level.objects.at(id);
    assert(clock.use==Use::Clock && clock.solid && clock.mass==0);
    assert(std::count_if(level.objects.begin(),level.objects.end(),[](const Entity &e){
        return e.use==Use::Clock;
    })==1);
    const Pose home=clock.bounds.pose;
    const Pose open=slideClock(home,1);
    assert(near(clockDial(home).pos.y,4.36f));
    assert(near(clockDial(open).pos.z-clockDial(home).pos.z,clockTravel));
    assert(near(rotate(clockHand(15,60),up).x,1));
    assert(near(rotate(clockHand(1800,3600),up).y,-1));
    assert(near(rotate(clockHand(15*3600,43200),up).x,1));
    assert(near(rotate(clockHand(3*3600+1800,43200),up).y,-std::sin(PI/12)));
    const auto bob=[&](double t){return home.local(pendulumPose(home,t).point({0,-1.546f,0}));};
    assert(near(bob(0).x,0) && bob(.625).x>.1f && bob(1.875).x<-.1f);
    assert(bob(.625).y>bob(0).y && near(bob(2.5).x,0));
    auto clear=[&](float x,float end,float z=wingCentre) {
        return physics.passage(-1,{x,0,z},{end,0,z},1.77f,.29f);
    };
    auto pick=[&](float x,float z) {
        const auto hit=physics.pick({{x,1.62f,z},{x<10 ? 1.f : -1.f,0,0}},3.45f);
        assert(hit.kind==HitKind::Object && hit.index==id);
    };
    pick(7.5f,wingCentre);
    pick(12,wingCentre);
    const auto release=std::ranges::find(level.objects,Use::ClockRelease,&Entity::use);
    assert(release!=level.objects.end());
    const auto releaseHit=physics.pick({{12,1.47f,release->bounds.pose.pos.z},{-1,0,0}},3.45f);
    assert(releaseHit.kind==HitKind::Object && &level.objects.at(releaseHit.index)==&*release);
    assert(!clear(7,14) && !clear(14,7));
    assert(clockBlocked(home,{10,1.62f,wingCentre}));
    assert(clockBlocked(home,open.pos) && !clockBlocked(home,{8,1.62f,wingCentre}));
    for (int step=0;step<=20;++step) {
        const Pose body=slideClock(home,step*.05f);
        for (const Bounds &wall : level.solids) {
            // The cabinet travels along world Z, parallel to the office wall.
            const V axis=rotate(wall.pose.rot,{1,0,0});
            const V padding=std::abs(axis.z)>.99f ? V{.599f,2.649f,.289f} : V{.289f,2.649f,.599f};
            assert(!inside(wall,body.pos,padding));
        }
    }
    physics.moveObject(id,open);
    pick(7.5f,open.pos.z);
    for (float side : {-1.f,1.f}) {
        assert(clear(side*5,side*16) && clear(side*16,side*5));
        assert(!clear(side*16,side*19));
        assert(!clear(side*7,side*12,wingCentre+1.6f));
        for (int i=0;i<30;++i) {
            const V feet{side*(8+.25f*i),0,wingCentre};
            assert(inExecutiveOffice(feet));
            assert(physics.standing(feet,1.77f,.29f));
            for (const Piece &piece : level.fixed.pieces)
                for (float y : {.33f,.89f,1.45f})
                    assert(!inside({piece.pose,piece.size},feet+up*y,{.29f,.29f,.29f}));
        }
        bool grounded=true;
        V feet{side*7,0,wingCentre};
        for (int step=0;step<220;++step) {
            feet=physics.move(feet,{side*.04f,-.001f,0},1.77f,.29f,grounded);
            assert(feet.y>-.01f && feet.y<.03f);
        }
        assert(side*feet.x>15.5f);
    }
    physics.moveObject(id,home);
    assert(!clear(14,7));
    pick(12,wingCentre);
    std::set<string> awards;
    for (const auto &mark:level.fixed.marks)
        if (mark.pose.pos.x<-10 && near(mark.pose.pos.y,.83f)) awards.insert(mark.text);
    assert(awards.size()==7);
    int sculptures=0;
    for (const Loft &loft : level.fixed.lofts) {
        if (loft.pose.pos.x>=-10) continue;
        Parts sculpture;
        sculpture.lofts.push_back(loft);
        assert(tessellate(sculpture).opaque.triangles()>0);
        ++sculptures;
    }
    assert(sculptures==3);
}

void artwork(const Level &level) {
    int rugs=0, founders=0, landscapes=0, kings=0, plates=0, archives=0;
    V king{}, plate{};
    int pearl=0, onyx=0;
    for (const Piece &piece:level.fixed.pieces) {
        if (piece.finish!=Finish::Pearl && piece.finish!=Finish::Onyx) continue;
        const int row=std::lround((piece.pose.pos.z-36)*.5f);
        const int column=std::lround(piece.pose.pos.x*.5f);
        assert(std::abs(row)<=4 && std::abs(column)<=4);
        assert(near(piece.size.x,1.992f) && near(piece.size.z,1.992f));
        assert((piece.finish==Finish::Onyx)==((row+column)%2!=0));
        if (piece.finish==Finish::Onyx) ++onyx;
        else ++pearl;
    }
    assert(pearl==41 && onyx==40);
    assert(level.clocks.empty()); // The movable dial follows the clock body.
    for (const Imprint &mark : level.fixed.marks) {
        if (mark.text=="ARCHIVES") ++archives;
        if (mark.text=="Le Roi en jaune") {
            ++plates;
            plate=mark.pose.pos;
        }
        switch (mark.face) {
        case Imprint::Face::Rug:
            assert(near(mark.size.x,9.6f) && near(mark.size.y,14.4f));
            assert(rotate(mark.pose.rot,front).y<-.999f);
            ++rugs;
            break;
        case Imprint::Face::Founder:
            assert(near(mark.size.x/mark.size.y,.8f) && mark.size.y>3.f);
            ++founders;
            break;
        case Imprint::Face::YellowKing:
            assert(near(mark.size.x/mark.size.y,.8f) && mark.size.y<2.f);
            ++kings;
            king=mark.pose.pos;
            break;
        case Imprint::Face::Landscape:
            assert(near(mark.size.x/mark.size.y,1.5f));
            ++landscapes;
            break;
        default: continue;
        }
        assert(mark.text.empty() && mark.radius==0 && mark.taper==0);
        assert(mark.color.r==255 && mark.color.g==255 && mark.color.b==255 && mark.color.a==255);
    }
    assert(rugs==1 && founders==1 && landscapes==1 && kings==1 && plates==1 && archives==1);
    assert(near(king.z,plate.z) && king.y>plate.y && Vector3Distance(king,plate)<1.50f);
}

} // namespace

int main() {
    Level level;
    addExecutive(level);
    layout(level);
    passages(level);
    screens(level);
    artwork(level);
    const auto mesh = tessellate(level.fixed);
    const int triangles = mesh.opaque.triangles()+mesh.glass.triangles();
    std::cout << "Executive office: " << triangles << " fixed triangles" << std::endl;
    assert(triangles>0 && triangles<=100000);
}
