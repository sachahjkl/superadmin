#include "game.hpp"
#include "device.hpp"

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

void checkBounds(const TestControls &test) {
    const auto screen=test.screen;
    const auto layout=test.layout();
    assert(layout.scale>0);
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
        assert(!CheckCollisionCircleRec(button.centre,button.radius,layout.identity));
        for (unsigned j=0;j<test.target.count;++j)
            assert(!CheckCollisionCircleRec(button.centre,button.radius,layout.prompts[j]));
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
    checkBounds(test);
    test.context.lifting=false;
    test.target={.object=2,.use=true,.pickup=true,.recall=true,.sit=true};
    for (int i=0;i<int(Tool::Count);++i) {
        test.context.tool=Tool(i);
        for (bool lifting:{false,true}) {
            test.context.lifting=lifting;
            checkBounds(test);
            assert(Vector2Distance(jump,test.button(A::Jump))==0);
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

void multitouch(Vector2 screen,Tool tool) {
    TestControls test{screen};
    test.context.tool=tool;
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
    assert(test.layout().button(A::Arrange).radius==0);
    test.context.throne=true;
    assert(test.layout().button(A::Jump).radius==0);
    assert(test.layout().button(A::Arrange).radius>0);
    test.sample({{1,test.button(A::Arrange)}});
    assert(test.sample({}).pressed(A::Arrange));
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

using P=PromptAction;

void portalLayout(Vector2 screen) {
    TestControls test{screen};
    test.context.tool=Tool::Door;
    test.target={.object=3,.use=true,.pickup=true,.recall=true};
    test.target.add(P::Use,"Open door");
    test.target.add(P::Pickup,"Pick up");
    test.target.add(P::Inspect,"Inspect");
    test.target.add(P::RemoveDoor,"Remove door");
    for (bool pushing:{false,true}) {
        test.context.pushing=pushing;
        for (bool throne:{false,true}) {
            test.context.throne=throne;
            for (bool portalMode:{false,true}) {
                test.context.portalMode=portalMode;
                for (bool hasPortals:{false,true}) {
                    test.context.hasPortals=hasPortals;
                    checkBounds(test);
                    const auto layout=test.layout();
                    const auto shown=[&](A action) { return layout.button(action).radius>0; };
                    assert(shown(A::LabelMode) && shown(A::Use) && shown(A::Camera));
                    assert(shown(A::Primary)==(portalMode || !pushing));
                    assert(shown(A::Secondary)==(portalMode || !pushing));
                    assert(shown(A::DoorTarget)==(!portalMode && !pushing));
                    assert(shown(A::ClearPortals)==(portalMode && hasPortals));
                    assert(shown(A::Jump)==(!pushing && !throne));
                    assert(shown(A::Crouch)==(!pushing && !throne));
                    assert(shown(A::Arrange)==(!pushing && throne));
                    assert(shown(A::Pickup)==!pushing);
                }
            }
        }
    }
}

void portalTaps(Vector2 screen) {
    TestControls test{screen};
    test.context.tool=Tool::Door;
    const auto tap=[&](A action) {
        const auto press=test.sample({{1,test.button(action)}});
        assert(press.held(action) && !press.pressed(action));
        const auto release=test.sample({});
        assert(release.pressed(action) && release.released(action) && !release.held(action));
        return release;
    };
    tap(A::LabelMode);
    test.context.portalMode=true;
    assert(test.sample({}).cancelled);
    assert(test.layout().button(A::ClearPortals).radius==0);
    for (const auto action:{A::Primary,A::Secondary}) {
        tap(action); // A shot stays available before there is an aim target.
        test.target.wall={1,2,3};
        assert(tap(action).actionTarget==test.target);
        test.sample({{1,test.button(action)}});
        ++test.target.wall[0];
        const auto release=test.sample({});
        assert(!release.pressed(action) && !release.released(action));
        assert(release.actionTarget==TouchTarget{});
        test.target={};
    }
    test.context.hasPortals=true;
    tap(A::ClearPortals);
    tap(A::LabelMode);
    test.context.portalMode=false;
    assert(test.sample({}).cancelled);
    assert(test.layout().button(A::ClearPortals).radius==0);
}

void portalCancellation(Vector2 screen) {
    TestControls test{screen};
    test.context={.tool=Tool::Door,.portalMode=true,.hasPortals=true};
    const auto clear=test.button(A::ClearPortals);
    assert(test.sample({{1,clear}}).held(A::ClearPortals));
    test.context.hasPortals=false;
    auto frame=test.sample({{1,clear}});
    assert(!frame.cancelled && !frame.held(A::ClearPortals));
    test.context.hasPortals=true;
    frame=test.sample({});
    assert(!frame.pressed(A::ClearPortals) && !frame.released(A::ClearPortals));

    assert(test.sample({{1,clear}}).held(A::ClearPortals));
    test.context.hasPortals=false;
    frame=test.sample({});
    assert(!frame.pressed(A::ClearPortals) && !frame.released(A::ClearPortals));

    for (bool portalMode:{false,true}) {
        const auto fire=test.button(A::Primary);
        const auto mode=test.button(A::LabelMode);
        assert(test.sample({{1,fire},{2,mode}}).held(A::Primary));
        test.context.portalMode=portalMode;
        frame=test.sample({{1,fire}});
        assert(frame.cancelled && !frame.held(A::Primary) && !frame.pressed(A::LabelMode));
        frame=test.sample({});
        assert(!frame.pressed(A::Primary) && !frame.released(A::Primary));
    }
}

void objectLabels() {
    const Person employee{.id="alice",.title="Desk",.name="Alice"};
    auto choices=[&](Use use,bool available,bool loose,bool switched=false) {
        TouchTarget target{.object=7,.use=available,.pickup=loose};
        target.addObject(Entity{.use=use,.label=use==Use::Lift ? "Next floor" : "Chair"},PropState{.switched=switched},&employee,true);
        return target;
    };
    const auto chair=choices(Use::Seat,true,true);
    assert(chair.count==2 && chair.prompts[0].action==P::Use && chair.prompts[0].label=="Sit down");
    assert(chair.prompts[1].action==P::Pickup && chair.prompts[1].label=="Pick up");
    const auto reserved=choices(Use::Seat,false,true);
    assert(reserved.count==1 && reserved.prompts[0].action==P::Pickup);
    assert(choices(Use::Lift,true,false).prompts[0].label=="Next floor");
    assert(choices(Use::Door,true,false).prompts[0].label=="Open stall");
    assert(choices(Use::Door,true,false,true).prompts[0].label=="Close stall");
    assert(choices(Use::Lights,true,false).prompts[0].label=="Turn room lights off");
    assert(choices(Use::Lights,true,false,true).prompts[0].label=="Turn room lights on");
    const auto door=choices(Use::Shortcut,true,false);
    assert(door.identity.name=="Express door" && door.identity.detail=="Desk");
    assert(door.prompts[0].label=="Open door");
    assert(choices(Use::Shortcut,true,false,true).prompts[0].label=="Close door");
    assert(!choices(Use::Shortcut,false,false).count);
    const auto screen=choices(Use::Screen,false,false);
    assert(screen.identity.name=="Alice" && screen.identity.detail=="Desk" && screen.identity.duty=="Standby");
    assert(screen.prompts[0].action==P::Inspect && screen.prompts[0].label=="Inspect");
    assert(choices(Use::Forks,true,false).prompts[0].label=="Compare forks");
    assert(choices(Use::Tray,true,false).prompts[0].action==P::Use);
}

Vector2 centre(Rectangle r) { return {r.x+r.width*.5f,r.y+r.height*.5f}; }

void prompts(Vector2 screen) {
    TestControls test{screen};
    test.context.tool=Tool::Baton;
    test.target={.object=3,.use=true,.pickup=true,.recall=true,.sit=true};
    const float s=test.layout().scale;
    for (auto action:{P::Use,P::Pickup,P::Recall,P::Stamp,P::Coffee,P::Inspect,P::ChooseDoor,P::PlaceDoor,P::RemoveDoor}) {
        if (test.target.count==maxPrompts) test.target={};
        test.target.add(action,"Label");
        const auto layout=test.layout();
        const auto index=test.target.count-1;
        const auto r=layout.prompts[index];
        assert(!CheckCollisionRecs(r,layout.identity));
        assert(!CheckCollisionRecs(layout.identity,layout.movement));
        for (auto button:layout.buttons)
            assert(!button.radius || !CheckCollisionCircleRec(button.centre,button.radius,layout.identity));
        assert(r.x>0 && r.y>screen.y*.5f && r.x+r.width<screen.x && r.y+r.height<screen.y);
        assert(r.height>=40*s && !CheckCollisionRecs(r,layout.movement));
        for (auto button:layout.buttons)
            assert(!button.radius || !CheckCollisionCircleRec(button.centre,button.radius,r));
        for (unsigned j=0;j<index;++j) assert(!CheckCollisionRecs(r,layout.prompts[j]));
        const auto at=centre(r);
        test.sample({{1,at}});
        test.sample({{1,Vector2Add(at,{5*s,0})}});
        auto frame=test.sample({});
        assert(frame.prompt==action && frame.actionTarget==test.target);
        for (auto button:frame.buttons) assert(!button.pressed && !button.released);
        assert(test.sample({}).prompt==P::None);

        test.sample({{1,at}});
        test.sample({{1,Vector2Add(at,{12*s,0})}});
        test.sample({{1,at}});
        assert(test.sample({}).prompt==P::None);
        test.sample({{1,{at.x,r.y-s}}});
        test.sample({{1,at}});
        assert(test.sample({}).prompt==P::None);
        test.sample({{1,at}});
        test.sample({{1,test.button(A::Primary)}});
        frame=test.sample({});
        assert(frame.prompt==P::None && !frame.pressed(A::Primary));
    }
}

void promptBinding(Vector2 screen) {
    TestControls test{screen};
    test.context.tool=Tool::Hands;
    test.target={.object=9,.use=true,.command=true,.assignment=3,.floor="one",.server="office",.session="alice"};
    test.target.add(P::Use,"Inspect");
    const auto first=test.target;
    const auto at=centre(test.layout().prompts[0]);
    const float s=test.layout().scale;
    const Vector2 stick{75*s,screen.y-73*s},view{screen.x*.5f,screen.y*.46f};
    test.sample({{1,at},{2,stick},{3,view}});
    auto frame=test.sample({{2,Vector2Add(stick,{0,-56*s})},{3,Vector2Add(view,{20*s,0})}});
    assert(frame.sprint && frame.look.x>0 && frame.prompt==P::Use && frame.actionTarget==first);
    test.sample({});
    auto change=[&](auto mutate) {
        test.sample({{1,at}});
        mutate(test.target);
        assert(frame.actionTarget!=test.target);
        test.sample({{1,at}});
        test.target=first;
        assert(test.sample({}).prompt==P::None);
    };
    change([](auto &t){ ++t.object; });
    change([](auto &t){ ++t.assignment; });
    change([](auto &t){ ++t.ticket; });
    change([](auto &t){ ++t.epoch; });
    change([](auto &t){ ++t.run; });
    change([](auto &t){ t.floor="two"; });
    change([](auto &t){ t.session="bob"; });
    change([](auto &t){ t.server="elsewhere"; });
    change([](auto &t){ t.destination="new"; });
    change([](auto &t){ t.switched=true; });
    change([](auto &t){ t.prompts[0].action=P::Pickup; });
    change([](auto &t){ t.prompts[0].label="Changed"; });
    change([](auto &t){ t.identity.detail="project/src/file"; });
    change([](auto &t){ t.identity.duty="Working"; });
    test.sample({{1,at}});
    assert(test.sample({{1,at}},false).cancelled);
    assert(test.sample({}).prompt==P::None);
    test.sample({{1,at}});
    test.screen.x+=1;
    assert(test.sample({}).cancelled);
    test.sample({{1,at}});
    test.controls.cancel();
    assert(test.sample({}).prompt==P::None);

    device::detail::TouchQueue queue;
    const TouchPoint start{1,at},far{1,Vector2Add(at,{17*s,0})};
    assert(queue.push({&start,1},false));
    assert(queue.push({&far,1},true));
    assert(queue.push({&start,1},true));
    assert(queue.push({},false));
    for (int i=0;i<3;++i) {
        queue.beginFrame();
        auto sample=test.controls.update(test.screen,test.context,queue.points());
        assert(sample.prompt==P::None);
    }
}

void executionLock() {
    Snapshot state{.epoch=8,.online=true};
    Person first{.id="one",.running=true,.run=12};
    Person second{.id="two",.running=true,.run=12};
    Lock aim;
    for (Tool tool:{Tool::Shotgun,Tool::Cannon}) {
        aim.track(tool,state,&first);
        assert(aim.id.empty() && !aim.matches(state,first));
    }
    aim.track(Tool::Pistol,state,&first);
    aim.track(Tool::Pistol,state,&second);
    assert(aim.matches(state,first) && !aim.matches(state,second));
    ++first.run;
    aim.track(Tool::Pistol,state,&first);
    assert(!aim.matches(state,first));
    aim={};
    aim.track(Tool::Pistol,state,&first);
    assert(aim.matches(state,first));
    aim.interrupted=true;
    aim.track(Tool::Pistol,state,&second);
    assert(!aim.matches(state,first) && !aim.matches(state,second));
}

void travel() {
    const auto start=Teleport::at(0);
    const auto gone=Teleport::at(.36f*Teleport::duration);
    const auto end=Teleport::at(Teleport::duration);
    assert(start.active() && start.strength()==0 && start.height(.89f)>1.9f);
    assert(gone.strength()==1 && gone.height(.89f)<-.12f);
    assert(Teleport::at(.2f).height(.89f)>gone.height(.89f));
    assert(Teleport::at(.5f).height(.89f)>gone.height(.89f));
    assert(!end.active() && end.strength()==0 && end.height(.89f)==start.height(.89f));
    assert(!Teleport::at(1).active());
    const Snapshot online{.epoch=2,.online=true,.serverKey="office"};
    auto offline=online;
    offline.online=false;
    auto next=online;
    ++next.epoch;
    auto other=online;
    other.serverKey="other";
    for (const auto *changed:{&offline,&next,&other}) {
        Travel visit;
        visit.arrival=Arrival::Teleport;
        visit.teleportStart=1;
        visit.arriving=visit.preparing=visit.pendingLayout=true;
        visit.destination="pending";
        visit.awaitingVisit="waiting";
        visit.returning.emplace();
        const auto oldTicket=visit.ticket;
        assert(!visit.changeConnection(online,online) && visit.arriving);
        assert(visit.changeConnection(online,*changed));
        assert(visit.arrival==Arrival::Place && !Teleport::at(1-visit.teleportStart).active());
        assert(!visit.arriving && !visit.preparing && !visit.pendingLayout);
        assert(visit.ticket!=oldTicket && visit.destination.empty());
        assert(!visit.returning && visit.awaitingVisit.empty());
    }
}

} // namespace

int main() {
    objectLabels();
    prompts({360,640});
    promptBinding({360,640});
    portalLayout({360,640});
    prompts({568,320});
    promptBinding({568,320});
    portalLayout({568,320});
    executionLock();
    travel();
    for (Vector2 screen: {Vector2{640,360},Vector2{720,720},Vector2{1280,720},Vector2{1520,720},
                          Vector2{2400,1080},Vector2{2560,1080}}) {
        layout(screen);
        prompts(screen);
        promptBinding(screen);
        for (auto tool:{Tool::Pistol,Tool::Shotgun,Tool::Cannon}) multitouch(screen,tool);
        dragAndTap(screen);
        cancel(screen);
        toolControls(screen);
        targetBinding(screen);
        cameraAndStamp(screen);
        commandScreen(screen);
        portalLayout(screen);
        portalTaps(screen);
        portalCancellation(screen);
        pickup(screen);
        actions(screen);
        delivery(screen);
    }
}
