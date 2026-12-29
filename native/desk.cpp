#include "game.hpp"
#include "monitor_arm.hpp"
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
#include "device.hpp"
#endif

namespace office {
namespace {
using enum DeskControl;
using B=PadButton;
constexpr std::array names{"Lower","Raise","Prev","Next","Reset all","Done",
                           "Left","Right","Down","Up","Farther","Nearer","Return","Read"};
static_assert(names.size()==unsigned(None));

Rectangle button(int i) {
    const float w=GetScreenWidth(), h=GetScreenHeight();
    const float s=std::min(w/640,h/360);
    if (i<int(Left)) {
        const float x=i<2 ? 8+i*76 : i<4 ? 220+(i-2)*172 : 476+(i-4)*80;
        return {w*.5f+(x-320)*s,6*s,72*s,38*s};
    }
    return {w*.5f+(-312+78*(i-int(Left)))*s,h-46*s,74*s,40*s};
}

Camera camera(const Frame &frame) {
    return View(frame.eye,frame.fov,float(GetScreenWidth())/GetScreenHeight()).camera;
}

int axis(float value) {
    return int(value>=.6f)-int(value<=-.6f);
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
    deskPad={};
    deskTap.cancel();
    clearDeskSelection();
    if (active) cursor(false);
}

void Game::clearDeskSelection() {
    // A completed tap can clear the selection without blocking the next contact.
    readingMonitor=false;
    selectedMount=selectedAssignment=-1;
    deskPad.block();
}

void Game::deskInput(float dt) {
    if (!onThrone() || backPressed || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_M)) {
        arrange(false);
        return;
    }
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    if (device::cancelled()) {
        deskTap.cancel();
        clearDeskSelection();
        return;
    }
    const auto points=device::touches();
    const int count=int(points.size());
    const auto point=points.size()==1 ? points.front() : TouchPoint{-1,{}};
#else
    const int count=int(IsMouseButtonDown(MOUSE_BUTTON_LEFT));
    const TouchPoint point{0,GetMousePosition()};
#endif
    const auto cancelContact=[&] {
        deskTap.cancel();
        // This frame can supply the neutral sample, even when it cannot supply an action.
        if (count==0) deskTap.update(0,point.id,point.position.x,point.position.y);
    };
    const bool changedOwner=deskPad.changedOwner(pad);
    if (IsKeyPressed(KEY_PAGE_UP) || IsKeyPressed(KEY_PAGE_DOWN)) {
        deskControl(IsKeyPressed(KEY_PAGE_DOWN) ? Next : Previous);
        cancelContact();
        return;
    }
    if (changedOwner ||
        (selectedMount>=0 && (!deskPainted(selectedMount) || frame.wall[selectedMount].assignment!=selectedAssignment))) {
        clearDeskSelection();
        cancelContact();
        return;
    }

    const bool ready=deskPad.ready(pad);
    const int seat=int(IsKeyDown(KEY_UP))-int(IsKeyDown(KEY_DOWN));
    adjustSeat(seat);
    if (padHints) {
        cancelContact();
        if (ready && !seat) deskController(dt);
        else deskPad.resetRepeat();
        return;
    }

