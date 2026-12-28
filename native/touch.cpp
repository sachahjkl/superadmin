#include "touch.hpp"
#include "text.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace office {
namespace {

using A = TouchAction;
constexpr float stickRadius = 58;
constexpr float stickTravel = 38;
constexpr float sprintDistance = 51;
constexpr float stickDeadZone = 5;

unsigned index(A action) { return static_cast<unsigned>(action); }

bool hold(A action, Tool tool) {
    return action==A::Jump || action==A::Crouch || action==A::Watch || action==A::Rotate ||
        (action==A::Primary && tool==Tool::Grab) || (action==A::Secondary && tool==Tool::Pistol);
}

bool inside(const TouchButton &button, Vector2 position) {
    return button.radius>0 && Vector2DistanceSqr(button.centre,position)<=button.radius*button.radius;
}

bool interaction(A action) {
    return action==A::Use || action==A::Pickup || action==A::Recall;
}

bool targeted(A action,Tool tool) {
    return interaction(action) || action==A::Inspect ||
        (action==A::Secondary && tool==Tool::Door) ||
        (tool==Tool::Coffee && (action==A::Primary || action==A::Secondary));
}

bool trigger(A action, Tool tool) {
    return action==A::Primary && tool==Tool::Pistol;
}

Icon icon(A action, const TouchContext &context, TouchTarget target) {
    switch (action) {
        case A::Dispatch: return Icon::Dispatch;
        case A::Tools: return Icon::Tools;
        case A::Settings: return Icon::Settings;
        case A::Back: return Icon::Back;
        case A::Noclip: return Icon::Noclip;
        case A::Camera: return Icon::Camera;
        case A::Watch: return Icon::Watch;
        case A::Jump: return Icon::Jump;
        case A::Crouch: return Icon::Crouch;
        case A::Use:
            if (target.command) return Icon::Inspect;
            return target.revive ? Icon::Revive : target.sit ? Icon::Sit : Icon::Use;
        case A::Recall: return Icon::Remove;
        case A::Pickup: return Icon::Pickup;
        case A::Inspect: return Icon::Inspect;
        case A::Attention: return Icon::Attention;
        case A::DoorTarget: return Icon::DoorTarget;
        case A::Rotate: return Icon::Rotate;
        case A::ReachNear: return Icon::Near;
        case A::ReachFar: return Icon::Far;
        case A::Primary:
            switch (context.tool) {
                case Tool::Pistol: return Icon::Shot;
                case Tool::Grab: return Icon::Hook;
                default: return target.deliver ? Icon::Deliver : Icon::Hands;
            }
        case A::Secondary:
            switch (context.tool) {
                case Tool::Pistol: return Icon::Aim;
                case Tool::Grab: return context.lifting ? Icon::Throw : Icon::Push;
                case Tool::Door: return Icon::Remove;
                case Tool::Baton: return Icon::Rotate;
                case Tool::Coffee: return Icon::Offer;
                default: return Icon::Note;
            }
        default: return Icon::Use;
    }
}

void drawButton(const Type &type, const TouchButton &button, A action,
                const TouchContext &context, TouchTarget target, const TouchFrame &frame) {
    const bool down=frame.held(action) || frame.pressed(action);
    const bool active=(action==A::Noclip && context.flying) || (action==A::Camera && context.thirdPerson) ||
        (action==A::Attention && context.attention) || (action==A::DoorTarget && context.doorTarget) ||
        (action==A::Secondary && context.tool==Tool::Hands && context.notePrepared);
    const float r=button.radius;
    const auto [x,y]=button.centre;
    const auto shape=icon(action,context,target);
    const bool stamp=action==A::Primary && context.tool==Tool::Baton;
    const char *label=nullptr;
    if (stamp) label=context.approved ? "ACCEPTÉ" : "REFUSÉ";
    if (action==A::Secondary && context.tool==Tool::Baton) label="Mode";
    if (shape==Icon::Revive) label="Revive";
    if (shape==Icon::Sit) label="Sit";
    if (shape==Icon::Pickup) label="Pick up";
    if (shape==Icon::Hook && context.lifting) label="Drop";
    if (shape==Icon::Throw) label="Throw";
    const float face=y+(down ? .065f : -.035f)*r;
    const float side=(label ? 1.21f : 1.55f)*r*(down ? .92f : 1.f);
    const Rectangle bounds{x-side*.5f,face-side*.5f-(label ? .20f*r : 0),side,side};
    auto sprite=[&](Rectangle rect,Color tint) {
        if (action==A::Primary && (context.tool==Tool::Door || context.tool==Tool::Coffee || context.tool==Tool::Baton))
            type.icons.tool(context.tool,rect,tint);
        else type.icons.draw(shape,rect,tint);
    };
    // Offset the silhouette, leaving the rest of the touch target transparent.
    Rectangle shadow=bounds;
    shadow.y+=std::max(1.f,(down ? .025f : .07f)*r);
    sprite(shadow,rgb(0x080a0c,142));
    sprite(bounds,WHITE);
    if (active) {
        const Vector2 light{x+.55f*r,face-.52f*r};
        DrawCircleV(light,.14f*r,rgb(0x1e1b14,210));
        DrawCircleV(light,.095f*r,rgb(0xffc460));
    }
    if (label) {
        const float measured=width(type.bold,label,.39f*r);
        const float limit=1.64f*r;
        const float size=measured>limit ? .39f*r*limit/measured : .39f*r;
        const float left=x-std::min(measured,limit)*.5f;
        const float top=face+.54f*r-size*.5f;
        const float edge=std::max(1.f,std::round(size*.075f));
        const auto shade=rgb(0x080a0c,225);
        write(type.bold,label,left-edge,top,size,shade);
        write(type.bold,label,left+edge,top,size,shade);
        write(type.bold,label,left,top-edge,size,shade);
        write(type.bold,label,left,top+edge,size,shade);
        const auto colour=stamp ? (context.approved ? rgb(0x66ff92) : rgb(0xff8585)) : WHITE;
        write(type.bold,label,left,top,size,colour);
    }
}

} // namespace

