#include "building.hpp"
#include "monitor_arm.hpp"
#include "equipment.hpp"
#include "defibrillator.hpp"
#include "liquid.hpp"
#include "lift.hpp"
#include "sip.hpp"
#include "staff_props.hpp"
#include <atomic>
#include <chrono>
#include <climits>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <thread>

namespace office {

Typeface::~Typeface() {
    if (atlas.data) UnloadImage(atlas);
    if (font.glyphs) UnloadFontData(font.glyphs,font.glyphCount);
    if (font.recs) MemFree(font.recs);
}

Entity shortcut(Pose pose, const string &key, const string &id) {
    Entity e;
    e.key=key;
    e.use=Use::Shortcut;
    e.person=id;
    e.label="Express door";
    e.bounds={pose,{1.27f,2.38f,.16f}};
    auto &m=e.parts;
    const Color frame=rgb(0x41494b), seal=rgb(0x282b29), steel=rgb(0xbcc1bf);
    m.box({0,-.042f,-.059f},{1.102f,2.296f,.042f},seal,Finish::Rubber);
    for (float x:{-.593f,.593f})
        m.box({x,-.042f,-.028f},{.084f,2.296f,.104f},frame,Finish::Enamel,.003f);
    m.box({0,1.148f,-.028f},{1.27f,.084f,.104f},frame,Finish::Enamel,.003f);
    m.box({0,-1.187f,-.008f},{1.102f,.006f,.084f},steel,Finish::Brushed,.001f);
    for (float x:{-.593f,.593f}) {
        m.box({x,-.042f,.025f},{.014f,2.25f,.004f},steel,Finish::Brushed);
        for (float y:{-.94f,-.15f,.89f})
            m.cylinder({x*.924f,y,.013f},.011f,.105f,steel,Finish::Brushed);
    }
    m.box({0,1.116f,.048f},{1.04f,.168f,.056f},seal,Finish::Enamel,.009f);
    return e;
}

static void foldingDoor(Equipment &equipment) {
    Parts panel,lever;
    const Color steel=rgb(0xd5c4a4),seal=rgb(0x293535);
    panel.box({0,-.075f,0},{.271f,2.2f,.029f},rgb(0xba784a),Finish::Wood,.004f);
    for (float x:{-.116f,.116f})
        panel.box({x,-.075f,.016f},{.009f,2.19f,.006f},steel,Finish::Brushed);
    for (float y:{-.705f,.36f}) {
        panel.box({0,y,.016f},{.208f,.858f,.007f},rgb(0x6a432d),Finish::Wood,.003f);
        panel.box({0,y,.021f},{.188f,.836f,.008f},rgb(0xd49d69),Finish::Wood,.003f);
    }
    panel.box({0,.914f,.017f},{.222f,.156f,.008f},seal,Finish::Enamel,.003f);
    for (float y:{.877f,.914f,.951f})
        panel.box({0,y,.022f},{.175f,.009f,.004f},steel,Finish::Brushed);
    panel.box({0,-1.104f,.026f},{.264f,.128f,.009f},steel,Finish::Brushed);
    lever.rod({0,0,0},{0,0,.009f},.036f,seal,Finish::Rubber,24);
    lever.rod({0,0,.009f},{0,0,.053f},.014f,steel,Finish::Brushed,16);
    lever.box({-.057f,0,.054f},{.148f,.026f,.027f},steel,Finish::Brushed,.006f);
    lever.box({-.122f,0,.04f},{.021f,.026f,.04f},steel,Finish::Brushed,.005f);
    equipment.fold=tessellate(panel);
    equipment.lever=tessellate(lever);
}

void Floor::track(int index) {
    const auto &e=level.objects[index];
    if (e.key=="race.chair") raceChair=index;
    if (e.mass>0) {
        movable.push_back(index);
        visibility.movingRadius=std::max(visibility.movingRadius,objectRadius(e));
    }
    if (e.use==Use::Shortcut && physics.present(index)) shortcuts.push_back(index);
    switch (e.use) {
        case Use::Clock: case Use::Door: case Use::Shortcut: case Use::Radio: case Use::Fan:
        case Use::Toilet: case Use::Sink: case Use::Fountain: case Use::Dryer:
            activeObjects.push_back(index);
            break;
        default: break;
    }
}

void Floor::resumeVisit(Floor &previous) {
    // The builder can insert desks before a visitor. Only the session ID survives that change.
    const auto resume=[&](int from,int to) {
        auto &body=staff[to];
        body=std::move(previous.staff[from]);
        body.detour.reset();
        body.bones=previous.physics.pose(from);
        physics.staff(to,body.bones,body.sizes);
        if (previous.physics.fallen(from)) physics.topple(to,Chest,{});
    };
    for (const auto &id:guests) {
        const auto *source=previous.station(id);
        if (source && source->guest) resume(int(previous.stationIndex.at(id)),int(stationIndex.at(id)));
    }
    bench=std::move(previous.bench);
    const int next=grumbo.index;
    grumbo=previous.grumbo;
    grumbo.index=next;
    grumbo.cancelCart();
    resume(previous.grumbo.index,next);
}

SavedFloor Floor::save() const {
    SavedFloor out{level.key,{},incidents,lights};
    for (size_t i=0;i<objects.size();++i) {
        const auto &s=objects[i];
        const auto &e=level.objects[i];
        bool removed=!physics.present(int(i));
        if (removed && (!s.prop.empty() || !s.target.empty())) continue;
        if (e.use==Use::Lift || e.key.empty() || (!removed && !s.changed && !s.switched && s.prop.empty() && s.target.empty())) continue;
        Pose p=(removed || e.use==Use::Door || e.use==Use::Clock) ? s.home : physics.object(int(i));
        if (!removed && e.use==Use::Seat && !e.person.empty()) {
            const auto owner=stationIndex.find(e.person);
            if (owner!=stationIndex.end() && owner->second<staff.size()) {
                const float travel=staff[owner->second].chairOffset;
                if (travel>0 && Vector3DistanceSqr(p.pos,s.home.point({0,0,travel}))<.0009f) p=s.home;
            }
        }
        out.changes.push_back({e.key,s.prop,s.target,p,removed,e.use!=Use::Shortcut && s.switched});
    }
    return out;
}

namespace {
uint64_t layout(const Snapshot &s, const string &focus) {
    auto p=s.find(focus);
    if (!p) p=s.find(s.preferred);
    if (!p && !s.order.empty()) p=s.find(s.order[0]);
    if (p && !p->parent.empty() && s.find(p->root)) p=s.find(p->root);
    uint64_t value=stableHash(s.serverKey);
    auto mix=[&](uint64_t v) { value=(value^v)*1099511628211ull; };
    if (p) { mix(stableHash(p->department())); mix(p->floorIndex()); }
    // Addresses supply the order. Event arrival and activity timestamps cannot rebuild the room.
    vector<const Person*> placed;
    for (const auto &row:s.people) {
        if (!row.parent.empty() && (row.desk<1 || row.archived)) continue;
        if (p && (p->department()!=row.department() || p->floorIndex()!=row.floorIndex())) continue;
        placed.push_back(&row);
    }
    std::sort(placed.begin(),placed.end(),[](auto a,auto b) { return a->id<b->id; });
    for (auto v:placed) {
        mix(stableHash(v->id)); mix(v->slot); mix(v->desk); mix(v->archived);
        mix(stableHash(v->title)); mix(stableHash(v->project)); mix(stableHash(v->address));
    }
    return value?value:1;
}

vector<Block> blocks(Parts &parts) {
    struct Group {
        Parts shapes;
        V lo{1e6f,1e6f,1e6f},hi{-1e6f,-1e6f,-1e6f};
    };
    std::map<std::pair<int,int>, Group> groups;
    for (const auto &part:parts.pieces) {
        V pos=part.pose.pos;
        auto &g=groups[{int(std::floor(pos.x*.2f)),int(std::floor(pos.z*.2f))}];
        g.shapes.pieces.push_back(part);
        const float radius=Vector3Length(part.size)*.5f;
        V d{radius,radius,radius};
        g.lo=Vector3Min(g.lo,pos-d);
        g.hi=Vector3Max(g.hi,pos+d);
    }
    for (const auto &loft:parts.lofts) {
        V pos=loft.pose.pos;
        auto &g=groups[{int(std::floor(pos.x*.2f)),int(std::floor(pos.z*.2f))}];
        g.shapes.lofts.push_back(loft);
        for (auto r:loft.rings) {
            V centre=loft.pose.point({r.x,r.y,r.z});
            float radius=std::hypot(r.radiusX,r.radiusZ);
            V d{radius,radius,radius};
            g.lo=Vector3Min(g.lo,centre-d);
            g.hi=Vector3Max(g.hi,centre+d);
        }
    }
    for (auto &surface:parts.surfaces) {
        if (surface.vertices.empty()) continue;
        V pos=surface.vertices.front().point;
        auto &g=groups[{int(std::floor(pos.x*.2f)),int(std::floor(pos.z*.2f))}];
        for (const auto &vertex:surface.vertices) {
            g.lo=Vector3Min(g.lo,vertex.point);
            g.hi=Vector3Max(g.hi,vertex.point);
        }
        g.shapes.surfaces.push_back(std::move(surface));
    }
    for (const auto &mark:parts.marks) {
        V pos=mark.pose.pos;
        auto &g=groups[{int(std::floor(pos.x*.2f)),int(std::floor(pos.z*.2f))}];
        g.shapes.marks.push_back(mark);
        V d{mark.size.x,mark.size.y,mark.size.x};
        g.lo=Vector3Min(g.lo,pos-d);
        g.hi=Vector3Max(g.hi,pos+d);
    }
    parts={};
    vector<Block> result;
    for (auto &[key,g]:groups)
        result.push_back({(g.lo+g.hi)*.5f,Vector3Distance(g.lo,g.hi)*.5f,tessellate(g.shapes)});
    return result;
}

std::unique_ptr<Prepared> prepareLevel(const Job &job, Store &store, uint64_t signature,
                                       const std::array<V,BoneCount> &grumboSizes) {
    auto p=std::make_unique<Prepared>();
    p->ticket=job.ticket;
    p->revision=job.state->revision;
    p->floor=std::make_unique<Floor>();
    auto &floor=*p->floor;
    floor.signature=signature;
    auto &level=floor.level;
    level=buildLevel(*job.state,job.target);
    for (const string &id:job.delivery.guests) {
        if (std::ranges::find(level.stations,id,&Station::id)!=level.stations.end()) continue;
        const auto *guest=job.state->find(id);
        if (!guest || guest->archived) throw std::runtime_error("A passenger left the office.");
        const Pose lobby{lift::sill(lift::Deck::Staff)+V{.81f,0,-1.34f},ry(.54f)};
        level.stations.push_back({id,lobby,-1,lobby.at({0,1.62f,1.38f}),true});
        floor.guests.push_back(id);
    }
    floor.indexDesks();
    p->lighting=bakeLighting(level);
    auto stored=store.read(level.key);
    floor.incidents=stored.incidents;
    floor.lights=stored.lights;
    std::unordered_map<string,size_t> keys;
    for (size_t i=0;i<level.objects.size();++i) {
        auto &object=level.objects[i];
        if (!object.key.empty()) keys.emplace(object.key,i);
        floor.objects.push_back({{},{},false,false,object.bounds.pose});
    }
    vector<size_t> removals;
    vector<std::pair<size_t,Pose>> moved;
    const size_t fixtures=level.objects.size();
    for (auto &c:stored.changes) {
        if (c.key.empty()) continue;
        auto it=keys.find(c.key);
        if (it==keys.end()) {
            if (c.removed) continue;
            if (!c.target.empty()) level.add(shortcut(c.pose,c.key,c.target));
            else {
                auto item=makeFurniture(c.prop,c.key,c.pose);
                if (item.mass<=0) continue;
                level.add(std::move(item));
            }
            floor.objects.push_back({c.prop,c.target,c.target.empty() && c.switched,true,c.pose});
            keys[c.key]=floor.objects.size()-1;
        } else {
            auto &state=floor.objects[it->second];
            auto &object=level.objects[it->second];
            if (object.use==Use::Lift) continue;
            if (c.removed) removals.push_back(it->second);
            else if (object.mass>0) moved.emplace_back(it->second,c.pose);
            state.changed=true;
            state.switched=c.switched;
        }
    }
    if (!job.delivery.cargo.empty()) {
        if (level.objects.size()-fixtures+job.delivery.cargo.size()>384)
            throw std::runtime_error("The destination floor has reached its furniture allowance.");
        floor.incoming=int(level.objects.size());
        int serial=0;
        for (const auto &c:job.delivery.cargo) {
            string key;
            do { key="added/"+std::to_string(++serial); } while (keys.contains(key));
            auto item=makeFurniture(c.prop,key,c.pose);
            if (item.mass<=0) throw std::runtime_error("Unknown cargo in the lift.");
            level.add(std::move(item));
            floor.objects.push_back({c.prop,{},c.switched,true,c.pose});
        }
    }
    floor.physics.reset(level);
    // The contact filter needs the assigned chair's home, even when the last visit ended with a fall.
    for (const auto &[index,pose]:moved) {
        floor.physics.moveObject(int(index),pose);
        level.objects[index].bounds.pose=pose;
    }
    for (auto index:removals) floor.physics.removeObject(int(index));
    p->fixed=blocks(level.fixed);
    auto &index=floor.visibility;
    index.indexWalls(level);
    for (size_t i=0;i<p->fixed.size();++i)
        index.fixed.add(p->fixed[i].centre,p->fixed[i].radius,int(i));
    for (size_t i=0;i<level.signs.size();++i)
        index.signs.add(level.signs[i].pose.pos,panelRadius(level.signs[i].size),int(i));
    for (size_t i=0;i<level.clocks.size();++i)
        index.clocks.add(level.clocks[i].pos,panelRadius({.48f,.48f}),int(i));
    for (size_t i=0;i<level.screens.size();++i)
        index.screens.add(level.screens[i].pose.pos,panelRadius(level.screens[i].size)+
                          (level.screens[i].content==Display::Command ? .62f : 0),int(i));
    p->objects.reserve(level.objects.size());
    for (size_t i=0;i<level.objects.size();++i) {
        auto &e=level.objects[i];
        floor.track(int(i));
        if (e.mass<=0 && e.use!=Use::Shortcut && floor.physics.present(int(i))) {
            const float swing=e.use==Use::Clock ? clockTravel :
                              e.use==Use::Door || e.use==Use::Lift ? e.bounds.size.x :
                              e.use==Use::Command || e.use==Use::Throne ? 1.5f : 0;
            index.objects.add(e.bounds.pose.pos,objectRadius(e)+swing,int(i));
        }
        p->objects.push_back(tessellate(e.parts));
        e.parts={};
    }
    for (size_t i=0;i<level.stations.size();++i) {
        const auto &station=level.stations[i];
        // Include the aisle turn (2.3 m from the seat), hip height and sway.
        index.staff.add(station.seat.pos,3.f,int(i));
        const auto *person=job.state->find(station.id);
        if (!person) throw std::runtime_error("The floor assigned an unknown employee.");
        auto model=makeStaff(*person);
        p->staff.push_back(bindSkin(model));
        auto &employee=floor.staff.emplace_back();
        employee.sizes=model.sizes;
        employee.last=person->duty;
        employee.stand=person->duty==Duty::Permission ? 1.f : 0.f;
        employee.bones=animate(*person,station.seat,0,employee.stand,0,0);
        floor.physics.staff(int(i),employee.bones,employee.sizes);
    }
    floor.grumbo.start(floor,grumboSizes);
    for (auto *tree:{&index.fixed,&index.objects,&index.staff,&index.signs,&index.clocks,&index.screens})
        tree->build();
    return p;
}

Image surfaceAtlas(bool normals) {
    constexpr int size=1024;
    constexpr const char *names[]={"blue_metal_plate","cotton_jersey","brown_leather","denim_fabric_04",
                                   "painted_plaster_wall","poly_wool_herringbone","white_oak_veneer","terrazzo_tiles"};
    Image out{4*size,2*size,{}};
    out.rgba.resize(size_t(out.width)*out.height*4);
    for (int i=0;i<8;++i) {
        string path=string(SA_ASSET_DIRECTORY)+"/"+names[i]+(normals ? "-nor_gl.jpg" : ".jpg");
        ::Image tile=LoadImage(path.c_str());
        if (!tile.data || tile.width!=size || tile.height<1) {
            if (tile.data) UnloadImage(tile);
            throw std::runtime_error("Cannot load surface map: "+path);
        }
        if (tile.height!=size) ImageResize(&tile,size,size);
        ImageFormat(&tile,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        for (int y=0;y<size;++y) {
            auto *to=out.rgba.data()+4*((y+(i/4)*size)*out.width+(i%4)*size);
            std::memcpy(to,static_cast<unsigned char*>(tile.data)+4*size*y,4*size);
        }
        UnloadImage(tile);
    }
    return out;
}

Image picture(const char *path,bool premultiply=false) {
    ::Image image=LoadImage(path);
    if (!image.data) throw std::runtime_error(string("Cannot read ")+path);
    ImageFormat(&image,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    if (premultiply) ImageAlphaPremultiply(&image);
    const auto *data=static_cast<unsigned char *>(image.data);
    Image result{image.width,image.height,{data,data+size_t(image.width)*image.height*4}};
    UnloadImage(image);
    return result;
}

std::unique_ptr<Artwork> loadArtwork() {
    auto result=std::make_unique<Artwork>();
    result->froment=picture(SA_ASSET_DIRECTORY "/froment.png");
    result->neon=picture(SA_ASSET_DIRECTORY "/neon.png");
    result->icon=picture(SA_ASSET_DIRECTORY "/superadmin.png");
    result->panorama=picture(SA_ASSET_DIRECTORY "/panorama.jpg");
    result->actions=picture(SA_ASSET_DIRECTORY "/actions.png");
    result->models=picture(SA_ASSET_DIRECTORY "/models.png");
    for (size_t i=0;i<pictureFiles.size();++i)
        result->pictures[i]=picture((string(SA_ASSET_DIRECTORY "/")+pictureFiles[i]).c_str());
    const char *names[]={"DejaVuSans.ttf","DejaVuSansCondensed-Bold.ttf","DejaVuSansMono.ttf"};
    vector<int> codes;
    for (auto [first,last]:{std::pair{32,126},{160,383},{0x391,0x3a1},{0x3a3,0x3c9},{0x400,0x45f},{0x2010,0x2023},
                           {0x2190,0x2199},{0x25a0,0x25ff}})
        for (int c=first;c<=last;++c) codes.push_back(c);
    for (int c:{0x2026,0x20ac,0x2212,0x221e,0x26a0,0x2713,0x2715,0x2717,0x202f,0x2500}) codes.push_back(c);
    for (int i=0;i<3;++i) {
        const string path=string(SA_FONT_DIRECTORY)+"/"+names[i];
        int size=0;
        std::unique_ptr<unsigned char,decltype(&UnloadFileData)> data(LoadFileData(path.c_str(),&size),UnloadFileData);
        if (!data || size<=0) throw std::runtime_error("Cannot load the office typefaces. Check the game installation.");
        auto &face=result->fonts[i];
        auto &font=face.font;
        font.baseSize=i==1 ? 50 : 38;
        font.glyphPadding=4;
        font.glyphs=LoadFontData(data.get(),size,font.baseSize,codes.data(),int(codes.size()),FONT_DEFAULT,&font.glyphCount);
        if (!font.glyphs) throw std::runtime_error("Cannot read the office typefaces.");
        face.atlas=GenImageFontAtlas(font.glyphs,&font.recs,font.glyphCount,font.baseSize,font.glyphPadding,0);
        if (!face.atlas.data || !font.recs) throw std::runtime_error("Cannot prepare the office typefaces.");
    }
    return result;
}

std::unique_ptr<Resources> loadResources(Store &store) {
    auto result=std::make_unique<Resources>();
    result->surfaces[0]=surfaceAtlas(false);
    result->surfaces[1]=surfaceAtlas(true);
    for (size_t i=0;i<handFiles.size();++i) {
        const auto path=string(SA_ASSET_DIRECTORY "/")+handFiles[i];
        result->hands[i]=picture(path.c_str(),true);
    }
    result->settings=store.settings();
    auto &equipment=result->equipment;
    const auto caretaker=makeGrumbo();
    equipment.grumboSizes=caretaker.sizes;
    equipment.grumbo=bindSkin(caretaker);
    for (auto job:{Errand::Mop,Errand::Collect,Errand::Deliver,Errand::Coffee})
        equipment.burdens[size_t(job)]=tessellate(makeBurden(job));
    for (auto prop:{StaffProp::RequestClipboard,StaffProp::Report})
        equipment.staffProps[size_t(prop)]=tessellate(makeStaffProp(prop));
    auto actor=avatar::build();
    for (size_t i=0;i<actor.size();++i) equipment.avatar[i]=tessellate(actor[i]);
    for (int i=0;i<2;++i) equipment.paddles[i]=tessellate(makePaddle(i==1));
    for (int i=0;i<int(Tool::Count);++i) {
        if (sandboxWeapon(Tool(i))) {
            Parts body,slide;
            const auto pose=equipment::viewFrame(Tool(i));
            body.add(equipment::sandboxBody(Tool(i)),pose);
            slide.add(equipment::sandboxSlide(Tool(i)),pose);
            equipment.tools[i]=tessellate(body);
            equipment.slides[i-int(Tool::Shotgun)]=tessellate(slide);
            continue;
        }
        if (Tool(i)!=Tool::Coffee) equipment.tools[i]=tessellate(makeTool(Tool(i),true));
    }
    Parts cup, stamp;
    cup.add(equipment::emptyCup(),equipment::viewFrame(Tool::Coffee));
    stamp.add(equipment::stamp(true),equipment::viewFrame(Tool::Baton));
    equipment.tools[int(Tool::Coffee)]=tessellate(cup);
    equipment.approved=tessellate(stamp);
    equipment.liquid=liquid::mesh();
    for (const auto &name:printNames()) {
        auto e=makeProp(name,"",{});
        equipment.props[name]=tessellate(e.parts);
        if (e.use!=Use::Seat) e.parts={};
        result->catalog.emplace(name,std::move(e));
    }
    equipment.door=tessellate(shortcut({},"","").parts);
    equipment.pendulum=tessellate(pendulum());
    foldingDoor(equipment);
    equipment.arm=tessellate(armSleeve());
    equipment.column=tessellate(seatColumn());
    for (int side:{0,1}) equipment.stands[side]=tessellate(monitorStand(side*4));
    return result;
}

void saveCapture(Capture &c) {
    std::filesystem::create_directories(std::filesystem::path(c.path).parent_path());
    if (c.w<1 || c.h<1 || c.rgba.size()!=size_t(c.w)*c.h*4)
        throw std::runtime_error("Invalid capture dimensions.");
    ::Image image{c.rgba.data(),c.w,c.h,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    if (!ExportImage(image,c.path.c_str())) throw std::runtime_error("Could not save a capture to "+c.path);
}
} // namespace

struct Builder::Impl {
    bool ephemeral;
    std::mutex mutex;
    std::condition_variable cv;
    bool stopping=false, active=true;
    std::optional<Job> next;
    std::optional<Settings> settings;
    std::unordered_map<string,SavedFloor> saves;
    std::unordered_map<string,Safety> incidents;
    std::deque<Capture> images;
    vector<std::unique_ptr<Floor>> discarded;
    std::unique_ptr<Prepared> prepared;
    std::unique_ptr<Artwork> lettering;
    std::unique_ptr<Resources> startup;
    std::atomic<WallTime> local{};
    std::atomic<int64_t> secondsSinceEpoch{};
    string problem;
    std::thread thread;

    explicit Impl(bool local):ephemeral(local),thread([this]{ work(); }) {}
    ~Impl() {
        { std::lock_guard lock(mutex); stopping=true; next.reset(); }
        cv.notify_one();
        thread.join();
    }
    bool idle() const { return !next && !settings && saves.empty() && incidents.empty() && images.empty() && discarded.empty(); }
    void work() {
        try {
            auto art=loadArtwork();
            {
                std::lock_guard lock(mutex);
                lettering=std::move(art);
            }
            Store store(ephemeral);
            // All floors share a board. Only the game changes it after publication.
            std::unordered_map<string,std::shared_ptr<Safety>> boards;
            auto check=[&]() {
                if (auto message=store.lastError();!message.empty()) {
                    std::lock_guard done(mutex);
                    problem=message;
                }
            };
            auto resources=loadResources(store);
            const auto grumboSizes=resources->equipment.grumboSizes;
            check();
            local.store(localClock());
            {
                std::lock_guard lock(mutex);
                startup=std::move(resources);
            }
            while (true) {
                using namespace std::chrono;
                const auto now=floor<seconds>(system_clock::now());
                secondsSinceEpoch.store(now.time_since_epoch().count());
                const auto nextSecond=now+seconds(1);
                local.store(localClock());
                std::unique_lock lock(mutex);
                active=false;
                if (!cv.wait_until(lock,nextSecond,[this]{ return stopping || !idle(); })) continue;
                if (stopping && idle()) break;
                active=true;
                auto toSave=std::move(saves); saves.clear();
                auto resets=std::move(incidents); incidents.clear();
                auto prefs=std::exchange(settings,{});
                auto job=std::exchange(next,{});
                auto trash=std::move(discarded); discarded.clear();
                auto output=std::move(images); images.clear();
                lock.unlock();
                try {
                    if (prefs) { store.saveSettings(*prefs); check(); }
                    for (auto &[key,record]:resets) { store.saveSafety(record); check(); }
                    if (!toSave.empty()) { store.saveAll(toSave); check(); }
                    for (auto &c:output) saveCapture(c);
                    if (job) {
                        const auto signature=layout(*job->state,job->target);
                        if (job->force || signature!=job->signature) {
                            auto built=prepareLevel(*job,store,signature,grumboSizes);
                            const auto &s=*job->state;
                            auto key=s.serverKey.empty() ? s.server : s.serverKey;
                            auto &board=boards[key];
                            if (!board) {
                                board=std::make_shared<Safety>(store.safety(key,secondsSinceEpoch.load(),s.training));
                            }
                            built->floor->safety=board;
                            std::lock_guard done(mutex);
                            if (!stopping) prepared.swap(built);
                        }
                    }
                    check();
                } catch (const std::exception &e) {
                    std::lock_guard done(mutex);
                    problem=e.what();
                }
            }
        } catch (const std::exception &e) {
            std::lock_guard lock(mutex);
            problem=e.what();
            active=false;
        }
    }
};

Builder::Builder(bool ephemeral) : impl(std::make_unique<Impl>(ephemeral)) {}
Builder::~Builder()=default;
WallTime Builder::wallTime() const { return impl->local.load(); }
int64_t Builder::unixSeconds() const { return impl->secondsSinceEpoch.load(); }
void Builder::incident(Floor &floor) {
    auto &record=*floor.safety;
    if (floor.incidents<INT_MAX) ++floor.incidents;
    const auto now=unixSeconds();
    if (record.since==now) return;
    record.incident(now);
    std::lock_guard lock(impl->mutex);
    impl->incidents.insert_or_assign(record.building,record);
    impl->cv.notify_one();
}
std::unique_ptr<Artwork> Builder::artwork() {
    std::lock_guard lock(impl->mutex);
    return std::move(impl->lettering);
}
std::unique_ptr<Resources> Builder::resources() {
    std::lock_guard lock(impl->mutex);
    return std::move(impl->startup);
}
std::unique_ptr<Prepared> Builder::ready() {
    std::lock_guard lock(impl->mutex);
    return std::move(impl->prepared);
}
void Builder::prepare(Job job) {
    std::lock_guard lock(impl->mutex);
    impl->next=std::move(job);
    impl->cv.notify_one();
}
void Builder::save(SavedFloor floor,std::optional<SavedFloor> landing) {
    std::lock_guard lock(impl->mutex);
    impl->saves.insert_or_assign(floor.key,std::move(floor));
    if (landing) impl->saves.insert_or_assign(landing->key,std::move(*landing));
    impl->cv.notify_one();
}
void Builder::save(Settings settings) {
    std::lock_guard lock(impl->mutex);
    impl->settings=settings;
    impl->cv.notify_one();
}
void Builder::discard(std::unique_ptr<Floor> floor) {
    std::lock_guard lock(impl->mutex);
    impl->discarded.push_back(std::move(floor));
    impl->cv.notify_one();
}
void Builder::capture(Capture image) {
    std::lock_guard lock(impl->mutex);
    impl->images.push_back(std::move(image));
    impl->cv.notify_one();
}
bool Builder::flushed() const {
    std::lock_guard lock(impl->mutex);
    return !impl->active && !impl->prepared && impl->idle();
}
string Builder::error() {
    std::lock_guard lock(impl->mutex);
    return std::exchange(impl->problem,{});
}
} // namespace office
