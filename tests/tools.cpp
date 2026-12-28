#include "scene.hpp"
#include "hands.hpp"

#include <cstdlib>
#include <iostream>
#include <limits>

using namespace office;

namespace {

constexpr float tangent = .63707026f; // tan(65 degrees / 2)
constexpr float aspect = 1.6f;

void check(bool condition, Tool tool, const char *description) {
    if (condition) return;
    std::cerr << toolName(tool) << ": " << description << '\n';
    std::exit(EXIT_FAILURE);
}

struct Extents {
    static constexpr float limit = std::numeric_limits<float>::max();
    V low{limit,limit,limit};
    V high{-limit,-limit,-limit};

    void include(V point) {
        low = Vector3Min(low,point);
        high = Vector3Max(high,point);
    }
};

template <typename Visit>
void corners(const Piece &part, Visit visit) {
    V half = part.size*.5f;
    if (part.shape == Shape::Cylinder) {
        half.x *= std::max(1.0f,part.topRatio);
        half.z *= std::max(1.0f,part.topRatio);
    }
    for (float x : {-half.x,half.x})
        for (float y : {-half.y,half.y})
            for (float z : {-half.z,half.z})
                visit(part.pose.point({x,y,z}));
}

bool near(V a, V b) {
    return Vector3Distance(a,b) < .00004f;
}

bool sameColor(Color a, Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}


void checkPiece(const Piece &part, Tool tool) {
    check(part.size.x > 0 && part.size.y > 0 && part.size.z > 0,tool,"invalid part size");
    check(std::abs(QuaternionLength(part.pose.rot)-1) < .0001f,tool,"invalid part rotation");
    check(part.sides >= 3 && part.bevel >= 0 && part.topRatio >= 0,tool,"invalid mesh parameters");
    corners(part,[&](V point) {
        check(std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z),
              tool,"non-finite part bounds");
    });
}

void checkPlacement(Tool tool) {
    const Parts rack = makeTool(tool,false);
    const Parts held = makeTool(tool,true);
    check(!rack.pieces.empty(),tool,"missing equipment detail");
    if (tool!=Tool::Hands)
        check(held.pieces.size()==rack.pieces.size() && held.lofts.size()==rack.lofts.size(),
              tool,"the same geometry must serve the counter and the first-person view");

    auto visitMesh=[&](const Parts &model, auto include) {
        const auto mesh=tessellate(model);
        const int count=mesh.opaque.triangles()+mesh.glass.triangles();
        const int limit = tool == Tool::Hands ? 40000 : 100000;
        const int minimum = tool == Tool::Hands ? 100 : 1500;
        check(count>minimum && count<=limit,tool,"unexpected model complexity");
        for (auto *surface:{&mesh.opaque,&mesh.glass}) {
            for (size_t i=0;i<surface->vertices.size();i+=3) {
                V v{surface->vertices[i],surface->vertices[i+1],surface->vertices[i+2]};
                check(std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z),tool,"non-finite vertex");
                include(v);
            }
        }
        for (const auto &mark:model.marks)
            check(!mark.text.empty() && mark.size.x>0 && mark.size.y>0,tool,"invalid imprint");
    };
    Extents bounds;
    for (const Piece &part : rack.pieces) {
        checkPiece(part,tool);
    }
    visitMesh(rack,[&](V v) { bounds.include(v); });
    const V size = bounds.high-bounds.low;
    const V centre = (bounds.high+bounds.low)*.5f;
    check(size.x <= .45f && size.z <= .80f && size.y <= .80f,tool,"rack size exceeds limits");
    check(Vector3Length(centre) < .025f,tool,"rack is not centred");


    if (tool == Tool::Hands) {
        check(size.z < .010f && size.x > .15f && size.y > .10f &&
              std::ranges::find(rack.marks,"HANDS",&Imprint::text) != rack.marks.end(),
              tool,"the rack needs a flat Hands sign");
        check(std::ranges::none_of(rack.lofts,[](const Loft &loft) { return loft.finish==Finish::Skin; }),
              tool,"skin geometry in the rack sign");
        check(held.pieces.empty() && held.lofts.empty(),tool,"photographic hands need no model");
        return;
    }
    for (const Piece &part : held.pieces) checkPiece(part,tool);
    visitMesh(held,[&](V v) { check(v.z<-.06f,tool,"held model crosses the near plane"); });

    const Pose mapping = held.pieces.front().pose*Pose{{},QuaternionInvert(rack.pieces.front().pose.rot)};
    Extents screen;
    for (std::size_t i = 0; i < rack.pieces.size(); ++i) {
        const Piece &display = rack.pieces[i], &view = held.pieces[i];
        check(display.shape == view.shape && display.finish == view.finish &&
              sameColor(display.color,view.color) && near(display.size,view.size),
              tool,"rack and held equipment differ");
        const V offset = display.pose.pos-rack.pieces.front().pose.pos;
        check(near(mapping.point(offset),view.pose.pos),tool,"held equipment changed scale or layout");
    }
    visitMesh(rack,[&](V v) {
        V p=mapping.point(v-rack.pieces.front().pose.pos);
        check(p.z<-.06f,tool,"equipment crosses the near plane");
        screen.include({p.x/(-p.z*tangent*aspect),p.y/(-p.z*tangent),0});
    });
    const bool fits = screen.low.x >= -.05f && screen.high.x <= 1.03f &&
                      screen.low.y >= -1.22f && screen.high.y < .45f;
    if (!fits)
        std::cerr << "Projected bounds: [" << screen.low.x << ", " << screen.high.x
                  << "] x [" << screen.low.y << ", " << screen.high.y << "]\n";
    check(fits,tool,"equipment does not fit the lower right of the view");
    check(screen.high.x-screen.low.x > .10f && screen.high.y-screen.low.y > .18f,
          tool,"equipment is too small in the view");
}

