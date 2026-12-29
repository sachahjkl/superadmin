#include "game.hpp"
#include "monitor_arm.hpp"
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
#include "device.hpp"
#endif

namespace office {
namespace {
enum Control { Lower, Raise, Previous, Next, Reset, Done, Left, Right, Down, Up, Far, Near, Home, Read, Controls };
constexpr std::array names{"Lower","Raise","Prev","Next","Reset all","Done",
                           "Left","Right","Down","Up","Farther","Nearer","Return","Read"};

Rectangle button(int i) {
    const float w=GetScreenWidth(), h=GetScreenHeight();
    const float s=std::min(w/640,h/360);
    if (i<Left) {
        const float x=i<2 ? 8+i*76 : i<4 ? 220+(i-2)*172 : 476+(i-4)*80;
        return {w*.5f+(x-320)*s,6*s,72*s,38*s};
    }
    return {w*.5f+(-312+78*(i-Left))*s,h-46*s,74*s,40*s};
}

Camera camera(const Frame &frame) {
    return View(frame.eye,frame.fov,float(GetScreenWidth())/GetScreenHeight()).camera;
}
}

bool Game::onThrone() const {
    return seated && floor && seatIndex>=0 && seatIndex==floor->level.throne;
}

void Game::adjustSeat(int delta) {
    if (!delta) { seatRepeat=0; return; }
    if (clock<seatRepeat) return;
    seatRepeat=clock+.12;
    auto &height=prefs.desk.height;
    const int next=std::clamp(height+delta,0,Desk::rise);
    if (next==height) return;
    height=next;
    deskMoving=true;
    builder.save(prefs);
}

void Game::moveDesk(float dt,bool snap) {
    auto &level=floor->level;
    deskMoving=false;
    if (level.firstMonitor<0 || level.throne<0) return;
    auto move=[&](int id,Pose target) {
        auto &pose=level.objects[id].bounds.pose;
        const float distance=Vector3Distance(target.pos,pose.pos);
        if (!snap && distance<.00001f) return;
        if (!snap && distance>dt*1.1f) {
            target.pos=Vector3Lerp(pose.pos,target.pos,dt*1.1f/distance);
            deskMoving=true;
        }
        pose=target;
        floor->physics.moveObject(id,pose);
    };
    const float y=.6f+seatStep*prefs.desk.height;
    move(level.throne,{{0,y,37}});
    if (!snap && onThrone()) {
        auto eye=player.eye();
        eye.pos.y=level.objects[level.throne].bounds.pose.pos.y+.79f;
        player.warp(eye);
    }
    // Retract the previous arm before another case enters its travel.
    bool returning=false;
    for (int i=0;i<Desk::count;++i) {
        auto &panel=level.screens[level.firstMonitor+i];
        if (!snap && !prefs.desk.mounts[i].extension &&
            monitorFace(i).local(panel.pose.pos).z>.01f) returning=true;
    }
    for (int i=0;i<Desk::count;++i) {
        const auto m=prefs.desk.mounts[i];
        if (returning && m.extension) { deskMoving=true; continue; }
        const float eyeHeight=level.objects[level.throne].bounds.pose.pos.y+.79f;
        move(level.firstArm+i,monitorBody(monitorFace(i,monitorShift(m,i,eyeHeight))));
        level.screens[level.firstMonitor+i].pose=level.objects[level.firstArm+i].bounds.pose.at({0,0,caseDepth*.5f});
    }
}

void Game::arrange(bool active) {
    arranging=active;
    readingMonitor=false;
    selectedMount=-1;
    deskTap.cancel();
    if (active) cursor(false);
}

void Game::deskInput() {
    if (!onThrone() || backPressed || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_M)) {
        arrange(false);
        return;
    }
    if (IsKeyPressed(KEY_PAGE_UP) || IsKeyPressed(KEY_PAGE_DOWN)) {
        turnPage(IsKeyPressed(KEY_PAGE_DOWN) ? 1 : -1);
        arrange(true);
        return;
    }
    adjustSeat(int(IsKeyDown(KEY_UP))-int(IsKeyDown(KEY_DOWN)));
    if (selectedMount>=0 && frame.wall[selectedMount].assignment!=selectedAssignment) arrange(true);
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    if (device::cancelled()) deskTap.cancel();
    const auto points=device::touches();
    const auto point=points.size()==1 ? points.front() : TouchPoint{-1,{}};
    deskTap.update(int(points.size()),point.id,point.position.x,point.position.y);
#else
    const auto mouse=GetMousePosition();
    deskTap.update(int(IsMouseButtonDown(MOUSE_BUTTON_LEFT)),0,mouse.x,mouse.y);
    if (deskTap.tapped) { deskTap.x=mouse.x; deskTap.y=mouse.y; }
#endif
    deskAction();
}

