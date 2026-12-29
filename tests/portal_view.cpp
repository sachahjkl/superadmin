#include "../native/portal_view.hpp"
#include <cassert>

namespace {
using namespace office;
using namespace office::research;

constexpr float epsilon=.00002f;

bool close(float a,float b) { return std::abs(a-b)<epsilon; }
bool close(V a,V b) { return Vector3Distance(a,b)<epsilon; }

Opening gate(V centre,float yaw=0,float halfWidth=1,float halfHeight=1) {
    return {{centre,ry(yaw)},0,halfWidth,halfHeight};
}

void bounds(Rectangle r,float x,float y,float width,float height) {
    assert(close(r.x,x) && close(r.y,y) && close(r.width,width) && close(r.height,height));
    assert(r.x>=-1 && r.y>=-1 && r.x+r.width<=1 && r.y+r.height<=1);
}

void screen() {
    const Level level;
    const Visibility visibility;
    const View wide({},90,2),square({},90,1);
    auto centre=aperture(wide,gate({0,0,-5}),level,visibility);
    assert(centre);
    bounds(centre->ndc,-.1f,-.2f,.2f,.4f);

    auto corner=aperture(square,gate({4.8f,4.6f,-5}),level,visibility);
    assert(corner);
    bounds(corner->ndc,.76f,.72f,.24f,.28f);
    assert(!aperture(square,gate({6.01f,0,-5}),level,visibility));
    assert(!aperture(square,gate({0,0,-farPlane-1}),level,visibility));
    assert(!aperture(square,gate({0,0,-5},PI),level,visibility));
    assert(!aperture(square,Opening{},level,visibility));
}

void closeAndGrazing() {
    const Level level;
    const Visibility visibility;
    const View square({},90,1);
    auto near=aperture(square,gate({0,0,-.00001f}),level,visibility);
    assert(near);
    bounds(near->ndc,-1,-1,2,2);
    assert(!aperture(square,gate({0,0,0}),level,visibility));

    // Two corners are behind the eye. The visible strip reaches the edge of the screen.
    auto grazing=aperture(square,gate({-.02f,0,-.6f},PI/2),level,visibility);
    assert(grazing);
    bounds(grazing->ndc,-1,-1,.9875f,2);

    const View distant({{1024,0,512}},90,1);
    auto offCentre=aperture(distant,gate({1024.125f,0,511.875f},0,.0625f,.0625f),level,visibility);
    assert(offCentre);
    bounds(offCentre->ndc,.5f,-.5f,.5f,1);
}

void occlusion() {
    const View view({},90,1);
    const Opening entry=gate({0,0,-5});
    auto canSee=[&](const Level &level,const Opening &opening) {
        Visibility visibility;
        visibility.indexWalls(level);
        return aperture(view,opening,level,visibility).has_value();
    };

    Level level;
    level.wall({},{0,0,-5.2f},{9,9,.2f},WHITE);
    level.solids.push_back({{{0,0,-2}}, {12,12,1}});
    level.fixed.box({0,0,-2},{12,12,1},WHITE);
    level.wall({},{0,0,-2},{12,12,.1f},WHITE,Finish::Glass);
    level.wall({},{0,0,-2},{12,12,.1f},WHITE,Finish::Window);
    level.wall({},{0,0,-2},{12,12,.1f},WHITE,Finish::Water);
    level.wall({},{0,0,-2},{12,12,.1f},rgb(0xffffff,128));
    level.wall({},{0,0,-2},{12,12,.1f},WHITE,Finish::Plaster,.02f);
    assert(level.opaqueWalls.size()==1);
    assert(canSee(level,entry));

    Level partial=level;
    partial.wall({},{0,0,-2.5f},{.88f,2,.1f},WHITE);
    assert(canSee(partial,entry));

    Level foreground=level;
    foreground.wall({{0,0,-2.5f},ry(.36f)},{},{2,2,.2f},WHITE);
    assert(!canSee(foreground,entry));

    Level screenEdge;
    screenEdge.wall({},{2.41f,0,-2.5f},{.31f,2,.06f},WHITE);
    assert(!canSee(screenEdge,gate({5.65f,0,-5})));

    Level beforeNear;
    beforeNear.wall({},{0,0,-.02f},{1,1,.005f},WHITE);
    assert(canSee(beforeNear,gate({0,0,-.04f})));
}

void nested() {
    const View source({},90,1);
    const Link link(gate({0,0,-4}),gate({15,1,0}));
    Level level;
    // A ray to the nested opening crosses the support before it reaches the exit plane.
    level.wall({},{15,1,-.22f},{8,8,.2f},WHITE);
    Visibility visibility;
    visibility.indexWalls(level);
    const auto visible=aperture(source,link.entry,level,visibility);
    assert(visible);
    const View remote=visible->destination(source,link);
    assert(!source.throughPortal() && remote.throughPortal());
    assert(remote.sees({15,1,3},0));
    assert(!remote.sees({18,1,3},0));
    assert(remote.sees({18,1,3},1.5f));
    assert(!remote.sees({15,1,-1},.2f));
    assert(remote.sees({15,1,-.01f},.02f));
    assert(!remote.sees({15,1,3},0,6));

    const auto child=aperture(remote,gate({15,1,3},PI,.3f,.4f),level,visibility);
    assert(child);
    bounds(child->ndc,-.3f/7,-.4f/7,.6f/7,.8f/7);
    const auto wide=aperture(remote,gate({15,1,3},PI,10,10),level,visibility);
    assert(wide);
    bounds(wide->ndc,-.25f,-.25f,.5f,.5f);
    assert(!aperture(remote,gate({15,1,-1.5f},PI),level,visibility));
    assert(!aperture(remote,gate({18.6f,1,3},PI,.4f,.4f),level,visibility));

    const Opening crossing=gate({15,1,-.15f},PI*.75f);
    const auto cut=aperture(remote,crossing,level,visibility);
    assert(cut && cut->ndc.x+cut->ndc.width<-.037f);

    level.wall({},{15,1,1},{5,5,.3f},WHITE);
    visibility.indexWalls(level);
    assert(!aperture(remote,gate({15,1,3},PI,.3f,.4f),level,visibility));
}

void camera() {
    const Level level;
    const Visibility visibility;
    const Opening entry=gate({0,.4f,-4});
    const Link link(entry,gate({9,2,6},.83f));
    const Pose eye{{.32f,.74f,0},rx(.12f)};
    const View source(eye,72,1.8f);
    const auto visible=aperture(source,entry,level,visibility);
    assert(visible);
    const View remote=visible->destination(source,link);
    const V local=entry.pose.local(eye.pos);
    assert(close(link.exit.pose.local(remote.eye.pos),{-local.x,local.y,-local.z}));
    assert(close(Vector3CrossProduct(remote.forward,remote.upAxis),remote.right));
    assert(close(remote.camera.target-remote.camera.position,remote.forward));
    assert(close(remote.camera.up,remote.upAxis));
    assert(remote.camera.fovy==source.camera.fovy && remote.tanH==source.tanH && remote.tanV==source.tanV);

    const V marker=link.exit.pose.point({.24f,.3f,3});
    auto project=[&](const View &view) {
        const V direction=marker-view.eye.pos;
        return Vector3DotProduct(direction,view.right)/Vector3DotProduct(direction,view.forward);
    };
    const View step({eye.pos+V{.55f,0,0},eye.rot},72,1.8f);
    const auto moved=aperture(step,entry,level,visibility);
    assert(moved);
    const View movedRemote=moved->destination(step,link);
    const V shift=link.exit.pose.local(movedRemote.eye.pos)-link.exit.pose.local(remote.eye.pos);
    assert(close(shift,{-.55f,0,0}));
    assert(project(movedRemote)<project(remote)-.07f);
}
} // namespace

int main() {
    screen();
    closeAndGrazing();
    occlusion();
    nested();
    camera();
}