void checkMuzzle(Tool tool) {
    const V expected=toolTip(tool);
    const Parts held = makeTool(tool,true);
    for (const Piece &part : held.pieces) {
        if (tool==Tool::Door && part.shape==Shape::Box && near(part.pose.point({0,0,-part.size.z*.5f}),expected)) return;
        if (part.shape!=Shape::Cylinder) continue;
        for (float end:{-.5f,.5f})
            if (near(part.pose.point({0,part.size.y*end,0}),expected)) return;
    }
    check(false,tool,"the reported muzzle is not at the front of the model's emitter");
}

void checkPrints() {
    for (bool held:{true,false}) {
        const auto mug=makeTool(Tool::Coffee,held);
        int prints=0;
        for (const auto &mark:mug.marks) if (mark.radius>0) {
            check(mark.face==Imprint::Face::Print,Tool::Coffee,"the mug must use the printed logo");
            check(mark.text=="Froment Software" && mark.size.y>.022f,Tool::Coffee,"missing company artwork");
            ++prints;
        }
        check(prints==2,Tool::Coffee,"print must wrap both sides of the mug");
    }
}

void checkHands() {
    for (Vector2 screen:{Vector2{800,540},Vector2{1440,900},Vector2{2400,1080}}) {
        auto inside=[&](Vector2 point) {
            return point.x>0 && point.x<screen.x && point.y>0 && point.y<screen.y;
        };
        auto palms=placeHands(screen,Tool::Hands,{},0);
        check(palms.left.photo==Photo::LeftPalm && palms.right.photo==Photo::RightPalm &&
              inside(palms.left.position) && inside(palms.right.position),Tool::Hands,"missing palms");
        for (auto photo:{Photo::Fist,Photo::Overhand,Photo::Slap}) {
            auto strike=placeHands(screen,Tool::Hands,{},1,photo);
            check(strike.right.photo==photo && Vector2Distance(strike.right.position,screen*.5f)<.06f*screen.y,
                  Tool::Hands,"the strike misses the target");
            const Vector2 cuff=photo==Photo::Overhand ? Vector2{425,4} :
                               photo==Photo::Slap ? Vector2{571,1273} : Vector2{560,1329};
            for (float progress:{.01f,.25f,.5f,.8f,1.f}) {
                auto swing=placeHands(screen,Tool::Hands,{},progress,photo);
                check(swing.right.photo==photo && swing.left.photo==Photo::LeftPalm &&
                      !inside(swing.right.point(cuff)),Tool::Hands,"detached sleeve or wrong hand");
            }
        }
        auto watch=checkWatch(screen,1,0);
        check(inside(watch.point({437,366})) && inside(watch.point({507,344})) &&
              Vector2Distance(watch.point({437,366}),watch.point({480,330}))>.1f*screen.y,
              Tool::Hands,"the watch face must be legible");
        for (int i=1;i<int(Tool::Count);++i) {
            Tool tool=Tool(i);
            auto hands=placeHands(screen,tool,{},0);
            check(hands.right.photo!=Photo::None && inside(hands.right.position),tool,"missing grip");
            check((hands.left.photo==Photo::LeftGrip)==(tool==Tool::Grab || sandboxWeapon(tool)),tool,"missing support hand");
            if (tool==Tool::Shotgun) {
                auto pump=placeHands(screen,tool,{},0,Photo::Fist,.065f);
                check(Vector2Distance(hands.left.position,pump.left.position)>1 &&
                      Vector2Distance(hands.right.position,pump.right.position)==0,tool,"incorrect pump grip");
            }
            check(Vector2Distance(hands.right.point(hands.right.pivot),hands.right.position)<.001f,
                  tool,"the photo pivot must stay on the handle");
            auto recoil=placeHands(screen,tool,{{0,.02f,.02f}},0);
            check(recoil.right.scale>hands.right.scale && recoil.right.position.y<hands.right.position.y,
                  tool,"the hand must follow recoil");
        }
    }
}
} // namespace

int main() {
    for (int i=0;i<int(Tool::Count);++i) checkPlacement(Tool(i));
    for (auto tool:{Tool::Pistol,Tool::Grab,Tool::Door,Tool::Shotgun,Tool::Cannon}) checkMuzzle(tool);
    checkPrints();
    checkHands();
    check(makeTool(Tool::Count,true).pieces.empty(),Tool::Count,"invalid tool has geometry");
    std::cout << "Geometry checks passed for all tools.\n";
}
