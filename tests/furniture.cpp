#include "scene.hpp"

#include <cassert>
#include <set>

using namespace office;

namespace {

void samePose(Pose a, Pose b) {
    assert(a.pos.x==b.pos.x && a.pos.y==b.pos.y && a.pos.z==b.pos.z);
    assert(a.rot.x==b.rot.x && a.rot.y==b.rot.y && a.rot.z==b.rot.z && a.rot.w==b.rot.w);
}

void sameMesh(const MeshData &a, const MeshData &b) {
    assert(a.vertices==b.vertices && a.normals==b.normals && a.colors==b.colors);
    assert(a.uv==b.uv && a.edges==b.edges);
}

void roundTrip(const Entity &source) {
    assert(!source.model.empty() && source.model.size()<=128);
    assert(source.model.find("private")==string::npos);
    const Pose centre{{-2.37f,1.9f,8.35f},compose(rx(.83f),rz(-.49f))};
    const string key = "cargo/7:foreign/suite:chair:0";
    const Entity copy = makeFurniture(source.model,key,centre);
    assert(copy.key==key && copy.model==source.model && copy.person.empty());
    assert(copy.label==source.label && copy.use==source.use && copy.value==source.value);
    assert(copy.mass==source.mass && copy.mass>0 && copy.solid==source.solid);
    assert(copy.contactFinish()==source.contactFinish());
    samePose(copy.bounds.pose,centre);
    const V a = source.bounds.size, b = copy.bounds.size;
    assert(a.x==b.x && a.y==b.y && a.z==b.z);
    const Geometry before = tessellate(source.parts), after = tessellate(copy.parts);
    sameMesh(before.opaque,after.opaque);
    sameMesh(before.glass,after.glass);
    assert(before.marks.size()==after.marks.size());
    for (size_t i=0; i<before.marks.size(); ++i) {
        const auto &left = before.marks[i], &right = after.marks[i];
        samePose(left.pose,right.pose);
        assert(left.text==right.text && left.face==right.face && left.design==right.design);
        assert(left.size.x==right.size.x && left.size.y==right.size.y);
    }
}

void suites() {
    std::set<string> chairs, sofas;
    for (int i=0; i<4; ++i) {
        Snapshot state;
        Person &lead = state.people.emplace_back();
        lead.id = "private/id:"+std::to_string(i);
        lead.title = "private title";
        lead.desk = 0;
        Level level;
        addOffice(level,state,{lead.id,"A01",{{2,0,-1},ry(.91f)}});
        int count = 0;
        for (const Entity &object : level.objects) {
            if (object.mass<=0) continue;
            roundTrip(object);
            ++count;
            if (object.label=="Task chair") chairs.insert(object.model);
            if (object.label=="Visitor sofa") sofas.insert(object.model);
            if (object.use==Use::Coffee) assert(object.model=="Coffee mug");
        }
        assert(count==9);
    }
    assert(chairs.size()==4 && sofas.size()==4);
}

void cafe() {
    Level level;
    addAmenities(level,{});
    std::set<string> keys, models;
    for (const Entity &object : level.objects) {
        if (!object.key.starts_with("amenities.break.chair.")) continue;
        assert(keys.insert(object.key).second);
        models.insert(object.model);
        assert(object.mass==4 && object.use==Use::Seat);
        roundTrip(object);
    }
    assert(keys.size()==4 && models.size()==2);
}

void reject(string_view model) {
    const Entity bad = makeFurniture(model,"suite:table",{});
    assert(bad.mass==0 && bad.key.empty() && bad.model.empty() && bad.label.empty());
    assert(bad.parts.pieces.empty() && bad.parts.lofts.empty() && bad.use==Use::None);
}

} // namespace

int main() {
    suites();
    cafe();
    for (const auto &name : propNames()) roundTrip(makeProp(name,"source",{}));
    for (const char *model : {"","unknown","suite:chair:4","suite:chair:01","suite:sofa:-1",
                              "suite:table:0","cafe:chair:2","plant:desk:","plant:front: 1",
                              "plant:rear:4294967296","plant:cabinet:2/3","plant:other:1"})
        reject(model);
    reject(string_view("suite:chair:1\0x",15));
    reject(string(129,'x'));
}
