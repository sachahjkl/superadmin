#include "game.hpp"

#include <cassert>
#include <initializer_list>

namespace {

using namespace office;
using A = TouchAction;

struct TestControls {
    Vector2 screen;
    TouchContext context{.tool=Tool::Pistol};
    TouchControls controls{};

    TouchTarget target{};
    TouchLayout layout() const { return touchLayout(screen,context,target); }
    Vector2 button(A action) const { return layout().button(action).centre; }
    TouchFrame sample(std::initializer_list<TouchPoint> points, bool active = true) {
        controls.setTarget(target);
        return controls.update(screen,context,{points.begin(),points.size()},active);
    }
};

void checkBounds(const TestControls &test,Vector2 jump) {
    const auto screen=test.screen;
    const auto layout=test.layout();
    assert(layout.scale>0);
    assert(Vector2Distance(jump,test.button(A::Jump))==0);
    for (unsigned i=0;i<layout.buttons.size();++i) {
        const auto &button=layout.buttons[i];
        if (button.radius<=0) continue;
        const auto [x,y]=button.centre;
        assert(x-button.radius>0 && x+button.radius<screen.x);
        assert(y-button.radius>0 && y+button.radius<screen.y);
        assert(x+button.radius<screen.x*.3f || x-button.radius>screen.x*.7f);
        assert(!CheckCollisionCircleRec(button.centre,button.radius,layout.movement));
        assert(!CheckCollisionCircleRec(button.centre,button.radius,
            {0,0,screen.x-196*layout.scale,144*layout.scale}));
        for (unsigned j=i+1;j<layout.buttons.size();++j) {
            const auto &other=layout.buttons[j];
            assert(other.radius<=0 || Vector2Distance(button.centre,other.centre)>button.radius+other.radius);
        }
    }
}

void layout(Vector2 screen) {
    TestControls test{screen};
    test.context.tool=Tool::Grab;
    test.context.lifting=true;
    assert(test.layout().button(A::Watch).radius==0);
    assert(test.layout().button(A::Rotate).radius>0);
    assert(test.layout().button(A::ReachNear).radius>0);
    assert(test.layout().button(A::ReachFar).radius>0);
    const auto jump=test.button(A::Jump);
    checkBounds(test,jump);
    test.context.lifting=false;
    test.target={.object=2,.use=true,.pickup=true,.recall=true,.sit=true};
    for (int i=0;i<int(Tool::Count);++i) {
        test.context.tool=Tool(i);
        for (bool lifting:{false,true}) {
            test.context.lifting=lifting;
            checkBounds(test,jump);
            const auto camera=test.layout().button(A::Camera);
            assert(camera.radius==22*test.layout().scale);
            assert(camera.centre.y==test.button(A::Back).y && camera.centre.x<test.button(A::Back).x);
            assert((test.layout().button(A::Recall).radius>0)==(test.context.tool==Tool::Baton));
            assert((test.layout().button(A::Pickup).radius>0)==!lifting);
            assert((test.layout().button(A::Use).radius>0)==!lifting);
        }
        test.context.lifting=false;
    }
    test.context.tool=Tool::Pistol;
    const auto aim=test.layout().button(A::Secondary);
    assert(aim.centre.x<test.layout().movement.width);
    assert(aim.centre.y+aim.radius<test.layout().movement.y);
    assert(test.button(A::Primary).x>screen.x*.7f);
    test.context.tool=Tool::Door;
    assert(test.layout().button(A::DoorTarget).radius>0);
    assert(test.layout().button(A::Rotate).radius==0);
    assert(test.layout().button(A::Secondary).radius>0);
    test.target={};
    assert(test.layout().button(A::Secondary).radius==0);
    assert(test.layout().button(A::Use).radius==0);
}

void multitouch(Vector2 screen) {
    TestControls test{screen};
    const float s=test.layout().scale;
    const Vector2 stick{75*s,screen.y-73*s};
    const Vector2 view{screen.x*.55f,screen.y*.48f};
    const Vector2 aim=test.button(A::Secondary);
    const Vector2 fire=test.button(A::Primary);

    auto frame=test.sample({{12,stick},{25,view},{3,aim}});
    assert(frame.held(A::Secondary) && frame.pressed(A::Secondary));
    assert(frame.look.x==0 && frame.move.y==0);
    assert(!frame.pressed(A::Primary));

    const auto stickUp=Vector2Add(stick,{0,-56*s});
    const auto viewRight=Vector2Add(view,{18*s,0});
    frame=test.sample({{3,aim},{25,viewRight},{40,fire},{12,stickUp}});
    assert(frame.move.x==0 && frame.move.y==1 && frame.sprint);
    assert(frame.look.x>0 && frame.look.y==0);
    assert(frame.held(A::Primary) && !frame.pressed(A::Primary));
    assert(frame.held(A::Secondary) && !frame.pressed(A::Secondary));

    const auto track=Vector2Add(fire,{-64*s,0});
    const auto raise=Vector2Add(aim,{0,-48*s});
    frame=test.sample({{12,stickUp},{40,track},{3,raise},{25,viewRight}});
    assert(frame.look.x<0 && frame.look.y<0 && frame.sprint);
    assert(frame.held(A::Primary) && frame.held(A::Secondary) && !frame.pressed(A::Primary));
    assert(!frame.held(A::Jump) && !frame.held(A::Crouch));
    frame=test.sample({{25,viewRight},{12,stickUp},{3,raise}});
    assert(frame.pressed(A::Primary) && frame.released(A::Primary) && !frame.held(A::Primary));
    assert(frame.held(A::Secondary) && frame.sprint);

    frame=test.sample({{25,viewRight}});
    assert(!frame.pressed(A::Primary));
    assert(frame.released(A::Secondary) && !frame.held(A::Secondary));
    assert(frame.move.y==0 && !frame.sprint);
}

void dragAndTap(Vector2 screen) {
    TestControls test{screen};
    test.target={.object=2,.use=true};
    const float s=test.layout().scale;
    const Vector2 view{screen.x*.59f,screen.y*.54f};
    const Vector2 primary=test.button(A::Primary);
    const Vector2 dispatch=test.button(A::Dispatch);
    const Vector2 use=test.button(A::Use);

    test.sample({{1,view}});
    auto frame=test.sample({{1,Vector2Add(view,{2*s,0})}});
    assert(frame.look.x==0 && !frame.held(A::Primary));
    frame=test.sample({{1,primary}});
    assert(frame.look.x>0 && !frame.held(A::Primary));
    assert(!test.sample({}).pressed(A::Primary));

    test.sample({{1,dispatch}});
    frame=test.sample({{1,primary}});
    assert(frame.look.x==0 && !frame.held(A::Primary));
    test.sample({{1,dispatch}});
    frame=test.sample({});
    assert(!frame.pressed(A::Primary) && !frame.pressed(A::Dispatch));

    test.sample({{2,primary}});
    frame=test.sample({{2,Vector2Add(primary,{-54*s,0})}});
    assert(frame.look.x<0 && frame.held(A::Primary));
    assert(test.sample({}).pressed(A::Primary));
    assert(!test.sample({}).pressed(A::Primary));

    test.sample({{3,use}});
    frame=test.sample({});
    assert(frame.pressed(A::Use) && !frame.pressed(A::Primary));
}

void cancel(Vector2 screen) {
    TestControls test{screen};
    const Vector2 fire=test.button(A::Primary), aim=test.button(A::Secondary);
    test.sample({{6,fire},{7,aim}});
    auto frame=test.sample({{6,fire},{7,aim}},false);
    assert(frame.cancelled && !frame.pressed(A::Primary) && !frame.held(A::Secondary));
    frame=test.sample({{6,fire}});
    assert(frame.cancelled && !frame.held(A::Primary));
    frame=test.sample({{11,fire}});
    assert(frame.cancelled && !frame.held(A::Primary));
    frame=test.sample({});
    assert(!frame.pressed(A::Primary) && !frame.released(A::Secondary));

    assert(test.sample({{6,fire}}).held(A::Primary));
    test.controls.cancel();
    assert(!test.sample({}).pressed(A::Primary));
    assert(test.sample({{6,fire}}).held(A::Primary));
    assert(test.sample({}).pressed(A::Primary));

    test.sample({{6,fire}});
    test.context.tool=Tool::Door;
    frame=test.sample({{6,fire}});
    assert(frame.cancelled && !frame.held(A::Primary));
    assert(!test.sample({}).pressed(A::Primary));

    test.sample({{6,fire}});
    frame=test.sample({},false);
    assert(frame.cancelled && !frame.pressed(A::Primary));
    assert(!test.sample({}).pressed(A::Primary));
}

void toolControls(Vector2 screen) {
    TestControls test{screen};
    const float s=test.layout().scale;
    const Vector2 fire=test.button(A::Primary);
    const Vector2 watch=test.button(A::Watch);
    auto frame=test.sample({{3,fire},{7,watch}});
    assert(frame.pressed(A::Watch) && frame.held(A::Watch));
    assert(!frame.held(A::Primary));
    assert(test.sample({{3,fire}}).released(A::Watch));
    assert(!test.sample({}).pressed(A::Primary));

    test.context.tool=Tool::Grab;
    test.sample({});
    frame=test.sample({{3,fire}});
    assert(frame.held(A::Primary) && frame.pressed(A::Primary));
    test.context.lifting=true;
    const auto rotate=test.button(A::Rotate);
    const auto reach=test.button(A::ReachFar);
    test.sample({{3,fire},{9,rotate},{12,reach}});
    frame=test.sample({{9,Vector2Add(rotate,{-16*s,-4*s})},{3,fire}});
    assert(frame.rotation.x<0 && frame.rotation.y<0 && frame.look.x==0);
    assert(frame.pressed(A::ReachFar) && !frame.pressed(A::Primary) && frame.held(A::Primary));
    frame=test.sample({{9,Vector2Add(rotate,{-19*s,-7*s})}});
    assert(frame.released(A::Primary) && !frame.held(A::Primary));
    test.context.lifting=false;
    frame=test.sample({{9,Vector2Add(rotate,{-29*s,-17*s})}});
    assert(frame.rotation.x==0 && !frame.held(A::Rotate));
}

void targetBinding(Vector2 screen) {
    TestControls test{screen};
    const Vector2 view{screen.x*.5f,screen.y*.5f};
    const TouchTarget chair{.object=3,.use=true,.pickup=true,.sit=true};
    test.target=chair;
    for (auto action:{A::Use,A::Pickup}) {
        const auto button=test.button(action);
        const auto other=action==A::Use ? A::Pickup : A::Use;
        test.sample({{1,button},{2,test.button(other)}});
        const auto choice=test.sample({});
        assert(choice.pressed(action) && !choice.pressed(other));
        test.sample({{1,button},{2,view}});
        auto frame=test.sample({{2,Vector2Add(view,{50,0})}});
        assert(frame.look.x>0 && frame.pressed(action) && !frame.pressed(other));
        assert(frame.actionTarget==chair);
        assert(test.sample({}).actionTarget==TouchTarget{});

        test.sample({{1,button}});
        test.sample({{1,test.button(other)}});
        test.sample({{1,button}});
        frame=test.sample({});
        assert(!frame.pressed(action) && !frame.pressed(other) && frame.actionTarget==TouchTarget{});

        test.sample({{1,button}});
        test.target.object=4;
        test.sample({{1,button}});
        test.target=chair;
        assert(!test.sample({}).pressed(action));
        test.sample({{1,button}});
        test.controls.cancel();
        assert(!test.sample({}).pressed(action));
    }
    test.target={.object=7,.pickup=true};
    assert(test.layout().button(A::Use).radius==0);
    test.sample({{1,test.button(A::Pickup)}});
    assert(test.sample({}).actionTarget==test.target);
    test.target={.person=4,.use=true,.revive=true};
    assert(test.layout().button(A::Pickup).radius==0);
    test.sample({{1,test.button(A::Use)}});
    test.target.revive=false;
    assert(!test.sample({}).pressed(A::Use));
}

void cameraAndStamp(Vector2 screen) {
    TestControls test{screen};
    test.context.tool=Tool::Baton;
    const auto camera=test.button(A::Camera);
    const auto mode=test.button(A::Secondary);
    const auto stamp=test.button(A::Primary);
    assert(test.layout().button(A::Recall).radius==0);
    for (bool enabled:{false,true}) {
        test.context.thirdPerson=enabled;
        test.context.approved=enabled;
        assert(test.layout().button(A::Primary).radius==38*test.layout().scale);
        assert(test.layout().button(A::Secondary).radius==31*test.layout().scale);
        test.sample({{1,camera}});
        assert(test.sample({}).pressed(A::Camera));
        test.sample({{1,stamp}});
        assert(test.sample({}).pressed(A::Primary));
        test.sample({{1,mode}});
        test.target={.object=8,.recall=true};
        auto frame=test.sample({});
        assert(frame.pressed(A::Secondary) && !frame.pressed(A::Recall));
        const auto recall=test.button(A::Recall);
        test.sample({{1,recall}});
        frame=test.sample({});
        assert(frame.pressed(A::Recall) && !frame.pressed(A::Secondary) && frame.actionTarget==test.target);
        test.sample({{1,recall}});
        test.target.object=9;
        assert(!test.sample({}).pressed(A::Recall));
        test.sample({{1,recall}});
        test.sample({{1,mode}});
        frame=test.sample({});
        assert(!frame.pressed(A::Recall) && !frame.pressed(A::Secondary));
        test.target={};
    }
}

void commandScreen(Vector2 screen) {
    TestControls test{screen};
    test.target={.object=12,.use=true,.command=true,.assignment=47};
    const auto use=test.button(A::Use);
    assert(test.layout().button(A::Inspect).radius==0);
    test.sample({{1,use}});
    test.target.assignment=48;
    assert(!test.sample({}).pressed(A::Use));
    test.sample({{1,use}});
    test.target.object=13;
    assert(!test.sample({}).pressed(A::Use));
    test.sample({{1,use}});
    auto frame=test.sample({});
    assert(frame.pressed(A::Use) && frame.actionTarget==test.target);
    test.context.tool=Tool::Coffee;
    test.sample({});
    for (auto action:{A::Primary,A::Secondary}) {
        const auto coffee=test.button(action);
        test.sample({{1,coffee}});
        ++test.target.assignment;
        assert(!test.sample({}).pressed(action));
        test.sample({{1,coffee}});
        auto release=test.sample({});
        assert(release.pressed(action) && release.actionTarget==test.target);
        ++test.target.assignment;
        assert(release.actionTarget!=test.target);
        test.sample({{1,use},{2,coffee}});
        release=test.sample({});
        assert(release.pressed(A::Use) && !release.pressed(action));
    }
    test.target={.person=5,.use=true,.revive=true};
    test.sample({{1,use}});
    frame=test.sample({});
    assert(frame.pressed(A::Use) && frame.actionTarget.revive);
    test.sample({{1,test.button(A::Inspect)}});
    assert(test.sample({}).pressed(A::Inspect));
}

void pickup(Vector2 screen) {
    TestControls test{screen};
    test.context.tool=Tool::Hands;
    test.target={.object=3,.use=true,.pickup=true};
    const float s=test.layout().scale;
    const Vector2 stick{75*s,screen.y-73*s};
    const Vector2 forward=Vector2Add(stick,{0,-56*s});
    const auto pickup=test.button(A::Pickup);
    test.sample({{1,stick},{2,pickup}});
    test.target.object=4;
    assert(!test.sample({{1,forward}}).pressed(A::Pickup));
    test.sample({{1,forward},{2,pickup}});
    assert(test.sample({{1,forward}}).pressed(A::Pickup));
    test.context.tool=Tool::Grab;
    test.context.lifting=true;
    test.target={};
    const auto rotate=test.button(A::Rotate);
    auto frame=test.sample({{1,forward},{2,rotate}});
    assert(!frame.cancelled && frame.sprint && !frame.released(A::Primary));
    frame=test.sample({{2,Vector2Add(rotate,{-12*s,0})},{1,forward}});
    assert(frame.sprint && frame.rotation.x<0 && frame.look.x==0);
    test.sample({{1,forward},{2,test.button(A::Secondary)}});
    test.context.lifting=false;
    frame=test.sample({{1,forward}});
    assert(frame.sprint && !frame.pressed(A::Secondary));
}

void actions(Vector2 screen) {
    TestControls test{screen};
    const float s=test.layout().scale;
    const auto aim=test.button(A::Secondary);
    test.sample({{1,aim}});
    auto frame=test.sample({{1,Vector2Add(aim,{-17*s,0})}});
    assert(frame.look.x<0 && frame.held(A::Secondary) && !frame.pressed(A::Primary));
    test.sample({});
    test.context.tool=Tool::Door;
    test.sample({});
    for (auto action:{A::DoorTarget,A::Back,A::Attention,A::Dispatch}) {
        test.sample({{1,test.button(action)}});
        assert(test.sample({}).pressed(action));
    }
    test.target={.object=1,.recall=true};
    test.sample({{1,test.button(A::Secondary)}});
    test.target.object=2;
    assert(!test.sample({}).pressed(A::Secondary));
    test.context.tool=Tool::Hands;
    test.context.notePrepared=true;
    test.sample({});
    test.target={.person=3,.deliver=true};
    test.sample({{1,test.button(A::Primary)}});
    test.target.person=4;
    assert(!test.sample({}).pressed(A::Primary));
}

void delivery(Vector2 screen) {
    TestControls test{screen};
    test.context.tool=Tool::Hands;
    test.context.notePrepared=true;
    test.target={.person=3,.deliver=true};
    const auto send=test.button(A::Primary);
    const Vector2 view{screen.x*.5f,screen.y*.5f};
    test.sample({{1,send},{2,view}});
    // look() resolves a new hit before the HUD can call setTarget again.
    const auto release=test.sample({{2,Vector2Add(view,{50,0})}});
    assert(release.look.x>0 && release.matchesNoteTarget(3));
    assert(!release.matchesNoteTarget(4) && !release.matchesNoteTarget(-1));
    test.target={};
    test.sample({{1,send}});
    const auto punch=test.sample({});
    assert(punch.matchesNoteTarget(-1) && !punch.matchesNoteTarget(3));
    test.target={.person=3,.deliver=true};
    test.sample({{1,send}});
    test.controls.cancel();
    assert(!test.sample({}).matchesNoteTarget(3));
}

void executionLock() {
    Snapshot state{.epoch=8,.online=true};
    Person first{.id="one",.running=true,.run=12};
    Person second{.id="two",.running=true,.run=12};
    Lock aim;
    aim.track(state,&first);
    aim.track(state,&second);
    assert(aim.matches(state,first) && !aim.matches(state,second));
    ++first.run;
    aim.track(state,&first);
    assert(!aim.matches(state,first));
    aim={};
    aim.track(state,&first);
    assert(aim.matches(state,first));
    aim.interrupted=true;
    aim.track(state,&second);
    assert(!aim.matches(state,first) && !aim.matches(state,second));
}

void travel() {
    const Snapshot online{.epoch=2,.online=true,.serverKey="office"};
    auto offline=online;
    offline.online=false;
    auto next=online;
    ++next.epoch;
    auto other=online;
    other.serverKey="other";
    for (const auto *changed:{&offline,&next,&other}) {
        Travel visit;
        visit.arriving=visit.preparing=visit.pendingLayout=true;
        visit.destination="pending";
        visit.awaitingVisit="waiting";
        visit.returning.emplace();
        const auto oldTicket=visit.ticket;
        assert(!visit.changeConnection(online,online) && visit.arriving);
        assert(visit.changeConnection(online,*changed));
        assert(!visit.arriving && !visit.preparing && !visit.pendingLayout);
        assert(visit.ticket!=oldTicket && visit.destination.empty());
        assert(!visit.returning && visit.awaitingVisit.empty());
    }
}

} // namespace

int main() {
    executionLock();
    travel();
    for (Vector2 screen: {Vector2{640,360},Vector2{720,720},Vector2{1280,720},Vector2{1520,720},
                          Vector2{2400,1080},Vector2{2560,1080}}) {
        layout(screen);
        multitouch(screen);
        dragAndTap(screen);
        cancel(screen);
        toolControls(screen);
        targetBinding(screen);
        cameraAndStamp(screen);
        commandScreen(screen);
        pickup(screen);
        actions(screen);
        delivery(screen);
    }
}