TouchLayout touchLayout(Vector2 screen, const TouchContext &context, TouchTarget target) {
    TouchLayout layout;
    if (!std::isfinite(screen.x) || !std::isfinite(screen.y) || screen.x<=0 || screen.y<=0) return layout;
    const float s = std::min(screen.x/640,screen.y/360);
    layout.scale=s;
    layout.movement={0,screen.y-150*s,158*s,150*s};
    auto place=[&](A action,float x,float y,float radius) {
        layout.buttons[index(action)]={{x<0 ? screen.x+x*s : x*s,y<0 ? screen.y+y*s : y*s},radius*s};
    };

    place(A::Attention,-167,29,22);
    place(A::Dispatch,-121,29,22);
    place(A::Tools,-75,29,22);
    place(A::Settings,-29,29,22);
    place(A::Camera,-167,76,22);
    place(A::Back,-121,76,22);
    place(A::Noclip,-75,76,22);
    if (!context.lifting) place(A::Watch,-29,76,22);

    place(A::Jump,-39,-192,29);
    place(A::Crouch,-103,-192,29);
    if (context.lifting) {
        place(A::Rotate,-39,-125,30);
        place(A::ReachNear,-103,-125,29);
        place(A::ReachFar,-164,-125,27);
    } else {
        if (target.pickup) place(A::Pickup,-39,-125,30);
        if (target.use) place(A::Use,-103,-125,30);
        if (!target.command) place(A::Inspect,-164,-125,27);
    }
    if (context.tool!=Tool::Clipboard) {
        place(A::Primary,-49,-48,38);
        if (context.tool==Tool::Pistol) place(A::Secondary,77,-184,30);
        else if (context.tool==Tool::Door) {
            if (target.recall) place(A::Secondary,-164,-192,27);
        } else place(A::Secondary,-126,-48,31);
    }
    if (context.tool==Tool::Door) place(A::DoorTarget,-126,-48,31);
    if (context.tool==Tool::Baton && target.recall) place(A::Recall,-164,-192,27);
    return layout;
}

