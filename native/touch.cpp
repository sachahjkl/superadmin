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
        (action==A::Primary && (tool==Tool::Grab || officeToy(tool))) || (action==A::Secondary && hasSights(tool));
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
        (action==A::Primary && (tool==Tool::Baton || tool==Tool::Door)) ||
        (tool==Tool::Coffee && (action==A::Primary || action==A::Secondary));
}

bool trigger(A action, Tool tool) {
    return action==A::Primary && (hasSights(tool) || officeToy(tool));
}

Icon icon(A action, const TouchContext &context, const TouchTarget &target) {
    switch (action) {
        case A::Dispatch: return Icon::Dispatch;
        case A::Tools: return Icon::Tools;
        case A::Settings: return Icon::Settings;
        case A::Back: return Icon::Back;
        case A::Noclip: return Icon::Noclip;
        case A::Camera: return Icon::Camera;
        case A::Arrange: return Icon::Tools;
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
                case Tool::Shotgun: case Tool::Cannon: case Tool::Pistol: return Icon::Shot;
                case Tool::Stapler: case Tool::Band: return Icon::Shot;
                case Tool::Plane: return Icon::Throw;
                case Tool::Extinguisher: return Icon::Push;
                case Tool::Grab: return Icon::Hook;
                case Tool::Door: return Icon::Door;
                case Tool::Coffee: return Icon::Mug;
                case Tool::Baton: return Icon::Stamp;
                default: return target.deliver ? Icon::Deliver : Icon::Hands;
            }
        case A::Secondary:
            if (officeToy(context.tool)) return Icon::Hands;
            switch (context.tool) {
                case Tool::Shotgun: case Tool::Cannon: case Tool::Pistol: return Icon::Aim;
                case Tool::Grab: return context.lifting ? Icon::Throw : Icon::Push;
                case Tool::Door: return Icon::Remove;
                case Tool::Baton: return Icon::Rotate;
                case Tool::Coffee: return Icon::Offer;
                default: return Icon::Note;
            }
        default: return Icon::Use;
    }
}

void drawLabelButton(const Type &type, const TouchButton &button, const char *label, Color ink,
                     float size, bool down) {
    const auto [x,y]=button.centre;
    const float r=button.radius*(down ? .92f : 1.f);
    const float face=y+(down ? .06f : 0)*button.radius;
    DrawCircleV({x,face},r,rgb(0x101419,down ? 245 : 210));
    DrawRing({x,face},.93f*r,r,0,360,48,ink);
    const float measured=width(type.bold,label,size);
    const float limit=1.65f*r;
    if (measured>limit) size*=limit/measured;
    write(type.bold,label,x-std::min(measured,limit)*.5f,face-size*.5f,size,ink);
}