void Game::deskAction() {
    if (!deskTap.started && !deskTap.tapped) return;
    const Vector2 at{deskTap.x,deskTap.y};
    auto &desk=prefs.desk;
    for (int i=0;i<(selectedMount<0 || readingMonitor ? Left : Controls);++i) {
        if (!CheckCollisionPointRec(at,button(i))) continue;
        if (!deskTap.target(names[i])) return;
        if (i==Done) { arrange(false); return; }
        if (i==Previous || i==Next) { turnPage(i==Previous ? -1 : 1); arrange(true); return; }
        if (i==Lower || i==Raise) { adjustSeat(i==Raise ? 1 : -1); return; }
        if (i==Read) { readingMonitor=true; return; }
        if (i==Reset) { desk={}; arrange(true); }
        else if (i==Home) {
            auto &mount=desk.mounts[selectedMount];
            mount={mount.feed};
        } else desk.adjust(selectedMount,(i==Right)-(i==Left),(i==Up)-(i==Down),(i==Near)-(i==Far));
        frame.wall.update(*state,0,desk);
        deskMoving=true;
        builder.save(prefs);
        return;
    }
    if (readingMonitor) {
        if (deskTap.target("overview")) readingMonitor=false;
        return;
    }
    const auto pick=floor->physics.pick(GetScreenToWorldRay(at,camera(frame)),5);
    if (pick.kind!=HitKind::Object) return;
    const auto &screen=floor->level.objects[pick.index];
    if (screen.use!=Use::Command) return;
    const int slot=screen.value;
    const int assignment=frame.wall[slot].assignment;
    if (renderer->painted(*floor,slot)!=assignment ||
        !deskTap.target(std::to_string(slot)+"/"+std::to_string(assignment))) return;
    if (selectedMount<0) {
        selectedMount=slot;
        selectedAssignment=assignment;
    } else {
        if (selectedMount!=slot) {
            std::swap(desk.mounts[selectedMount].feed,desk.mounts[slot].feed);
            frame.wall.update(*state,0,desk);
            builder.save(prefs);
        }
        selectedMount=-1;
    }
}

void Game::deskHud() const {
    const auto &font=renderer->type().bold;
    const float w=GetScreenWidth(), h=GetScreenHeight(), s=std::min(w/640,h/360);
    const auto gold=rgb(0xffda86), ink=rgb(0x101923,243);
    auto label=[&](string text,float x,float y,float size,Color color) {
        write(font,text,x-width(font,text,size)*.5f,y-size*.5f,size,color);
    };
    DrawRectangleRec({0,0,w,50*s},ink);
    DrawRectangleRec({0,h-52*s,w,52*s},ink);
    for (int i=0;i<(selectedMount<0 || readingMonitor ? Left : Controls);++i) {
        auto r=button(i);
        const bool active=deskTap.finger>=0 && deskTap.control==names[i];
        DrawRectangleRounded(r,.18f,4,active || i==Done ? gold : rgb(0x2a3948));
        label(names[i],r.x+r.width*.5f,r.y+r.height*.5f,13*s,active || i==Done ? ink : WHITE);
    }
    label(std::to_string(std::lround(prefs.desk.height*8.2f))+" cm",w*.5f-133*s,25*s,12*s,gold);
    const auto previous=button(Previous), next=button(Next);
    const float left=previous.x+previous.width, room=next.x-left-8*s;
    const auto page=frame.wall.pageLabel();
    const float size=12*s*std::min(1.f,room/std::max(1.f,width(font,page,12*s)));
    label(page,(left+next.x)*.5f,25*s,size,gold);
    if (readingMonitor) {
        label("Tap the screen to return",w*.5f,h-26*s,15*s,gold);
        return;
    }
    if (selectedMount<0) {
        label("Select a screen to adjust it or swap feeds",w*.5f,h-26*s,15*s,gold);
        return;
    }
    const auto &panel=floor->level.screens[floor->level.firstMonitor+selectedMount];
    Vector2 corner[4];
    for (int i=0;i<4;++i)
        corner[i]=GetWorldToScreen(panel.pose.point({(i==0 || i==3 ? -1 : 1)*.306f,
                                                    (i<2 ? 1 : -1)*.176f,0}),camera(frame));
    for (int i=0;i<4;++i) DrawLineEx(corner[i],corner[(i+1)%4],2*s,gold);
}

} // namespace office