void TouchControls::cancel() {
    fingers={};
    target={};
    stickOffset={};
    frame={};
    frame.cancelled=true;
    blocked=true;
    visible=false;
}

void TouchControls::setTarget(TouchTarget next) {
    if (target==next) return;
    for (auto &finger:fingers) {
        if (targeted(finger.action,context.tool) ||
            (finger.action==A::Primary && context.tool==Tool::Hands && context.notePrepared)) {
            finger.action=A::Count;
            finger.role=Role::Ignore;
        }
    }
    target=next;
    layout=touchLayout(screen,context,target);
}

void TouchControls::start(Finger &finger, const TouchPoint &point, bool watching) {
    finger={point.id,Role::Ignore,A::Count,point.position,point.position};
    for (unsigned i=0;i<touchActionCount;++i) {
        if (!inside(layout.buttons[i],point.position)) continue;
        const A action=static_cast<A>(i);
        if ((watching && (action==A::Primary || action==A::Secondary)) ||
            std::ranges::any_of(fingers,[&](const Finger &other) {
                // Only one finger can select a target action.
                return other.action==action || (targeted(action,context.tool) && targeted(other.action,context.tool));
            })) return;
        finger.role=Role::Button;
        finger.action=action;
        frame.buttons[i].pressed|=hold(action,context.tool);
        frame.buttons[i].held=true;
        return;
    }

    const Role role=CheckCollisionPointRec(point.position,layout.movement) ? Role::Move : Role::Look;
    if (std::ranges::any_of(fingers,[&](const Finger &other) { return other.role==role; })) return;
    finger.role=role;
    if (role==Role::Move) {
        const float s=layout.scale;
        const float margin=(stickRadius+5)*s;
        stickCentre={std::clamp(point.position.x,margin,layout.movement.width-margin),
                     std::clamp(point.position.y,layout.movement.y+margin,screen.y-margin)};
        stickOffset={};
    }
}

void TouchControls::drag(Finger &finger, Vector2 position) {
    const float s=layout.scale;
    const Vector2 offset=Vector2Subtract(position,finger.start);
    if (finger.role==Role::Button) {
        const TouchButton &button=layout.button(finger.action);
        const float tapSlop=11*s;
        if (button.radius<=0 || (!hold(finger.action,context.tool) && !trigger(finger.action,context.tool) &&
            (!inside(button,position) || Vector2LengthSqr(offset)>tapSlop*tapSlop))) {
            finger.role=Role::Ignore;
            finger.action=A::Count;
            return;
        }
        frame.buttons[index(finger.action)].held=true;
    }
    if (finger.role==Role::Move) {
        const float distance=Vector2Length(offset)/s;
        const Vector2 direction=Vector2Normalize(offset);
        const float strength=std::clamp((distance-stickDeadZone)/(stickTravel-stickDeadZone),0.f,1.f);
        frame.move={direction.x*strength,-direction.y*strength};
        frame.sprint=distance>=sprintDistance;
        stickOffset=Vector2Scale(direction,std::min(distance,stickTravel)*s);
    }
    const bool steer=trigger(finger.action,context.tool) || (finger.action==A::Secondary && context.tool==Tool::Pistol) ||
                     (finger.action==A::Primary && context.tool==Tool::Grab);
    if (finger.role==Role::Look || finger.action==A::Rotate || steer) {
        Vector2 delta=Vector2Subtract(position,finger.last);
        if (!finger.dragged) {
            const float distance=Vector2Length(offset);
            if (distance<=3*s) return;
            finger.dragged=true;
            delta=Vector2Scale(offset,1-3*s/distance);
        }
        auto &motion=finger.action==A::Rotate ? frame.rotation : frame.look;
        motion=Vector2Add(motion,Vector2Scale(delta,720/screen.y));
    }
    finger.last=position;
}