void drawButton(const Type &type, const TouchButton &button, A action,
                const TouchContext &context, const TouchTarget &target, const TouchFrame &frame) {
    const bool down=frame.held(action) || frame.pressed(action);
    const float r=button.radius;
    if (action==A::LabelMode)
        return drawLabelButton(type,button,context.portalMode ? "Doors" : "Portals",WHITE,.55f*r,down);
    if (action==A::ClearPortals)
        return drawLabelButton(type,button,"Clear",WHITE,.55f*r,down);
    if (context.tool==Tool::Door && context.portalMode && (action==A::Primary || action==A::Secondary)) {
        const bool first=action==A::Primary;
        return drawLabelButton(type,button,first ? "A" : "B",rgb(first ? 0x70d7f0 : 0xffbf55),1.05f*r,down);
    }
    const bool active=(action==A::Noclip && context.flying) || (action==A::Camera && context.thirdPerson) ||
        (action==A::Attention && context.attention) || (action==A::DoorTarget && context.doorTarget) ||
        (action==A::Secondary && context.tool==Tool::Hands && context.notePrepared);
    const auto [x,y]=button.centre;
    const auto shape=icon(action,context,target);
    const bool stamp=action==A::Primary && context.tool==Tool::Baton;
    const char *label=nullptr;
    if (action==A::Arrange) label="Arrange";
    if (stamp) label=context.approved ? "ACCEPTÉ" : "REFUSÉ";
    if (action==A::Secondary && context.tool==Tool::Baton) label="Mode";
    if (!target.count && shape==Icon::Revive) label="Revive";
    if (!target.count && shape==Icon::Sit) label="Sit";
    if (!target.count && shape==Icon::Pickup) label="Pick up";
    if (shape==Icon::Hook && context.lifting) label="Drop";
    if (shape==Icon::Throw) label="Throw";
    if (officeToy(context.tool) && action==A::Secondary) label="Stow";
    if (context.tool==Tool::Extinguisher && action==A::Primary) label="Spray";
    const float face=y+(down ? .065f : -.035f)*r;
    const float side=(label ? 1.34f : 1.73f)*r*(down ? .92f : 1.f);
    const Rectangle bounds{x-side*.5f,face-side*.5f-(label ? .20f*r : 0),side,side};
    type.icons.draw(shape,bounds);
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

void TouchTarget::add(PromptAction action,std::string label) {
    if (count<prompts.size() && !label.empty()) prompts[count++]={action,std::move(label)};
}

TouchLayout touchLayout(Vector2 screen, const TouchContext &context, const TouchTarget &target) {
    TouchLayout layout;
    if (!std::isfinite(screen.x) || !std::isfinite(screen.y) || screen.x<=0 || screen.y<=0) return layout;
    const float s = std::min(screen.x/640,screen.y/360);
    layout.scale=s;
    layout.movement={0,screen.y-150*s,158*s,150*s};
    // Reserve the header even when empty so a change of identity cannot move a choice.
    layout.identity={screen.x*.5f-124*s,screen.y*.5f+17*s,248*s,36*s};
    // Keep both rows between the stick and the leftmost right-hand control.
    for (unsigned i=0;i<target.count;++i) {
        const bool single=i%2==0 && i+1==target.count;
        const float width=single ? 244 : 120;
        const float left=single ? -122 : i%2 ? 4 : -124;
        layout.prompts[i]={screen.x*.5f+left*s,screen.y*.5f+(56+48*(i/2))*s,width*s,42*s};
    }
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
    const bool portalMode=context.tool==Tool::Door && context.portalMode;
    if (context.tool==Tool::Door) place(A::LabelMode,-144,119,23);
    if (portalMode) {
        place(A::Primary,-49,-48,38);
        place(A::Secondary,-126,-48,34);
        if (context.hasPortals) place(A::ClearPortals,-98,117,21);
    }
    if (context.pushing) {
        if (portalMode) place(A::Use,-103,-125,30);
        else place(A::Use,-49,-48,38);
        return layout;
    }
    if (!context.lifting) place(A::Watch,-29,76,22);

    if (context.throne) place(A::Arrange,-61,-192,31);
    else {
        place(A::Jump,-39,-192,29);
        place(A::Crouch,-103,-192,29);
    }
    if (context.lifting) {
        place(A::Rotate,-39,-125,30);
        place(A::ReachNear,-103,-125,29);
        place(A::ReachFar,-164,-125,27);
    } else {
        if (target.pickup) place(A::Pickup,-39,-125,30);
        if (target.use) place(A::Use,-103,-125,30);
        if (!target.command) place(A::Inspect,-164,-125,27);
    }
    if (!portalMode && context.tool!=Tool::Clipboard) {
        place(A::Primary,-49,-48,38);
        if (hasSights(context.tool)) place(A::Secondary,77,-184,30);
        else if (context.tool==Tool::Door) {
            if (target.recall) place(A::Secondary,-164,-192,27);
        } else place(A::Secondary,-126,-48,31);
    }
    if (context.tool==Tool::Door && !portalMode) place(A::DoorTarget,-126,-48,31);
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

void TouchControls::setTarget(const TouchTarget &next) {
    if (target==next) return;
    for (auto &finger:fingers) {
        if (finger.role==Role::Prompt || targeted(finger.action,context.tool) ||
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
    for (unsigned i=0;i<target.count;++i) {
        if (!CheckCollisionPointRec(point.position,layout.prompts[i])) continue;
        if (watching || std::ranges::any_of(fingers,[](const Finger &other) {
            return other.role==Role::Prompt || other.role==Role::Button;
        })) return;
        finger.role=Role::Prompt;
        finger.prompt=i;
        return;
    }
    for (unsigned i=0;i<touchActionCount;++i) {
        if (!inside(layout.buttons[i],point.position)) continue;
        const A action=static_cast<A>(i);
        if ((watching && (action==A::Primary || action==A::Secondary)) ||
            std::ranges::any_of(fingers,[&](const Finger &other) {
                // Only one finger can select a target action.
                return other.role==Role::Prompt || other.action==action ||
                       (targeted(action,context.tool) && targeted(other.action,context.tool));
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

void TouchControls::drag(Finger &finger, const TouchPoint &point) {
    const float s=layout.scale;
    const Vector2 position=point.position;
    const Vector2 offset=Vector2Subtract(position,finger.start);
    const auto dragged=[&] {
        // The farthest corner bounds every position since the last frame.
        const float dx=std::max(finger.start.x-point.low.x,point.high.x-finger.start.x);
        const float dy=std::max(finger.start.y-point.low.y,point.high.y-finger.start.y);
        const float slop=11*s;
        return dx*dx+dy*dy>slop*slop || Vector2LengthSqr(offset)>slop*slop;
    };
    if (finger.role==Role::Prompt) {
        const auto bounds=layout.prompts[finger.prompt];
        if (dragged() || !CheckCollisionPointRec(point.low,bounds) || !CheckCollisionPointRec(point.high,bounds))
            finger.role=Role::Ignore;
        return;
    }
    if (finger.role==Role::Button) {
        const TouchButton &button=layout.button(finger.action);
        if (button.radius<=0 || (!hold(finger.action,context.tool) && !trigger(finger.action,context.tool) &&
            (!inside(button,position) || dragged()))) {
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
    const bool steer=trigger(finger.action,context.tool) || (finger.action==A::Secondary && hasSights(context.tool)) ||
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
    if (finger.role==Role::Prompt) {
        frame.prompt=target.prompts[finger.prompt].action;
        frame.actionTarget=target;
    }
    if (finger.role==Role::Button && layout.button(finger.action).radius>0) {
        auto &button=frame.buttons[index(finger.action)];
        button.released=true;
        button.pressed=!hold(finger.action,context.tool);
        // setTarget cancels these gestures on any change since touch-down.
        if (targeted(finger.action,context.tool) ||
            (finger.action==A::Primary && context.tool==Tool::Hands && context.notePrepared))
            frame.actionTarget=target;
        if (finger.action==A::Primary && context.tool==Tool::Hands && context.notePrepared && target.deliver)
            frame.noteRecipient=target.person;
    }
    finger={};
}

TouchFrame TouchControls::update(Vector2 size, const TouchContext &state, std::span<const TouchPoint> points, bool active) {
    const auto nextLayout=touchLayout(size,state,target);
    // Pickup equips the winch with a load already attached. Cancelling here drops it.
    const bool pickup=state.tool==Tool::Grab && state.lifting && !context.lifting;
    const bool modeChanged=state.tool==Tool::Door && state.portalMode!=context.portalMode;
    const bool changed=visible && (screen.x!=size.x || screen.y!=size.y ||
                                  (context.tool!=state.tool && !pickup) || modeChanged);
    const bool invalid=points.size()>fingers.size() || std::ranges::any_of(points,[](const TouchPoint &point) {
        return point.id<0 || !std::isfinite(point.position.x) || !std::isfinite(point.position.y);
    });
    const bool enabled=active && nextLayout.scale>0;
    if (!enabled || changed || invalid) cancel();
    if (layout.button(A::ClearPortals).radius>0 && nextLayout.button(A::ClearPortals).radius==0) {
        for (auto &finger:fingers) {
            if (finger.action!=A::ClearPortals) continue;
            finger.action=A::Count;
            finger.role=Role::Ignore;
        }
    }
    if (state.watching || context.lifting!=state.lifting || context.approved!=state.approved ||
        context.thirdPerson!=state.thirdPerson || context.notePrepared!=state.notePrepared) {
        for (auto &finger:fingers) if (finger.role==Role::Prompt) finger.role=Role::Ignore;
    }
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
        else drag(finger,*point);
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
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        for (auto &finger:fingers)
            if (finger.role==Role::Prompt || finger.role==Role::Button) drag(finger,point);
    return update({float(GetScreenWidth()),float(GetScreenHeight())},state,
                  {&point,unsigned(IsMouseButtonDown(MOUSE_BUTTON_LEFT))},active);
}

void TouchControls::draw(const Type &type) const {
    if (!visible) return;
    const float s=layout.scale;
    const bool moving=std::ranges::any_of(fingers,[](const Finger &finger) { return finger.role==Role::Move; });
    const Vector2 centre=moving ? stickCentre : Vector2{77*s,screen.y-76*s};
    auto ring=[&](Vector2 at,float radius,float thickness,Color colour) {
        DrawRing({at.x,at.y+.35f*s},(radius-thickness-1.f)*s,(radius+.85f)*s,0,360,56,rgb(0x101419,198));
        DrawRing(at,(radius-thickness)*s,radius*s,0,360,56,colour);
    };
    ring(centre,stickRadius,1.3f,rgb(0xf5f7fb,moving ? 219 : 163));
    ring(Vector2Add(centre,stickOffset),17,2,frame.sprint ? rgb(0xffbf55) : rgb(0xffffff,moving ? 235 : 180));

    for (unsigned i=0;i<touchActionCount;++i) {
        const auto &button=layout.buttons[i];
        if (button.radius>0) drawButton(type,button,static_cast<A>(i),context,target,frame);
    }
}

} // namespace office
