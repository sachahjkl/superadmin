#include "scene.hpp"

#include <cassert>
#include <cstdio>
#include <unordered_set>

using namespace office;

namespace {

constexpr float tolerance = .0002f;

bool near(float a, float b) {
    return std::abs(a-b) < tolerance;
}

void expect(V actual, V expected) {
    if (Vector3Distance(actual,expected) < tolerance) return;
    std::fprintf(stderr,"Expected (%f, %f, %f), got (%f, %f, %f)\n",
                 expected.x,expected.y,expected.z,actual.x,actual.y,actual.z);
    assert(false);
}

void expectPose(Pose actual, Pose expected) {
    expect(actual.pos,expected.pos);
    expect(rotate(actual.rot,front),rotate(expected.rot,front));
    expect(rotate(actual.rot,up),rotate(expected.rot,up));
}

bool contains(const Bounds &bounds, V point, float margin = 0) {
    const V local = bounds.pose.local(point);
    return std::abs(local.x) < bounds.size.x*.5f+margin-tolerance
        && std::abs(local.y) < bounds.size.y*.5f-tolerance
        && std::abs(local.z) < bounds.size.z*.5f+margin-tolerance;
}

bool blocked(const Level &level, V point, float margin = 0) {
    for (const auto &solid : level.solids) {
        if (contains(solid,point,margin)) return true;
    }
    for (const auto &object : level.objects) {
        if (object.solid && contains(object.bounds,point,margin)) return true;
    }
    return false;
}

Person employee(string id, int desk, string root = "lead") {
    Person person;
    person.id = id;
    person.root = root;
    person.desk = desk;
    person.title = id == "lead" ? "Facilities and Records" : "Document routing";
    person.name = "Employee " + id;
    return person;
}

const Station &stationFor(const Level &level, const string &id) {
    auto it = std::find_if(level.stations.begin(),level.stations.end(),
                           [&](const Station &station) { return station.id == id; });
    assert(it != level.stations.end());
    return *it;
}

const Entity &objectFor(const Level &level, Use use, const string &person) {
    auto it = std::find_if(level.objects.begin(),level.objects.end(),
                           [&](const Entity &entity) { return entity.use == use && entity.person == person; });
    assert(it != level.objects.end());
    return *it;
}

// The desk and its fixtures rotate only about the vertical axis.
bool overlap(const Bounds &a, const Bounds &b) {
    const V delta = a.pose.pos-b.pose.pos;
    if (std::abs(delta.y) >= (a.size.y+b.size.y)*.5f-tolerance) return false;
    auto radius = [](const Bounds &box, V axis) {
        const V local = rotate(QuaternionInvert(box.pose.rot),axis);
        return .5f*(box.size.x*std::abs(local.x)+box.size.z*std::abs(local.z));
    };
    for (Q rotation : {a.pose.rot,b.pose.rot}) {
        for (V axis : {rotate(rotation,front),rotate(rotation,{1,0,0})}) {
            if (std::abs(Vector3DotProduct(delta,axis)) >= radius(a,axis)+radius(b,axis)-tolerance)
                return false;
        }
    }
    return true;
}

void verifyDisplays(const Level &level, const Station &station) {
    int desk = 0, work = 0;
    for (const Panel &panel : level.screens) {
        if (panel.person != station.id) continue;
        const auto monitor = std::find_if(level.objects.begin(),level.objects.end(),[&](const Entity &item) {
            return item.use == Use::Screen && item.person == station.id && contains(item.bounds,panel.pose.pos);
        });
        assert(monitor != level.objects.end() && monitor->solid && monitor->mass == 0);
        for (const Bounds &solid : level.solids) assert(!overlap(monitor->bounds,solid));
        for (const Entity &item : level.objects) {
            if (item.use != Use::Tray && item.use != Use::Plant) continue;
            assert(!overlap(monitor->bounds,item.bounds));
            for (const Bounds &solid : level.solids) {
                if (Vector3Distance(solid.pose.pos,panel.pose.pos) < .42f)
                    assert(!overlap(solid,item.bounds));
            }
        }
        assert(near(panel.size.x,.531f) && near(panel.size.y,.299f));
        const Piece &shell = monitor->parts.pieces.front();
        const V centre = (monitor->bounds.pose*shell.pose).local(panel.pose.pos);
        assert(shell.size.z >= .015f && shell.size.z <= .022f);
        assert(near((shell.size.x-panel.size.x)*.5f,.006f));
        assert(near((shell.size.y-panel.size.y)*.5f-centre.y,.006f));
        assert(near((shell.size.y-panel.size.y)*.5f+centre.y,.015f));
        assert(centre.z > shell.size.z*.5f);
        assert(std::none_of(monitor->parts.pieces.begin(),monitor->parts.pieces.end(),
                            [](const Piece &piece) { return piece.finish == Finish::Glass; }));
        const int owner = int(monitor-level.objects.begin());
        assert(std::count_if(level.lights.begin(),level.lights.end(),[&](const Light &light) {
            return light.owner == owner;
        }) == 1);
        if (panel.content == Display::Desk) {
            ++desk;
            expect(station.seat.local(panel.pose.pos),{0,1.09f,-.985f});
            expect(rotate(panel.pose.rot,front),rotate(station.seat.rot,front));
            const V direction = Vector3Normalize(panel.pose.pos-station.arrival.pos);
            assert(Vector3DotProduct(direction,rotate(station.arrival.rot,front)) > .99f);
        } else {
            assert(panel.content == Display::Work);
            ++work;
            const V eye = station.seat.point({0,1.09f,0});
            assert(Vector3DotProduct(Vector3Normalize(panel.pose.pos-eye),rotate(panel.pose.rot,front)) > .99f);
            assert(station.seat.local(panel.pose.point({-.2715f,0,0})).x > .272f);
        }
        // Check the view from both sides of the chair, including the inside corners.
        for (float side : {-.28f,.28f}) {
            const V eye = station.arrival.point({side,0,0});
            for (float x : {-.263f,0.f,.263f}) {
                for (float y : {-.148f,.148f}) {
                    const V target = panel.pose.point({x,y,0});
                    for (int step=1; step<128; ++step)
                        assert(!blocked(level,Vector3Lerp(eye,target,step/128.f)));
                }
            }
        }
    }
    assert(desk == 1 && work == 1);
}

void verifyDesktop(const Level &level, Pose seat) {
    constexpr float surface = .754f;
    int cables = 0, contacts = 0;
    for (const Loft &cord : level.fixed.lofts) {
        const V origin = seat.local(cord.pose.pos);
        if (cord.finish != Finish::Rubber || cord.rings.front().radiusX > .003f ||
            std::abs(origin.x) > .4f || std::abs(origin.z+.54f) > .04f) continue;
        ++cables;
        assert(cord.rings.size() >= 10);
        V previous{}, direction{};
        int index = 0;
        for (const Ring &ring : cord.rings) {
            const V point = cord.pose.point({ring.x,ring.y,ring.z});
            assert(seat.local(point).y-ring.radiusZ >= surface-tolerance);
            if (index>0) {
                const V next = Vector3Normalize(point-previous);
                if (index>1) assert(Vector3DotProduct(direction,next) > .98f);
                direction = next;
            }
            ++index;
            previous = point;
        }
        assert(std::any_of(level.solids.begin(),level.solids.end(),[&](const Bounds &solid) {
            return near(solid.size.y,.008f) && contains(solid,previous);
        }));
    }
    assert(cables == 2);
    for (const Entity &item : level.objects) {
        const V local = seat.local(item.bounds.pose.pos);
        if (std::abs(local.x) > .975f || local.z < -1.335f || local.z > -.285f) continue;
        if (item.use != Use::Coffee && item.use != Use::Lamp &&
            item.use != Use::Tray && item.use != Use::Plant) continue;
        assert(near(local.y-item.bounds.size.y*.5f,surface));
        // The lowest point can be part of an indexed foot, a contour or a solid base.
        const auto mesh = tessellate(item.parts).opaque;
        float bottom = 10;
        for (size_t j=0; j<mesh.vertices.size(); j+=3) {
            const V point{mesh.vertices[j],mesh.vertices[j+1],mesh.vertices[j+2]};
            bottom = std::min(bottom,seat.local(item.bounds.pose.point(point)).y);
        }
        assert(near(bottom,surface));
        ++contacts;
    }
    assert(contacts == 4);
    bool pencil = false, tape = false;
    for (const Piece &piece : level.fixed.pieces) {
        const V local = seat.local(piece.pose.pos);
        if (std::abs(local.x) > .975f || local.z < -1.335f || local.z > -.285f) continue;
        if (piece.finish == Finish::Enamel && piece.shape == Shape::Cylinder && piece.sides == 6) {
            assert(near(local.y-piece.size.x*.5f,surface));
            pencil = true;
        }
        if (piece.finish == Finish::Tape) {
            assert(near(local.y-piece.size.y*.5f,surface));
            tape = true;
        }
    }
    assert(pencil && tape);
}

void verifyStation(const Level &level, Pose entry, const Person &person, V position, V forward) {
    const Station &station = stationFor(level,person.id);
    expect(entry.local(station.seat.pos),position);
    expect(rotate(QuaternionInvert(entry.rot),rotate(station.seat.rot,front)),forward);
    const V eye = station.seat.local(station.arrival.pos);
    assert(near(eye.y,1.62f) && eye.z > .8f);
    for (float height : {.12f,.46f,.85f,1.2f,1.62f}) {
        assert(!blocked(level,station.seat.point({eye.x,height,eye.z}),.24f));
    }

    assert(station.chair >= 0 && size_t(station.chair) < level.objects.size());
    const Entity &chair = level.objects[station.chair];
    assert(chair.mass > 0 && chair.solid && chair.use == Use::Seat);
    assert(near(station.seat.local(chair.bounds.pose.pos).y-chair.bounds.size.y*.5f,0));
    bool seatSurface = false;
    for (const Piece &piece : chair.parts.pieces) {
        const V piecePos = station.seat.local(chair.bounds.pose.point(piece.pose.pos));
        if (piece.finish == Finish::Cloth && near(piecePos.y+piece.size.y*.5f,.49f)) seatSurface = true;
    }
    assert(seatSurface);
    assert(!chair.parts.lofts.empty());
    assert(std::count_if(chair.parts.pieces.begin(),chair.parts.pieces.end(),[](const Piece &piece) {
        return piece.shape == Shape::Cylinder && piece.finish == Finish::Rubber &&
               piece.size.x >= .05f && piece.size.x <= .06f;
    }) == 10);

    assert(!blocked(level,station.seat.point({0,.30f,-.45f})));
    assert(std::count_if(level.solids.begin(),level.solids.end(),[&](const Bounds &solid) {
        return contains(solid,station.seat.point({0,.742f,-.46f})) &&
               solid.size.y >= .022f && solid.size.y <= .026f;
    }) == 1);
    assert(blocked(level,station.seat.point({0,.742f,-.46f})));
    assert(!blocked(level,station.seat.point({0,.727f,-.46f})));
    assert(!blocked(level,station.seat.point({.73f,.25f,-.69f})));
    assert(blocked(level,station.seat.point({.73f,.33f,-.69f})));
    assert(blocked(level,station.seat.point({0,.54f,-1.265f})));
    bool keyboard = false;
    int keycaps = 0;
    for (const Piece &piece : level.fixed.pieces) {
        const V local = station.seat.local(piece.pose.pos);
        if (near(local.z,-.47f) && near(piece.size.x,.298f)) {
            assert(near(local.y,.758f));
            keyboard = true;
        }
    }
    for (const Loft &cap : level.fixed.lofts) {
        const V local = station.seat.local(cap.pose.pos);
        if (cap.finish != Finish::Plastic || std::abs(local.x) >= .15f ||
            std::abs(local.z+.47f) >= .056f) continue;
        assert(near(local.y,.762f) && cap.rings.back().radiusX < cap.rings.front().radiusX);
        assert(cap.rings.back().y <= .004f);
        ++keycaps;
    }
    assert(keyboard && keycaps >= 50);
    assert(objectFor(level,Use::Tray,person.id).mass == 0);

    verifyDisplays(level,station);
    verifyDesktop(level,station.seat);

    const auto lamp = std::find_if(level.objects.begin(),level.objects.end(),[&](const Entity &item) {
        return item.use == Use::Lamp && Vector3Distance(item.bounds.pose.pos,station.seat.pos) < 1.6f;
    });
    assert(lamp != level.objects.end());
    assert(std::count_if(lamp->parts.pieces.begin(),lamp->parts.pieces.end(),[](const Piece &piece) {
        return piece.shape == Shape::Cylinder && piece.size.y > .2f &&
               piece.size.x >= .008f && piece.size.x <= .011f;
    }) == 4);
    assert(near(lamp->parts.lofts.front().rings.front().radiusX,.075f));
    const int lampIndex = int(lamp-level.objects.begin());
    assert(std::count_if(level.lights.begin(),level.lights.end(),[&](const Light &light) {
        return light.owner == lampIndex && light.color.r > light.color.b && light.power > 0;
    }) == 1);
}

vector<int> notices(const Level &level, Pose entry) {
    vector<int> designs;
    for (const Imprint &mark : level.fixed.marks) {
        if (mark.face != Imprint::Face::Notice) continue;
        assert(mark.text.empty() && mark.radius == 0 && mark.taper == 0);
        assert(mark.color.r == 255 && mark.color.g == 255 && mark.color.b == 255 && mark.color.a == 255);
        assert(mark.design >= 0 && mark.design < 4);
        assert(mark.size.x >= .75f && near(mark.size.x*6,mark.size.y*5));
        const float side = designs.empty() ? -1.f : 1.f;
        const V centre = entry.local(mark.pose.pos);
        assert(centre.x*side > 5.6f && centre.z < -9.9f);
        expect(rotate(mark.pose.rot,front),rotate(entry.rot,{side,0,0}));
        for (float x : {-.5f,.5f}) for (float y : {-.5f,.5f}) {
            const V corner = mark.pose.point({mark.size.x*x,mark.size.y*y,0});
            for (const Piece &piece : level.fixed.pieces)
                assert(!contains({piece.pose,piece.size},corner));
        }
        designs.push_back(mark.design);
    }
    assert(designs.size() == 2 && designs[0] != designs[1]);
    return designs;
}

void verifyRotation(const Snapshot &snapshot, Suite suite) {
    Level first, second;
    addOffice(first,snapshot,suite);
    suite.entry = {{13,2.4f,29},ry(1.09f)};
    addOffice(second,snapshot,suite);
    assert(first.fixed.pieces.size() == second.fixed.pieces.size());
    assert(first.fixed.lofts.size() == second.fixed.lofts.size());
    assert(first.fixed.marks.size() == second.fixed.marks.size());
    for (size_t i=0; i<first.fixed.lofts.size(); ++i)
        expectPose(second.fixed.lofts[i].pose,suite.entry*first.fixed.lofts[i].pose);
    for (size_t i=0; i<first.fixed.marks.size(); ++i) {
        expectPose(second.fixed.marks[i].pose,suite.entry*first.fixed.marks[i].pose);
        assert(first.fixed.marks[i].text == second.fixed.marks[i].text);
    }
    assert(first.objects.size() == second.objects.size());
    assert(first.solids.size() == second.solids.size());
    assert(first.signs.size() == second.signs.size());
    assert(first.screens.size() == second.screens.size());
    assert(first.clocks.size()==2 && second.clocks.size()==2);
    for (size_t i=0;i<first.clocks.size();++i)
        expectPose(second.clocks[i],suite.entry*first.clocks[i]);
    assert(std::count_if(first.fixed.pieces.begin(),first.fixed.pieces.end(),
        [](const Piece &piece){ return piece.finish==Finish::Window; })==2);
    assert(first.lights.size() == second.lights.size());
    assert(first.stations.size() == second.stations.size());
    for (size_t i = 0; i < first.fixed.pieces.size(); ++i) {
        expectPose(second.fixed.pieces[i].pose,suite.entry*first.fixed.pieces[i].pose);
    }
    std::unordered_set<string> unique;
    for (size_t i = 0; i < first.objects.size(); ++i) {
        const auto &a = first.objects[i];
        const auto &b = second.objects[i];
        assert(!a.key.empty() && unique.insert(a.key).second && a.key == b.key);
        assert(a.parts.pieces.size() == b.parts.pieces.size());
        expectPose(b.bounds.pose,suite.entry*a.bounds.pose);
        expect(a.bounds.size,b.bounds.size);
        for (size_t j = 0; j < a.parts.pieces.size(); ++j) {
            expectPose(a.parts.pieces[j].pose,b.parts.pieces[j].pose);
        }
    }
    for (size_t i = 0; i < first.solids.size(); ++i) {
        expectPose(second.solids[i].pose,suite.entry*first.solids[i].pose);
        expect(second.solids[i].size,first.solids[i].size);
    }
    for (size_t i = 0; i < first.signs.size(); ++i) {
        expectPose(second.signs[i].pose,suite.entry*first.signs[i].pose);
    }
    for (size_t i = 0; i < first.screens.size(); ++i) {
        expectPose(second.screens[i].pose,suite.entry*first.screens[i].pose);
    }
    for (size_t i = 0; i < first.lights.size(); ++i) {
        expect(second.lights[i].pos,suite.entry.point(first.lights[i].pos));
        assert(first.lights[i].owner == second.lights[i].owner);
    }
    for (size_t i = 0; i < first.stations.size(); ++i) {
        expectPose(second.stations[i].seat,suite.entry*first.stations[i].seat);
        expectPose(second.stations[i].arrival,suite.entry*first.stations[i].arrival);
        assert(first.stations[i].chair == second.stations[i].chair);
    }
}

void verifyFront(const Level &level, const Suite &suite, bool archived) {
    const Pose frame = suite.entry;
    for (float x : {-1.f,0.f,1.f}) {
        assert(blocked(level,frame.point({x,1.51f,0})) == archived);
    }
    assert(blocked(level,frame.point({0,2.90f,0})));
    assert(blocked(level,frame.point({2.1f,1.5f,0})));
    assert(std::count_if(level.objects.begin(),level.objects.end(),[](const Entity &item) {
        return item.use == Use::Glass && item.solid && item.mass == 0;
    }) == 4);
    for (const Entity &item : level.objects) {
        if (item.use != Use::Glass) continue;
        assert(near(frame.local(item.bounds.pose.pos).z,0));
        assert(near(item.parts.pieces.front().pose.pos.x,0));
        assert(item.parts.pieces.front().finish == Finish::Glass);
        assert(std::none_of(level.solids.begin(),level.solids.end(),[&](const Bounds &solid) {
            return contains(solid,item.bounds.pose.pos);
        }));
    }
    bool title = false;
    bool address = false;
    for (const Label &label : level.signs) {
        if (frame.local(label.pose.pos).z <= 0) continue;
        expect(rotate(label.pose.rot,{0,0,1}),rotate(frame.rot,{0,0,1}));
        title |= label.text == "Facilities and Records";
        address |= label.text.find(suite.address) != string::npos;
    }
    assert(title && address);
}

} // namespace

