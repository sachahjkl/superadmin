#include "scene.hpp"

#include <cassert>
#include <iostream>
#include <set>

using namespace office;

namespace {

bool near(V a, V b) {
    return Vector3Distance(a,b) < 0.001f;
}

void add(Snapshot &snapshot, Person person) {
    snapshot.byId.emplace(person.id,snapshot.people.size());
    snapshot.people.push_back(std::move(person));
}

Person root(string id, int slot, bool archived = false, string project = "north") {
    Person p;
    p.id = p.root = std::move(id);
    p.projectID = std::move(project);
    p.project = p.projectID == "north" ? "North Exchange" : "South Exchange";
    p.directory = "/private/floor-test";
    p.slot = slot;
    p.desk = 0;
    p.archived = archived;
    return p;
}

Person child(string id, string suite, int desk, bool archived = false) {
    Person p = root(std::move(id),-1,archived);
    p.root = p.parent = std::move(suite);
    p.desk = desk;
    return p;
}

Snapshot inventory() {
    Snapshot snapshot;
    snapshot.server = "Warehouse";
    snapshot.serverKey = "inventory-server";
    snapshot.projects = {{"north","North Exchange"},{"south","South Exchange"}};
    add(snapshot,root("archive",5,true));
    add(snapshot,root("lower",0));
    for (int i = 0; i < 6; ++i) add(snapshot,root("suite-" + std::to_string(i),i + 6,i == 5));
    add(snapshot,root("south-lead",6,false,"south"));
    add(snapshot,child("eighth","suite-0",8));
    add(snapshot,child("ninth","suite-1",9));
    add(snapshot,child("history","suite-0",48,true));
    snapshot.preferred = "ninth";
    return snapshot;
}

bool touches(const Bounds &bounds, V point) {
    constexpr float radius = 0.30f;
    const float top = bounds.pose.pos.y + bounds.size.y/2;
    const float bottom = bounds.pose.pos.y - bounds.size.y/2;
    if (top < 0.015f || bottom >= 1.78f) return false;
    const V local = bounds.pose.local({point.x,bounds.pose.pos.y,point.z});
    const float x = std::max(0.0f,std::abs(local.x) - bounds.size.x/2);
    const float z = std::max(0.0f,std::abs(local.z) - bounds.size.z/2);
    return x*x + z*z < radius*radius;
}

bool blocked(const Level &level, V point) {
    return std::ranges::any_of(level.solids,[&](const Bounds &wall) { return touches(wall,point); }) ||
           std::ranges::any_of(level.objects,[&](const Entity &object) {
               return object.solid && touches(object.bounds,point);
           });
}

void clearPath(const Level &level, V from, V to) {
    const int steps = std::max(1,int(std::ceil(Vector3Distance(from,to)/0.12f)));
    for (int i = 0; i <= steps; ++i) {
        assert(!blocked(level,Vector3Lerp(from,to,float(i)/steps)));
    }
}

const Destination &landmark(const Level &level, string_view title) {
    const auto entry = std::ranges::find(level.landmarks,title,&Destination::title);
    assert(entry != level.landmarks.end());
    return *entry;
}

void keyAndAddress(const Snapshot &snapshot) {
    const Level lower = buildLevel(snapshot,"lower");
    const Level upper = buildLevel(snapshot,"eighth");
    assert(lower.floor == 0 && upper.floor == 1);
    assert(lower.projectID == "north" && upper.projectID == lower.projectID);
    assert(!lower.key.empty() && upper.key != lower.key);
    assert(lower.suites.size() == 2);
    assert(lower.suites[0].address == "01A");
    assert(lower.suites[1].id == "archive" && lower.suites[1].address == "01F");
    assert(upper.suites[0].address == "02A");
    assert(upper.suites[0].banks == 1 && upper.suites[1].banks == 2);
    assert(buildLevel(snapshot,"missing").key == upper.key);
    assert(buildLevel(snapshot,"archive").key == lower.key);
    assert(buildLevel(snapshot,"suite-5").key == upper.key);

    const Level south = buildLevel(snapshot,"south-lead");
    assert(south.floor == 1 && south.projectID == "south");
    assert(south.suites.size() == 1 && south.key != upper.key);

    Snapshot changed = snapshot;
    changed.preferred = "missing";
    assert(buildLevel(changed,"missing").key == lower.key);
    changed.epoch += 10;
    changed.revision += 200;
    changed.server = "New server display name";
    changed.people[changed.byId.at("suite-0")].project = "Renamed Exchange";
    changed.people[changed.byId.at("suite-0")].address = "Supplied address";
    add(changed,root("future",12));
    const Level after = buildLevel(changed,"suite-0");
    assert(after.key == upper.key && after.project == "Renamed Exchange");
    assert(after.suites[0].address == "Supplied address");
    assert(near(after.spawn.pos,upper.spawn.pos));
    assert(near(after.suites[0].entry.pos,upper.suites[0].entry.pos));
    assert(after.accent.r == upper.accent.r && after.accent.g == upper.accent.g && after.accent.b == upper.accent.b);
    changed.serverKey = "replacement";
    assert(buildLevel(changed,"suite-0").key != upper.key);

    Snapshot uncatalogued = snapshot;
    uncatalogued.projects.clear();
    assert(buildLevel(uncatalogued,"eighth").key == upper.key);
    uncatalogued.people[uncatalogued.byId.at("suite-0")].project = "/private/floor-test";
    assert(buildLevel(uncatalogued,"suite-0").project == "Administration");

    Snapshot vacant;
    const Level empty = buildLevel(vacant,"unlisted");
    assert(empty.floor == 0 && empty.suites.empty() && !empty.key.empty() && empty.projectID.empty());
    assert(empty.key == buildLevel(vacant,{}).key);
    assert(blocked(empty,{-12,0,6}));
    assert(blocked(empty,{6,0,-12}));
    assert(blocked(empty,{12,0,6}));
    assert(!blocked(lower,{-12,0,6}));
    assert(blocked(lower,{12,0,6}));
    vacant.projects = {{"waiting","Waiting Department"}};
    const Level waiting = buildLevel(vacant,{});
    assert(waiting.projectID == "waiting" && waiting.project == "Waiting Department");
    assert(waiting.key != empty.key && waiting.suites.empty());
}

void navigation(const Level &level) {
    constexpr V locations[] = {{-12,0,6},{-12,0,-6},{-6,0,-12},{6,0,-12},{12,0,-6},{12,0,6}};
    constexpr V directions[] = {{-1,0,0},{-1,0,0},{0,0,-1},{0,0,-1},{1,0,0},{1,0,0}};
    assert(level.suites.size() == 6);
    assert(near(level.spawn.pos,landmark(level,"Atrium").eye.pos));
    assert(std::abs(level.spawn.pos.y - 1.62f) < 0.001f);
    assert(near(rotate(level.spawn.rot,front),front));
    for (int slot = 0; slot < 6; ++slot) {
        const auto &suite = level.suites[slot];
        assert(suite.slot == slot + 6);
        assert(near(suite.entry.pos,locations[slot]));
        assert(near(rotate(suite.entry.rot,front),directions[slot]));
        assert(near(rotate(suite.entry.rot,{0,0,1}),directions[slot]*-1.0f));
        assert(std::ranges::any_of(level.signs,[&](const Label &sign) {
            return sign.text.starts_with(suite.address) &&
                   near(rotate(sign.pose.rot,{0,0,1}),directions[slot]*-1.0f);
        }));

        const float side = slot < 3 ? -9.0f : 9.0f;
        const V south{side,0,10.56f};
        const V porch = suite.entry.point({0,0,3});
        clearPath(level,level.spawn.pos,south);
        clearPath(level,south,{side,0,porch.z});
        clearPath(level,{side,0,porch.z},porch);
        if (slot != 5) clearPath(level,porch,suite.entry.point({0,0,-1.15f}));
    }

    const Destination &court = landmark(level,"Courtyard");
    assert(std::abs(court.eye.pos.y - 1.62f) < 0.001f);
    assert(near(rotate(court.eye.rot,front),front));
    clearPath(level,level.spawn.pos,court.eye.pos);
    clearPath(level,{2.95f,0,3.8f},{2.95f,0,-6.8f});
    clearPath(level,{-2.95f,0,-3.0f},{-2.95f,0,-6.8f});
    for (const string_view name : {"Human Resources","Lift","Break room","Washroom"}) {
        const V eye = landmark(level,name).eye.pos;
        clearPath(level,level.spawn.pos,{eye.x,0,level.spawn.pos.z});
        clearPath(level,{eye.x,0,level.spawn.pos.z},eye);
    }
}

void courtyard(const Snapshot &snapshot) {
    auto build = [&](string project) {
        Level level;
        level.projectID = std::move(project);
        addCourtyard(level,snapshot);
        return level;
    };
    const Level court = build("north");
    const Level repeat = build("north");
    const Level other = build("south");
    assert(court.fixed.lofts.size() == repeat.fixed.lofts.size());
    int beds = 0;
    int triangles = tessellate(court.fixed).opaque.triangles();
    for (const Entity &object : court.objects) {
        const auto mesh = tessellate(object.parts);
        triangles += mesh.opaque.triangles() + mesh.glass.triangles();
        if (object.use != Use::Plant) continue;
        ++beds;
        assert(std::ranges::any_of(object.parts.lofts,[](const Loft &part) {
            return part.finish == Finish::Ceramic;
        }));
        assert(near(object.bounds.size,{1.15f,.52f,1.15f}));
        const V p = object.bounds.pose.pos;
        assert(near({std::abs(p.x),p.y,std::abs(p.z)},{4.78f,.26f,3.72f}));
        const auto leaves = std::ranges::count_if(court.fixed.lofts,[&](const Loft &part) {
            const V d = part.pose.pos-p;
            return part.finish == Finish::Grass && d.y>1.3f && d.x*d.x+d.z*d.z<2.56f;
        });
        assert(leaves >= 150);
    }
    assert(beds == 4);
    assert(triangles <= 46000);
    std::cout << "Courtyard and fixtures: " << triangles << " triangles.\n";
    const auto firstLeaf = [](const Level &level) {
        const auto leaf = std::ranges::find(level.fixed.lofts,Finish::Grass,&Loft::finish);
        assert(leaf != level.fixed.lofts.end());
        return leaf->pose.pos;
    };
    assert(near(firstLeaf(court),firstLeaf(repeat)));
    assert(!near(firstLeaf(court),firstLeaf(other)));
    assert(std::ranges::none_of(court.fixed.pieces,[](const Piece &piece) {
        return piece.shape == Shape::Sphere && piece.size.x > .25f;
    }));
}

void fixtures(const Level &level) {
    auto solidAt = [&](V point) {
        return std::ranges::any_of(level.solids,[&](const Bounds &wall) {
            const V p = wall.pose.local(point);
            return std::abs(p.x) <= wall.size.x/2 && std::abs(p.y) <= wall.size.y/2 &&
                   std::abs(p.z) <= wall.size.z/2;
        });
    };
    for (float x : {-2.64f,0.f,2.64f}) {
        assert(solidAt({x,2.965f,7.50f}));
        for (float dx : {-.93f,.93f}) assert(solidAt({x+dx,3.35f,7.50f}));
        assert(!blocked(level,{x,0,7.50f}));
    }
    for (float side : {-1.f,1.f}) {
        assert(solidAt({1.965f*side,4.76f,-5.875f}));
        assert(solidAt({4.f*side,5.04f,-5.74f}));
    }
    assert(solidAt({-3.f,5.04f,-5.44f}));
    assert(!blocked(level,{0,0,-5.66f}));
    assert(solidAt({3.21f,.72f,4.54f}));
    const auto backing = std::ranges::find_if(level.fixed.pieces,[](const Piece &p) {
        return p.finish == Finish::Enamel && p.size.x > 8.f && p.size.y > 2.7f && p.pose.pos.y > 4.f;
    });
    assert(backing != level.fixed.pieces.end());
    const V eye = backing->pose.local(level.spawn.pos);
    assert(eye.z > 0);
    assert(std::ranges::any_of(level.fixed.surfaces,[&](const Surface &surface) {
        return surface.finish == Finish::Light && surface.vertices.size() > 500 &&
               backing->pose.local(surface.vertices.front().point).z > backing->size.z/2+.15f;
    }));
    for (string_view text : {"A–B","C–D","E–F","Washroom","Break room","Lift","Human Resources"}) {
        const auto label = std::ranges::find_if(level.signs,[&](const Label &s) {
            return s.text == text && s.pose.pos.z > 7 && s.pose.pos.z < 8;
        });
        assert(label != level.signs.end() && label->size.y >= .2f);
        const bool arrival = text.find("–") != string_view::npos;
        assert((label->pose.local(level.spawn.pos).z > 0) == arrival);
        if (arrival) {
            const float distance = level.spawn.pos.z-label->pose.pos.z+.16f;
            const float projectedTop = level.spawn.pos.y+distance*(backing->size.y/2-eye.y)/(eye.z-.26f);
            assert(projectedTop < label->pose.pos.y-.315f);
        }
    }
    for (int side : {-1,1}) {
        assert(std::ranges::any_of(level.signs,[&](const Label &s) {
            return s.text == "02" && s.size.y > .45f && rotate(s.pose.rot,{0,0,1}).z*side > .99f;
        }));
    }
    for (float side : {-1.f,1.f}) {
        for (V centre : {V{0,5.065f,11.86f*side},V{11.86f*side,5.065f,0}}) {
            assert(std::ranges::any_of(level.fixed.pieces,[&](const Piece &piece) {
                return near(centre,piece.pose.pos) && piece.finish == Finish::Glass &&
                       piece.color.a < 128 && piece.size.y >= 1.9f;
            }));
        }
    }
    std::set<string> keys;
    for (const Entity &object : level.objects) assert(keys.insert(object.key).second);
    const auto panel = std::ranges::find(level.screens,Display::Directory,&Panel::content);
    const auto kiosk = std::ranges::find(level.objects,Use::Directory,&Entity::use);
    assert(panel != level.screens.end() && kiosk != level.objects.end());
    assert(panel->pose.pos.z > kiosk->bounds.pose.pos.z);
    assert(near(rotate(panel->pose.rot,{0,0,1}),{0,0,1}));
    for (const Piece &piece : kiosk->parts.pieces) {
        assert(std::abs(piece.pose.pos.x) < 1.f && std::abs(piece.pose.pos.z) < 0.26f);
    }
    assert(std::ranges::find(level.objects,Use::Intercom,&Entity::use) != level.objects.end());
    assert(std::ranges::find(level.objects,Use::Fountain,&Entity::use) != level.objects.end());
    assert(std::ranges::find(level.signs,level.project,&Label::text) != level.signs.end());
    assert(std::ranges::none_of(level.signs,[](const Label &sign) {
        return sign.text.find("/private/floor-test") != string::npos;
    }));
    assert(std::ranges::any_of(level.solids,[](const Bounds &wall) {
        return near(wall.pose.pos + V{0,wall.size.y/2,0},{0,0,0}) &&
               near(wall.size,{24,0.36f,24});
    }));
}

} // namespace

int main() {
    const Snapshot snapshot = inventory();
    keyAndAddress(snapshot);
    courtyard(snapshot);
    const Level level = buildLevel(snapshot,"suite-0");
    navigation(level);
    fixtures(level);
    std::cout << "Floor addressing and layout tests passed.\n";
}
