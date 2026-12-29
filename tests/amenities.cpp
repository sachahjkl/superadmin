#include "scene.hpp"
#include <cassert>
#include <iostream>
#include <set>

using namespace office;

namespace {

bool near(float actual, float expected) {
    return std::abs(actual - expected) < .001f;
}

bool touchesPlayer(const Bounds &bounds, float x, float z) {
    if (bounds.pose.pos.y + bounds.size.y * .5f <= .01f ||
        bounds.pose.pos.y - bounds.size.y * .5f >= 1.78f) {
        return false;
    }
    const V local = bounds.pose.local({x, bounds.pose.pos.y, z});
    const float across = std::max(0.0f, std::abs(local.x) - bounds.size.x * .5f);
    const float along = std::max(0.0f, std::abs(local.z) - bounds.size.z * .5f);
    return across * across + along * along < .30f * .30f;
}

Bounds openStall(const Entity &door) {
    const V half{door.bounds.size.x * .5f, 0, 0};
    const Pose hinge = door.bounds.pose.at(half * -1.0f, ry(-PI * .5f));
    return {hinge.at(half), door.bounds.size};
}

void clearPath(const Level &level, V from, V to, bool openDoors = false) {
    for (int step = 0; step <= 40; ++step) {
        const V p = Vector3Lerp(from, to, float(step) / 40);
        for (const Bounds &wall : level.solids) {
            assert(!touchesPlayer(wall, p.x, p.z));
        }
        for (const Entity &object : level.objects) {
            if (object.solid) {
                const Bounds bounds = openDoors && object.use == Use::Door ? openStall(object) : object.bounds;
                assert(!touchesPlayer(bounds, p.x, p.z));
            }
        }
    }
}

void rooms(const Level &level) {
    constexpr const char *names[] = {"Human Resources", "Lift", "Break room", "Washroom"};
    assert(level.landmarks.size() == 4);
    for (int index = 0; index < 4; ++index) {
        const Destination &room = level.landmarks[index];
        const V eye = room.eye.pos;
        assert(room.title == names[index]);
        assert(near(eye.y, 1.67f));
        assert(rotate(room.eye.rot, front).z > .99f);
        clearPath(level, {eye.x, 0, 11.6f}, eye);
        assert(std::any_of(level.signs.begin(), level.signs.end(), [&](const Label &label) {
            return label.text == room.title && label.pose.pos.z < 12 &&
                   rotate(label.pose.rot, {0, 0, 1}).z < -.99f;
        }));
        assert(std::any_of(level.solids.begin(), level.solids.end(), [&](const Bounds &solid) {
            return near(solid.pose.pos.y + solid.size.y * .5f, 0) &&
                   std::abs(solid.pose.pos.x - eye.x) < solid.size.x * .5f &&
                   std::abs(solid.pose.pos.z - eye.z) < solid.size.z * .5f;
        }));
        assert(std::any_of(level.lights.begin(), level.lights.end(), [&](const Light &light) {
            return std::abs(light.pos.x - eye.x) < 1.6f && std::abs(light.pos.z - eye.z) < 2;
        }));
    }
    clearPath(level, {-8.90f, 0, 13.51f}, {-8.90f, 0, 20.60f});
    clearPath(level, {.60f, 0, 13.52f}, {-.42f, 0, 15.1f});
    clearPath(level, {-.42f, 0, 15.1f}, {-.42f, 0, 20.60f});
    clearPath(level, {-.42f, 0, 14.32f}, {-.42f, 0, 17.f});
    clearPath(level, {-.42f, 0, 17.f}, {-1.19f, 0, 17.f});
    clearPath(level, {8, 0, 16.84f}, {5.23f, 0, 16.84f});
    clearPath(level, {5.23f, 0, 16.84f}, {5.23f, 0, 14.4f});
    clearPath(level, {8, 0, 13.68f}, {8, 0, 18.45f});
}

void posters(const Level &level) {
    const V walls[] = {{-5.89f,1.73f,14.18f},{3.18f,1.83f,21.82f},{-2.71f,1.73f,19.93f}};
    const V normals[] = {{-1,0,0},{0,0,-1},{1,0,0}};
    std::set<int> designs;
    for (const Imprint &mark : level.fixed.marks) {
        if (mark.face != Imprint::Face::Notice) continue;
        assert(mark.design >= 0 && mark.design < 3 && designs.insert(mark.design).second);
        assert(mark.text.empty() && mark.radius == 0 && mark.taper == 0);
        assert(mark.color.r == 255 && mark.color.g == 255 && mark.color.b == 255 && mark.color.a == 255);
        assert(mark.size.x >= .75f && near(mark.size.x*6,mark.size.y*5));
        const V wall = walls[mark.design], normal = normals[mark.design];
        assert(Vector3Distance(rotate(mark.pose.rot,{0,0,1}),normal) < .001f);
        assert(Vector3Distance(mark.pose.pos,wall+normal*.043f) < .001f);
    }
    assert(designs.size() == 3);
}

void lift(const Level &level) {
    const auto find = [&](string key) -> const Entity & {
        const auto it = std::find_if(level.objects.begin(),level.objects.end(),
                                     [&](const Entity &object) { return object.key == key; });
        assert(it != level.objects.end());
        return *it;
    };
    const Entity &royal = find("lift.executive");
    const Entity &doors = find("amenities.lift.doors");
    const Entity &call = find("amenities.lift.call");
    assert(royal.use == Use::Executive && royal.value == 1 && royal.label == "Executive office");
    assert(doors.use == Use::Lift && call.use == Use::Lift);
    const V centre = royal.bounds.pose.pos;
    assert(centre.x + royal.bounds.size.x*.5f < doors.bounds.pose.pos.x - doors.bounds.size.x*.5f);
    assert(call.bounds.pose.pos.x - call.bounds.size.x*.5f > doors.bounds.pose.pos.x + doors.bounds.size.x*.5f);
    assert(centre.x - royal.bounds.size.x*.5f > -5.71f);
    assert(royal.parts.marks.size() == 1 && royal.parts.marks[0].text == royal.label);
    assert(rotate(royal.parts.marks[0].pose.rot,{0,0,1}).z < -.99f);
    assert(std::any_of(royal.parts.pieces.begin(),royal.parts.pieces.end(),[](const Piece &piece) {
        return piece.shape == Shape::Cylinder && piece.size.x > .2f && piece.finish == Finish::Metal;
    }));
    const V eye{-5.26f,1.67f,13.4f};
    clearPath(level,level.landmarks[1].eye.pos,eye);
    assert(Vector3Distance(eye,centre) < 1.f);
}

void fixtures(const Level &level) {
    std::set<string> keys;
    std::set<int> tools;
    std::set<Use> uses;
    int stalls = 0;
    int toilets = 0;
    int sinks = 0;
    for (const Entity &object : level.objects) {
        assert(keys.insert(object.key).second);
        assert(!object.parts.pieces.empty());
        const V centre = object.bounds.pose.pos;
        if (object.use==Use::Cart) {
            assert(object.key=="amenities.cart" && object.mass>0 && centre.z>9 && centre.z<12);
            assert(centre.x>-3 && centre.x<-1);
        } else assert(centre.x > -12 && centre.x < 12 && centre.z > 12 && centre.z < 22);
        uses.insert(object.use);
        switch (object.use) {
            case Use::Door: {
                ++stalls;
                const Bounds open = openStall(object);
                const V opening = open.pose.pos - object.bounds.pose.pos;
                assert(opening.x < 0 && opening.z > 0);
                assert(touchesPlayer(object.bounds, centre.x, centre.z));
                clearPath(level, {8, 0, 18.45f}, {centre.x, 0, 18.45f});
                clearPath(level, {centre.x, 0, 18.45f}, {centre.x, 0, 20.46f}, true);
                break;
            }
            case Use::Equipment: {
                assert(tools.insert(object.value).second);
                assert(object.value >= 0 && object.value < int(Tool::Count));
                assert(object.label == toolName(Tool(object.value)));
                const Parts model = makeTool(Tool(object.value), false);
                assert(object.parts.lofts.size() == model.lofts.size());
                assert(object.parts.marks.size() == model.marks.size());
                for (const Loft &loft : object.parts.lofts) {
                    for (const Ring &ring : loft.rings) {
                        const V centre = loft.pose.point({ring.x,ring.y,ring.z});
                        assert(std::abs(centre.x) <= .321f);
                        assert(centre.y >= -.165f && centre.y <= .317f);
                        assert(std::abs(centre.z) <= .146f);
                    }
                }
                break;
            }
            case Use::Toilet:
                ++toilets;
                assert(std::any_of(object.parts.pieces.begin(), object.parts.pieces.end(),
                                   [](const Piece &piece) { return piece.finish == Finish::Water; }));
                break;
            case Use::Sink:
                ++sinks;
                assert(std::any_of(object.parts.lofts.begin(),object.parts.lofts.end(),
                                   [](const Loft &loft) { return loft.finish == Finish::Chrome; }));
                break;
            default: break;
        }
    }
    assert(uses.contains(Use::Cart));
    assert(tools.size() == size_t(Tool::Count));
    assert(stalls == 3 && toilets == stalls && sinks == 3);
    for (const Use required : {Use::Lift, Use::Lights, Use::Coffee, Use::Vending, Use::Radio, Use::Copier, Use::Dryer}) {
        assert(uses.contains(required));
    }
    for (const Display display : {Display::Incident, Display::Vending}) {
        assert(std::any_of(level.screens.begin(), level.screens.end(),
                           [&](const Panel &screen) { return screen.content == display; }));
    }
    for (const Light &light : level.lights) {
        if (light.owner >= 0) {
            assert(level.objects.at(size_t(light.owner)).use == Use::Lights);
        }
    }
}

} // namespace

int main() {
    Level level;
    addAmenities(level, {});
    rooms(level);
    fixtures(level);
    posters(level);
    lift(level);
    Level repeat;
    addAmenities(repeat, {});
    assert(repeat.objects.size() == level.objects.size());
    for (size_t index = 0; index < level.objects.size(); ++index) {
        assert(repeat.objects[index].key == level.objects[index].key);
    }
    std::cout << "Amenities layout and use tests passed.\n";
}