int main() {
    Suite suite{"lead","F06-02",{},1,1};
    Snapshot snapshot;
    snapshot.people = {employee("last",8), employee("lead",0), employee("extra",9),
                       employee("off-duty",-1), employee("other",4,"outside"),
                       employee("first",1), employee("second",2), employee("archived",31)};
    snapshot.people.back().archived = true;

    Level staffed;
    addOffice(staffed,snapshot,suite);
    assert(staffed.stations.size() == 5 && staffed.screens.size() == 10);
    verifyStation(staffed,suite.entry,snapshot.people[1],{0,0,-8.25f},{0,0,-1});
    verifyStation(staffed,suite.entry,snapshot.people[5],{-3.15f,0,-1.85f},{-1,0,0});
    verifyStation(staffed,suite.entry,snapshot.people[6],{3.15f,0,-1.85f},{1,0,0});
    verifyStation(staffed,suite.entry,snapshot.people[0],{3.15f,0,-8.30f},{1,0,0});
    verifyStation(staffed,suite.entry,snapshot.people[2],{-3.15f,0,-11.85f},{-1,0,0});
    assert(!blocked(staffed,{3.75f,.73f,-4.00f}));
    verifyFront(staffed,suite,false);
    for (float z = -.36f; z > -21.4f; z -= .25f) {
        for (float x : {-1.46f,1.46f}) {
            assert(!blocked(staffed,{x,1.62f,z},.23f));
            assert(blocked(staffed,{x,-.035f,z}));
        }
    }
    assert(blocked(staffed,{0,1.80f,-21.71f}));
    verifyRotation(snapshot,suite);
    const auto pair = notices(staffed,suite.entry);
    Level reassigned;
    addOffice(reassigned,{},Suite{"reserve",suite.address,{},1,1});
    assert(notices(reassigned,{}) == pair);

    for (const string id : {"lead","reserve"}) {
        Level empty;
        Suite vacant{id,"F06-03",{},1,1};
        addOffice(empty,{},vacant);
        assert(notices(empty,{}) != pair);
        assert(empty.stations.empty() && empty.screens.empty());
        for (float side : {-1.f,1.f}) {
            assert(!blocked(empty,{side*1.46f,1.62f,-11.3f},.23f));
            assert(blocked(empty,{side*3.1f,.42f,-11.31f}));
        }
        assert(std::any_of(empty.fixed.pieces.begin(),empty.fixed.pieces.end(),[](const Piece &piece) {
            return piece.finish == Finish::Window && piece.size.y>2 && piece.size.x>3;
        }));
        for (const auto &object : empty.objects) {
            if (object.use != Use::Plant) continue;
            assert(!object.parts.lofts.empty());
            for (const auto &leaf : object.parts.lofts) {
                for (size_t i=1; i<leaf.rings.size(); ++i)
                    assert(leaf.rings[i-1].y < leaf.rings[i].y);
            }
        }
    }

    const string chairKey = staffed.objects[stationFor(staffed,"first").chair].key;
    snapshot.people[0].desk = -1;
    snapshot.people[5].title = "Renamed";
    snapshot.people[5].name = "New name";
    std::reverse(snapshot.people.begin(),snapshot.people.end());
    Level updated;
    addOffice(updated,snapshot,suite);
    assert(updated.stations.size() == 4);
    assert(updated.objects[stationFor(updated,"first").chair].key == chairKey);

    Snapshot solo;
    solo.people.push_back(employee("lead",0));
    suite.entry = {{6,1,-2},ry(-.79f)};
    Level privateOffice;
    addOffice(privateOffice,solo,suite);
    assert(privateOffice.stations.size() == 1);
    assert(notices(privateOffice,suite.entry) == pair);
    verifyDisplays(privateOffice,privateOffice.stations.front());
    verifyDesktop(privateOffice,privateOffice.stations.front().seat);
    verifyFront(privateOffice,suite,false);
    assert(std::any_of(privateOffice.objects.begin(),privateOffice.objects.end(),[](const Entity &item) {
        return item.mass > 0 && item.label == "Visitor sofa";
    }));
    assert(blocked(privateOffice,suite.entry.point({0,1.80f,-11.71f})));
    suite.banks = 3;
    Level reserved;
    addOffice(reserved,solo,suite);
    assert(reserved.stations.size() == 1);
    assert(blocked(reserved,suite.entry.point({0,1.80f,-31.71f})));

    solo.people[0].archived = true;
    solo.people.push_back(employee("hidden",1));
    Level closed;
    addOffice(closed,solo,suite);
    assert(closed.stations.empty() && closed.screens.empty());
    assert(std::none_of(closed.lights.begin(),closed.lights.end(),[](const Light &light) {
        return light.owner >= 0;
    }));
    verifyFront(closed,suite,true);
}
