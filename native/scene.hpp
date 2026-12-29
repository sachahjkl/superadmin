#pragma once

#include "office.hpp"
#include <raylib.h>
#include <raymath.h>
#include <cmath>
#include <utility>

namespace office {

using V = Vector3;
using Q = Quaternion;
constexpr Q identity{0,0,0,1};
constexpr V up{0,1,0};
constexpr V front{0,0,-1};
constexpr Color rgb(unsigned value, unsigned char alpha = 255) {
    return Color{(unsigned char)(value>>16), (unsigned char)(value>>8), (unsigned char)value, alpha};
}

inline Q rx(float angle) { return QuaternionFromAxisAngle({1,0,0},angle); }
inline Q ry(float angle) { return QuaternionFromAxisAngle({0,1,0},angle); }
inline Q rz(float angle) { return QuaternionFromAxisAngle({0,0,1},angle); }
inline Q compose(Q a, Q b) { return QuaternionMultiply(a,b); }
inline V rotate(Q q, V v) { return Vector3RotateByQuaternion(v,q); }

// Local -Z is forward. A label faces local +Z, toward a reader looking forward.
struct Pose {
    V pos{};
    Q rot = identity;
    V point(V v) const { return pos + rotate(rot,v); }
    V local(V v) const { return rotate(QuaternionInvert(rot),v-pos); }
    Pose at(V v, Q q = identity) const { return {point(v),compose(rot,q)}; }
    Pose operator*(const Pose &p) const { return at(p.pos,p.rot); }
};

struct Bounds { Pose pose; V size; };
enum class Finish {
    Matte, Plaster, Concrete, Carpet, Tile, Wood, Metal, Cloth, Plastic, Rubber,
    Paper, Glass, Light, Grass, Stone, Brushed, Water, Brick, Ceiling,
    Enamel, Gunmetal, Leather, Canvas, Tape, Patina, Bakelite, Ceramic, Chrome, Ink, Skin, Denim, Window,
    Pearl, Onyx
};
enum class Shape { Box, Cylinder, Sphere };
struct Piece {
    Pose pose;
    V size;
    Color color;
    Finish finish = Finish::Matte;
    Shape shape = Shape::Box;
    float bevel = 0, topRatio = 1;
    int sides = 12;
};

struct Ring {
    float y, radiusX, radiusZ, x = 0, z = 0, turn = 0;
};
struct Loft {
    Pose pose;
    vector<Ring> rings;
    Color color;
    Finish finish;
    int sides;
    float exponent;
    enum End { Closed, Bottom, Top } open = Closed;
};
void joinContours(Loft &upper,float topLength,Loft &lower,float bottomLength);
struct SurfaceVertex {
    V point, normal;
    Color color;
    float parentWeight = 0;
};
struct Surface {
    vector<SurfaceVertex> vertices;
    vector<unsigned short> indices;
    Finish finish = Finish::Matte;
};
inline constexpr int posterCount = 4;
struct Imprint {
    Pose pose;
    Vector2 size;
    string text;
    Color color;
    bool mono;
    float radius = 0, taper = 0;
    enum class Face { Text, Print, Neon, Halo, Notice, Poster, Rug, Founder, Landscape, YellowKing } face = Face::Text;
    int design = 0;
};
struct Parts {
    vector<Piece> pieces;
    vector<Loft> lofts;
    vector<Imprint> marks;
    vector<Surface> surfaces;
    // Cross sections follow local +Y. Exponent 1 gives ellipses, .35 gives a machined rectangular section.
    void loft(Pose frame, vector<Ring> rings, Color c, Finish f, int sides = 24, float exponent = .74f) {
        lofts.push_back({frame,std::move(rings),c,f,sides,exponent});
    }
    void mark(Pose frame, Vector2 size, string text, Color c, bool mono=false) {
        marks.push_back({frame,size,std::move(text),c,mono});
    }
    void froment(Pose face, float width) {
        marks.push_back({face,{width,width*340/1033},"Froment Software",WHITE,false,0,0,Imprint::Face::Print});
    }
    void froment(Pose centre, float radius, float taper) {
        froment(centre,radius*1.77f);
        marks.back().radius=radius;
        marks.back().taper=taper;
    }
    void box(V p, V size, Color c, Finish f = Finish::Matte, float bevel = 0, Q rot = identity) {
        pieces.push_back({{p,rot},size,c,f,Shape::Box,bevel});
    }
    void ball(V p, V size, Color c, Finish f = Finish::Matte, Q rot = identity, int sides = 12) {
        pieces.push_back({{p,rot},size,c,f,Shape::Sphere,0,1,sides});
    }
    void cylinder(V p, float radius, float height, Color c, Finish f = Finish::Matte,
                  Q rot = identity, int sides = 12, float topRatio = 1) {
        pieces.push_back({{p,rot},{radius*2,height,radius*2},c,f,Shape::Cylinder,0,topRatio,sides});
    }
    void rod(V from, V to, float radius, Color c, Finish f = Finish::Matte, int sides = 8, float topRatio = 1) {
        V d = to-from;
        if (Vector3LengthSqr(d) < 1e-10f) return;
        Q q = Vector3Normalize(d).y < -0.99999f ? rx(PI) : QuaternionFromVector3ToVector3(up,Vector3Normalize(d));
        cylinder((from+to)*0.5f,radius,Vector3Length(d),c,f,q,sides,topRatio);
    }
    void companySign(Pose frame, float width) {
        const float height=width*.356f;
        const float thick=std::min(.062f,width*.018f);
        const Color steel=rgb(0x9ca5a3);
        box(frame.point({0,0,-thick*.60f}),{width*.984f,height*.962f,thick},steel,Finish::Brushed,thick*.08f,frame.rot);
        box(frame.pos,{width,height,thick},rgb(0x172630),Finish::Enamel,thick*.1f,frame.rot);
        froment(frame.at({0,0,thick*.56f}),width*.895f);
        marks.back().face=Imprint::Face::Neon;
        for (float x:{-.467f,.467f}) for (float y:{-.41f,.41f})
            cylinder(frame.point({width*x,height*y,thick*.5f}),thick*.33f,thick*.2f,steel,
                     Finish::Brushed,compose(frame.rot,rx(PI*.5f)),12);
    }
    void add(const Parts &other, Pose frame = {}) {
        pieces.reserve(pieces.size() + other.pieces.size());
        for (auto part : other.pieces) {
            part.pose = frame * part.pose;
            pieces.push_back(part);
        }
        for (auto loft : other.lofts) {
            loft.pose = frame * loft.pose;
            lofts.push_back(std::move(loft));
        }
        for (auto mark : other.marks) {
            mark.pose = frame * mark.pose;
            marks.push_back(std::move(mark));
        }
        for (auto surface : other.surfaces) {
            for (auto &vertex : surface.vertices) {
                vertex.point = frame.point(vertex.point);
                vertex.normal = rotate(frame.rot,vertex.normal);
            }
            surfaces.push_back(std::move(surface));
        }
    }
};

enum class Tool {
    Hands, Pistol, Grab, Door, Clipboard, Coffee, Baton, Shotgun, Cannon,
    Stapler, Band, Plane, Extinguisher, Count
};
inline constexpr int numberedTools = int(Tool::Stapler);
constexpr bool officeToy(Tool tool) { return tool >= Tool::Stapler && tool < Tool::Count; }
constexpr bool sandboxWeapon(Tool tool) { return tool==Tool::Shotgun || tool==Tool::Cannon; }
constexpr bool hasSights(Tool tool) { return tool==Tool::Pistol || sandboxWeapon(tool); }
inline const char *toolName(Tool tool) {
    constexpr const char *names[] = {
        "Hands","Service pistol","Winch","Label maker","Clipboard","Coffee","Rubber stamp","Pump shotgun","Impulse cannon",
        "Stapler","Rubber bands","Paper plane","Extinguisher"
    };
    static_assert(std::size(names)==int(Tool::Count));
    return names[std::clamp(int(tool),0,int(Tool::Count)-1)];
}

enum class Use {
    None, Screen, Directory, Lift, HR, Equipment, Lamp, Lights, Coffee, Vending, Radio, Copier,
    Tray, Toilet, Sink, Dryer, Switch, Bell, Bin, Fan, Seat, Glass, Shortcut, Door, Fountain,
    Clock, ClockRelease, Intercom, Plant, FireAlarm, Paper, Log, Board, Executive, Throne, Command, Page,
    Cart, Forks, Research
};
struct Entity {
    string key;
    Parts parts;
    Bounds bounds{};
    Use use = Use::None;
    string label, person;
    int value = 0;
    float mass = 0;
    bool solid = true;
    Finish material = Finish::Matte;
    string model;