void TouchControls::finish(Finger &finger) {
    if (finger.role==Role::Move) stickOffset={};
    if (finger.role==Role::Button && layout.button(finger.action).radius>0) {
        auto &button=frame.buttons[index(finger.action)];
        button.released=true;
        button.pressed=!hold(finger.action,context.tool);
        // setTarget cancels these gestures on any change since touch-down.
        if (targeted(finger.action,context.tool)) frame.actionTarget=target;
        if (finger.action==A::Primary && context.tool==Tool::Hands && context.notePrepared && target.deliver)
            frame.noteRecipient=target.person;
    }
    finger={};
}

TouchFrame TouchControls::update(Vector2 size, const TouchContext &state, std::span<const TouchPoint> points, bool active) {
    const auto nextLayout=touchLayout(size,state,target);
    // Pickup equips the winch with a load already attached. Cancelling here drops it.
    const bool pickup=state.tool==Tool::Grab && state.lifting && !context.lifting;
    const bool changed=visible && (screen.x!=size.x || screen.y!=size.y || (context.tool!=state.tool && !pickup));
    const bool invalid=points.size()>fingers.size() || std::ranges::any_of(points,[](const TouchPoint &point) {
        return point.id<0 || !std::isfinite(point.position.x) || !std::isfinite(point.position.y);
    });
    const bool enabled=active && nextLayout.scale>0;
    if (!enabled || changed || invalid) cancel();
    if (context.lifting!=state.lifting) {
        for (auto &finger:fingers) {
            if (finger.role!=Role::Button) continue;
            if (finger.action==A::Primary && context.tool==state.tool) continue;
            if (finger.action==A::Jump || finger.action==A::Crouch) continue;
            finger.action=A::Count;
            finger.role=Role::Ignore;
        }
    }
    screen=size;
    context=state;
    layout=nextLayout;
    visible=enabled;
    if (blocked) {
        if (enabled && points.empty()) blocked=false;
        return frame;
    }

    const bool wasWatching=frame.held(A::Watch);
    frame={};
    for (auto &finger:fingers) {
        if (finger.id<0) continue;
        const auto point=std::ranges::find(points,finger.id,&TouchPoint::id);
        if (point==points.end()) finish(finger);
        else drag(finger,point->position);
    }
    for (const auto &point:points) {
        if (std::ranges::find(fingers,point.id,&Finger::id)!=fingers.end()) continue;
        auto finger=std::ranges::find(fingers,-1,&Finger::id);
        start(*finger,point,wasWatching || context.watching || frame.held(A::Watch));
    }
    if (wasWatching || context.watching || frame.held(A::Watch)) {
        for (A action:{A::Primary,A::Secondary}) {
            frame.buttons[index(action)]={};
            for (auto &finger:fingers) {
                if (finger.action!=action) continue;
                finger.action=A::Count;
                finger.role=Role::Ignore;
            }
        }
    }
    return frame;
}

TouchFrame TouchControls::poll(const TouchContext &state, bool active) {
    const TouchPoint point{0,GetMousePosition()};
    return update({float(GetScreenWidth()),float(GetScreenHeight())},state,
                  {&point,unsigned(IsMouseButtonDown(MOUSE_BUTTON_LEFT))},active);
}

void TouchControls::draw(const Type &type) const {
    if (!visible) return;
    const float s=layout.scale;
    const bool moving=std::ranges::any_of(fingers,[](const Finger &finger) { return finger.role==Role::Move; });
    const Vector2 centre=moving ? stickCentre : Vector2{77*s,screen.y-76*s};
    auto ring=[&](Vector2 at,float radius,float thickness,Color colour) {
        DrawRing({at.x,at.y+s},(radius-thickness-.4f)*s,(radius+.4f)*s,0,360,56,rgb(0x101419,115));
        DrawRing(at,(radius-thickness)*s,radius*s,0,360,56,colour);
    };
    ring(centre,stickRadius,1.3f,rgb(0xf5f7fb,moving ? 174 : 110));
    ring(Vector2Add(centre,stickOffset),17,2,frame.sprint ? rgb(0xffbf55) : rgb(0xffffff,moving ? 235 : 180));

    for (unsigned i=0;i<touchActionCount;++i) {
        const auto &button=layout.buttons[i];
        if (button.radius>0) drawButton(type,button,static_cast<A>(i),context,target,frame);
    }
}

} // namespace office