    deskPad.resetRepeat();
    deskTap.update(count,point.id,point.position.x,point.position.y);
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    if (deskTap.tapped) { deskTap.x=point.position.x; deskTap.y=point.position.y; }
#endif
    deskAction();
}

void Game::deskController(float dt) {
    if (pad.pressed(B::Start)) { deskControl(Done); return; }
    if (pad.pressed(B::East)) { deskControl(Back); return; }
    if (readingMonitor) return;
    if (pad.pressed(B::LeftBumper) != pad.pressed(B::RightBumper)) {
        deskControl(pad.pressed(B::LeftBumper) ? Previous : Next);
        return;
    }

    // A press of South cannot select the target in the same frame as navigation.
    if (deskPad.navigate(pad,dt)) return;
    if (pad.pressed(B::South)) {
        deskPad.resetRepeat();
        deskSelect(deskPad.focus);
        return;
    }
    if (pad.pressed(B::View)) { deskControl(Reset); return; }
    if (selectedMount>=0) {
        if (pad.pressed(B::West)) { deskControl(Read); return; }
        if (pad.pressed(B::North)) { deskControl(Home); return; }
    }

    const auto [left,down]=pad.right;
    const int sideways=axis(left), vertical=axis(down);
    const int reach=int(pad.held(B::RightTrigger))-int(pad.held(B::LeftTrigger));
    const int seat=axis(pad.left.y);
    DeskControl control=None;
    if (seat && std::abs(pad.left.y)>std::abs(pad.left.x)) control=seat>0 ? Lower : Raise;
    else if (selectedMount>=0) {
        if (reach) control=reach>0 ? Near : Far;
        else if (sideways && std::abs(left)>std::abs(down)) control=sideways>0 ? Right : Left;
        else if (vertical) control=vertical>0 ? Down : Up;
    }
    const auto action=deskPad.repeat(control,dt);
    if (action!=None) deskControl(action);
}

void Game::deskControl(DeskControl control) {
    if (control==Done) { arrange(false); return; }
    if (control==Back) {
        if (readingMonitor) {
            readingMonitor=false;
            deskPad.block();
        } else if (selectedMount>=0) {
            deskPad.focus=selectedMount;
            clearDeskSelection();
        } else arrange(false);
        return;
    }
    if (control==Previous || control==Next) {
        turnPage(control==Previous ? -1 : 1);
        clearDeskSelection();
        return;
    }
    if (control==Lower || control==Raise) { adjustSeat(control==Raise ? 1 : -1); return; }
    if (control==Read) {
        readingMonitor=true;
        deskPad.focus=selectedMount;
        deskPad.block();
        return;
    }
    auto &desk=prefs.desk;
    const Desk before=desk;
    if (control==Reset) {
        desk={};
        clearDeskSelection();
    } else if (control==Home) {
        auto &mount=desk.mounts[selectedMount];
        mount={mount.feed};
        deskPad.block();
    } else {
        desk.adjust(selectedMount,(control==Right)-(control==Left),(control==Up)-(control==Down),
                    (control==Near)-(control==Far));
    }
    if (desk==before) return;
    frame.wall.update(*state,0,desk);
    deskMoving=true;
    builder.save(prefs);
}

bool Game::deskPainted(int slot) const {
    return slot>=0 && slot<Desk::count && renderer->painted(*floor,slot)==frame.wall[slot].assignment;
}

void Game::deskSelect(int slot) {
    if (!deskPainted(slot)) return;
    deskPad.focus=slot;
    if (selectedMount<0) {
        selectedMount=slot;
        selectedAssignment=frame.wall[slot].assignment;
        deskPad.block();
        return;
    }
    if (selectedMount!=slot) {
        auto &desk=prefs.desk;
        std::swap(desk.mounts[selectedMount].feed,desk.mounts[slot].feed);
        frame.wall.update(*state,0,desk);
        builder.save(prefs);
    }
    clearDeskSelection();
}

void Game::deskAction() {
    if (!deskTap.started && !deskTap.tapped) return;
    const Vector2 at{deskTap.x,deskTap.y};
    for (int i=0;i<int(selectedMount<0 || readingMonitor ? Left : None);++i) {
        if (!CheckCollisionPointRec(at,button(i))) continue;
        if (deskTap.target(names[i])) deskControl(DeskControl(i));
        return;
    }
    if (readingMonitor) {
        if (deskTap.target("overview")) deskControl(Back);
        return;
    }
    const auto pick=floor->physics.pick(GetScreenToWorldRay(at,camera(frame)),5);
    if (pick.kind!=HitKind::Object) return;
    const auto &screen=floor->level.objects[pick.index];
    if (screen.use!=Use::Command) return;
    const int slot=screen.value;
    if (deskPainted(slot) && deskTap.target(std::to_string(slot)+"/"+std::to_string(frame.wall[slot].assignment)))
        deskSelect(slot);
}

void Game::deskHud() const {
    const auto &font=renderer->type().bold;
    const float w=GetScreenWidth(), h=GetScreenHeight(), s=std::min(w/640,h/360);
    const auto gold=rgb(0xffda86), ink=rgb(0x101923,243);
    auto label=[&](string text,float x,float y,float size,Color color) {
        write(font,text,x-width(font,text,size)*.5f,y-size*.5f,size,color);
    };
    auto outline=[&](int slot,bool focused) {
        const auto &panel=floor->level.screens[floor->level.firstMonitor+slot];
        const auto view=camera(frame);
        const float dx=monitorSize.x*.5f+bezel, dy=monitorSize.y*.5f+bezel;
        Vector2 corner[4];
        for (int i=0;i<4;++i)
            corner[i]=GetWorldToScreen(panel.pose.point({(i==0 || i==3 ? -1 : 1)*dx,(i<2 ? 1 : -1)*dy,0}),view);
        for (int i=0;i<4;++i) {
            const auto start=corner[i], end=corner[(i+1)%4];
            if (focused) {
                DrawLineEx(start,Vector2Lerp(start,end,.24f),3*s,WHITE);
                DrawLineEx(end,Vector2Lerp(end,start,.24f),3*s,WHITE);
            } else DrawLineEx(start,end,2*s,gold);
        }
    };
    if (!readingMonitor) {
        if (selectedMount>=0) outline(selectedMount,false);
        if (padHints) outline(deskPad.focus,true);
    }
    DrawRectangleRec({0,0,w,50*s},ink);
    DrawRectangleRec({0,h-52*s,w,52*s},ink);
    const auto height=std::to_string(std::lround(prefs.desk.height*8.2f))+" cm";
    const auto page=frame.wall.pageLabel();
    if (padHints) {
        auto line=[&](const string &text,float y,Color color) {
            const float size=14*s*std::min(1.f,(w-20*s)/std::max(1.f,width(font,text,14*s)));
            label(text,w*.5f,y,size,color);
        };
        if (readingMonitor) {
            line(page,25*s,gold);
            line("B  Back to overview   |   Start  Done",h-26*s,WHITE);
            return;
        }
        line(page+"   |   Seat "+height,14*s,gold);
        line("LB/RB  Page   |   Left stick  Seat   |   View  Reset all",35*s,WHITE);
        if (selectedMount<0) {
            line("D-pad  Focus   |   A  Select",h-36*s,gold);
            line("B  Exit   |   Start  Done",h-15*s,WHITE);
        } else {
            line("D-pad  Focus   |   A  Swap/clear   |   B  Clear   |   Start  Done",h-36*s,gold);
            line("Right stick  Move   |   LT/RT  Depth   |   X  Read   |   Y  Return mount",h-15*s,WHITE);
        }
        return;
    }
    for (int i=0;i<int(selectedMount<0 || readingMonitor ? Left : None);++i) {
        auto r=button(i);
        const bool active=deskTap.finger>=0 && deskTap.control==names[i];
        const bool highlighted=active || i==int(Done);
        DrawRectangleRounded(r,.18f,4,highlighted ? gold : rgb(0x2a3948));
        label(names[i],r.x+r.width*.5f,r.y+r.height*.5f,13*s,highlighted ? ink : WHITE);
    }
    label(height,w*.5f-133*s,25*s,12*s,gold);
    const auto previous=button(int(Previous)), next=button(int(Next));
    const float left=previous.x+previous.width, room=next.x-left-8*s;
    const float size=12*s*std::min(1.f,room/std::max(1.f,width(font,page,12*s)));
    label(page,(left+next.x)*.5f,25*s,size,gold);
    if (readingMonitor) {
        label("Tap the screen to return",w*.5f,h-26*s,15*s,gold);
        return;
    }
    if (selectedMount<0) {
        label("Select a screen to adjust it or swap feeds",w*.5f,h-26*s,15*s,gold);
    }
}

} // namespace office