    Finish contactFinish() const {
        if (material != Finish::Matte) return material;
        switch (use) {
        case Use::Seat: case Use::Lamp: case Use::Fan: case Use::Vending: case Use::Equipment:
        case Use::Copier: case Use::Lift: case Use::Screen: case Use::Command: case Use::Radio:
        case Use::Intercom: case Use::Dryer: case Use::Bell: case Use::Bin:
            return Finish::Metal;
        case Use::Toilet: case Use::Sink: case Use::Plant: return Finish::Ceramic;
        case Use::Coffee: return mass > 0 ? Finish::Ceramic : Finish::Metal;
        case Use::Door: case Use::Clock: case Use::Throne: return Finish::Wood;
        case Use::Paper: case Use::Tray: return Finish::Paper;
        default: return mass > 0 ? Finish::Plastic : Finish::Matte;
        }
    }
};
struct Label {
    Pose pose;
    Vector2 size; // mandatory maximum width and glyph height in metres
    string text;
    Color color = WHITE;
    bool bold = true;
    int align = 0; // -1 left, 0 centre, 1 right, inside size.x
    string person;
};
enum class Display { Desk, Directory, Clock, Department, Incident, Vending, Exit, News, Work, Command, Forks, Research };
struct Panel {
    Pose pose;
    Vector2 size;
    Display content = Display::Desk;
    string person;
    int slot = 0;
};
enum class Source { Fixture, Window, Task, Screen };
struct Light {
    V pos;
    Color color;
    float range, power;
    int owner = -1;
    Source source = Source::Fixture;
    V direction{};
    int station = -1;
};
struct Station {
    string id;
    Pose seat; // seat centre on the floor, employee faces -Z
    int chair = -1;
    Pose arrival; // player eye position, looking along local -Z
    bool guest = false;
};
struct Suite {
    string id, address;
    Pose entry;
    int slot = 0;
    int banks = 1;
};
struct Destination {
    string title;
    Pose eye;
};

constexpr float wingCentre = 38.275f;
inline bool inExecutiveOffice(V position) {
    return (std::abs(position.x)<10 && position.z>26 && position.z<46) ||
           (std::abs(position.x)<18.2f && std::abs(position.z-wingCentre)<4);
}

constexpr float clockTravel=1.19f;
constexpr V clockCentre{0,2.65f,.29f};
inline Pose clockDial(Pose body) { return body.at(V{0,4.36f,.52f}-clockCentre); }
inline Pose pendulumPose(Pose body,double time) {
    return body.at(V{0,3.72f,.38f}-clockCentre,rz(.073f*std::sin(PI*time/1.25)));
}
inline Q clockHand(int seconds,int period) { return rz(-2.f*PI*(seconds%period)/period); }
Parts pendulum();
Pose slideClock(Pose home,float fraction);
bool clockBlocked(Pose home,V eye);
inline bool rollingChair(const Entity &item) {
    return item.solid && item.mass>0 && item.use==Use::Seat &&
           (item.label=="Office chair" || item.label=="Task chair");
}
struct Level {
    string key, project, projectID;
    int floor = 0;
    Color accent = rgb(0x337267);
    Parts fixed;
    vector<Bounds> solids;
    vector<int> opaqueWalls;
    vector<Entity> objects;
    vector<Label> signs;
    vector<Panel> screens;
    vector<Pose> clocks;
    int clockCase = -1;
    int firstMonitor=-1, firstArm=-1, throne=-1;
    vector<Light> lights;
    vector<Station> stations;
    vector<Suite> suites;
    vector<Destination> landmarks;
    std::array<std::array<int,2>,3> liftDoors{{{-1,-1},{-1,-1},{-1,-1}}};
    Pose spawn;
    bool hosts(const Person &root) const {
        return root.floorIndex() == floor && root.department() == projectID;
    }
    void wall(Pose frame, V pos, V size, Color c, Finish f = Finish::Plaster, float bevel = 0) {
        fixed.box(frame.point(pos),size,c,f,bevel,frame.rot);
        if (bevel==0 && c.a==255 && f!=Finish::Glass && f!=Finish::Water && f!=Finish::Window &&
            size.x>0 && size.y>0 && size.z>0)
            opaqueWalls.push_back(int(solids.size()));
        solids.push_back({frame.at(pos),size});
    }
    int add(Entity object) {
        objects.push_back(std::move(object));
        return int(objects.size())-1;
    }
};

// All dimensions are metres. The builder runs on a worker and never calls a window API.
Level buildLevel(const Snapshot &snapshot, const string &focus);
Pose posterPose(Pose entry,int index);
void addOffice(Level &level, const Snapshot &snapshot, const Suite &suite);
void addExecutive(Level &level);
void addThrone(Level &level);
void addAmenities(Level &level, const Snapshot &snapshot);
void addCourtyard(Level &level, const Snapshot &snapshot);
Entity makeProp(string_view name, string key, Pose centre);
Entity makeFurniture(string_view model, string key, Pose centre);
vector<string> propNames();
inline constexpr string_view springDuck = "Spring duck";
inline constexpr string_view cableDrum = "Froment cable drum";
vector<string> printNames();
Parts makeTool(Tool tool, bool held);
V toolTip(Tool tool);

enum Bone { Hips, Chest, Head, LArm, LForearm, RArm, RForearm, LThigh, LShin, RThigh, RShin, BoneCount };
using Skeleton = std::array<Pose,BoneCount>;
enum SkinJoint { LeftShoe = BoneCount, RightShoe, SkinCount };
using RestPose = std::array<V,SkinCount>;
struct Staff {
    std::array<Parts,SkinCount> body;
    std::array<V,BoneCount> sizes;
    RestPose rest{};
    void bind(V waist, V head, V rightShoulder, V rightHip) {
        rest[Hips]={};
        rest[Chest]=waist;
        rest[Head]=waist+head;
        for (bool right:{false,true}) {
            const float side=right ? 1.f : -1.f;
            const Bone arm=right ? RArm : LArm, leg=right ? RThigh : LThigh;
            const V shoulder{side*rightShoulder.x,rightShoulder.y,rightShoulder.z};
            const V hip{side*rightHip.x,rightHip.y,rightHip.z};
            rest[arm]=waist+shoulder-up*(sizes[arm].y*.5f);
            rest[leg]=hip-up*(sizes[leg].y*.5f);
            for (Bone bone:{arm,leg})
                rest[bone+1]=rest[bone]-up*((sizes[bone].y+sizes[bone+1].y)*.5f);
            rest[right ? RightShoe : LeftShoe]=rest[leg+1]-up*(sizes[leg+1].y*.5f);
        }
    }
};
Staff makeStaff(const Person &p);
float chairTravel(float stand);
// The standing hips lie this far in front of the seat anchor.
inline constexpr float standingReach=.168f;
Skeleton standingPose(const Person &p,Pose anchor,double time);
Skeleton animate(const Person &p, Pose seat, double time, float stand, float look, float flinch,
                 float walk = 0, float motion = 0);

struct MeshData {
    vector<float> vertices, normals, uv, edges;
    vector<unsigned char> colors;
    int triangles() const { return int(vertices.size()/9); }
};
struct Geometry { MeshData opaque, glass; vector<Imprint> marks; };
Geometry tessellate(const Parts &parts);

} // namespace office
