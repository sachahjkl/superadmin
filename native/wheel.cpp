#include "wheel.hpp"
#include <rlgl.h>

namespace office {
namespace {

enum WheelPage { Tools, PropsOne, PropsTwo, Shortcuts, PageCount };
constexpr int propsPerPage = 12;
constexpr float turn = 2*PI;
constexpr float centreZone = .22f;
constexpr float wheelScale = .382f;

struct Caption {
    const char *name;
    const char *first;
    const char *second = "";
};

struct Shortcut {
    WheelAction action;
    Icon icon;
    Caption caption;
};

constexpr Shortcut shortcuts[] = {
    {WheelAction::Equipment, Icon::Tools, {"Equipment", "Browse tools and props."}},
    {WheelAction::Camera, Icon::Camera, {"Camera", "Switch first and", "third person."}},
    {WheelAction::Noclip, Icon::Noclip, {"Noclip", "Toggle flight through", "walls and floors."}},
    {WheelAction::Executive, Icon::Sit, {"Executive office", "Travel to the", "executive office."}},
    {WheelAction::Attention, Icon::Attention, {"Next request", "Visit a session", "that needs attention."}},
    {WheelAction::Back, Icon::Back, {"Go back", "Return to your", "previous location."}},
    {WheelAction::Note, Icon::Note, {"Prepare note", "Open the note editor."}},
    {WheelAction::Help, Icon::Help, {"Help", "Open the controls guide."}},
};

struct Effect {
    const char *first;
    const char *second = "";
};

constexpr Effect toolEffects[] = {
    {"Use office equipment."},
    {"Aimed fire interrupts", "the targeted execution."},
    {"Lift and move objects."},
    {"Fit an express door", "or link two portals."},
    {"Prepare a note for", "the targeted session."},
    {"Drink to sprint or", "offer coffee."},
    {"Stamp ACCEPTÉ", "or REFUSÉ."},
    {"Fire a spread.", "Sessions keep running."},
    {"Push staff and props.", "Sessions keep running."},
    {"Fire a row of staples."},
    {"Bounce bands", "around corners."},
    {"Aim high to glide farther."},
    {"Spray foam to push", "loose items."},
};
static_assert(std::size(toolEffects) == int(Tool::Count));

bool finite(Vector2 v) { return std::isfinite(v.x) && std::isfinite(v.y); }

Vector2 limitTravel(double x, double y) {
    // Keep an oversized delta from making the pointer slow to bring back.
    const double length = std::max(1.0, std::hypot(x,y));
    return {float(x/length),float(y/length)};
}

float bearing(Vector2 v) { return std::atan2(v.x,-v.y); }

constexpr Color paper = rgb(0xf6f3eb);
constexpr Color quiet = rgb(0xc7c8c6);
constexpr Color amber = rgb(0xffcc88);
constexpr Color warning = rgb(0xffbd73);

Vector2 radial(Vector2 at,float radius,float angle) {
    return {at.x+radius*std::sin(angle),at.y-radius*std::cos(angle)};
}

// Draw a radial gradient as one strip of quads. Angles start at north.
void band(Vector2 at,float inner,float outer,float start,float end,int steps,
          Color inside,Color outside) {
    const auto vertex=[](Vector2 p,Color ink) {
        rlColor4ub(ink.r,ink.g,ink.b,ink.a);
        rlVertex2f(p.x,p.y);
    };
    auto a=radial(at,inner,start), b=radial(at,outer,start);
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    for (int i=1;i<=steps;++i) {
        const float angle=start+(end-start)*i/steps;
        const auto c=radial(at,inner,angle), d=radial(at,outer,angle);
        vertex(a,inside);
        vertex(c,inside);
        vertex(d,outside);
        vertex(b,outside);
        a=c;
        b=d;
    }
    rlEnd();
}

void ringLine(Vector2 at,float radius,float width,float start,float end,int steps,Color ink) {
    band(at,radius-width*.5f,radius+width*.5f,start,end,steps,ink,ink);
}

void radialLine(Vector2 at,float inner,float outer,float angle,float width,Color ink) {
    DrawLineEx(radial(at,inner,angle),radial(at,outer,angle),width,ink);
}

void text(Font font,const char *label,float x,float y,float size,float maximum,Color ink) {
    if (!*label) return;
    const float measured=MeasureTextEx(font,label,size,0).x;
    const float fit=measured>0 ? std::min(1.f,maximum/measured) : 1.f;
    const Vector2 position{std::round(x-measured*fit*.5f),std::round(y-size*fit*.5f)};
    DrawTextEx(font,label,{position.x,position.y+1},size*fit,0,{5,6,8,210});
    DrawTextEx(font,label,position,size*fit,0,ink);
}

void dial(Vector2 at,float r,float hairline) {
    band({at.x,at.y+.025f*r},.975f*r,1.103f*r,0,turn,96,{3,4,6,168},{3,4,6,0});
    band(at,.925f*r,r,0,turn,96,{34,36,39,229},{18,19,21,248});
    ringLine(at,.996f*r,hairline,0,turn,96,{8,9,10,250});
    ringLine(at,.986f*r,hairline,-1.31f,1.18f,48,{192,194,191,154});
    ringLine(at,.975f*r,hairline,0,turn,96,{100,103,103,158});
    ringLine(at,.941f*r,hairline,0,turn,96,{8,9,11,245});

    // This backing stays visible between the raised segments.
    band(at,.515f*r,.941f*r,0,turn,96,{20,22,25,112},{19,21,24,146});
}

void hub(Vector2 at,float r,float hairline) {
    DrawCircleV(at,.543f*r,{10,11,13,242});
    band(at,0,.528f*r,0,turn,96,{34,35,38,243},{22,23,26,247});
    ringLine(at,.535f*r,hairline,0,turn,96,{96,98,98,183});
    ringLine(at,.525f*r,hairline,1.43f,4.84f,56,{11,13,15,222});
    const float y=at.y+.345f*r;
    DrawLineEx({at.x-.072f*r,y},{at.x+.072f*r,y},hairline,{118,121,121,150});
}

void segment(Vector2 at,float r,float angle,float step,float hairline,bool active) {
    const float start=angle-step*.472f, end=angle+step*.472f;
    const auto light=static_cast<unsigned char>(42+15*std::cos(angle+.51f));
    const Color inner=active ? Color{77,48,30,232} : Color{27,29,32,211};
    const Color outer=active ? Color{157,100,49,245} : Color{light,static_cast<unsigned char>(light+2),
                                                           static_cast<unsigned char>(light+5),216};
    band(at,.547f*r,.934f*r,start,end,16,inner,outer);
    ringLine(at,.930f*r,hairline,start,end,16,
             active ? Color{255,192,109,245} : Color{139,142,143,130});
    radialLine(at,.549f*r,.929f*r,start,hairline,
               active ? Color{241,165,90,207} : Color{119,121,122,107});
    radialLine(at,.549f*r,.929f*r,end,hairline,{8,9,11,162});
    ringLine(at,.549f*r,hairline,start,end,16,{11,13,15,223});
}

void grip(Vector2 at,float r,float step,int count,float hairline) {
    for (int i=0;i<4*count;++i) {
        const bool major=i%4==0;
        radialLine(at,(major ? .947f : .958f)*r,.971f*r,step*i*.25f,hairline,
                   major ? Color{185,188,183,191} : Color{143,145,145,83});
    }
}

void indexMark(Vector2 at,float r,float angle) {
    const float span=.049f;
    const Vector2 tip=radial(at,.943f*r,angle), back=radial(at,.983f*r,angle);
    const Vector2 left=radial(at,.967f*r,angle-span*.5f);
    const Vector2 right=radial(at,.967f*r,angle+span*.5f);
    DrawTriangle(tip,right,left,amber);
    DrawTriangle(back,left,right,amber);
}

void readout(const Type &type,Vector2 at,float r,const char *mode,const Caption &caption,Color mark) {
    text(type.mono,mode,at.x,at.y-.226f*r,.077f*r,.80f*r,mark);
    text(type.bold,caption.name,at.x,at.y-.027f*r,.135f*r,.966f*r,paper);
    if (*caption.second) {
        text(type.regular,caption.first,at.x,at.y+.127f*r,.09f*r,.91f*r,quiet);
        text(type.regular,caption.second,at.x,at.y+.238f*r,.09f*r,.86f*r,quiet);
    } else {
        text(type.regular,caption.first,at.x,at.y+.176f*r,.09f*r,.90f*r,quiet);
    }
}

void legends(const Type &type,Vector2 at,float r,float screenWidth,int page,bool pad) {
    constexpr const char *names[] = {"TOOLS","OFFICE PROPS 1","OFFICE PROPS 2","SHORTCUTS"};
    text(type.mono,names[page],at.x,at.y-1.189f*r,.103f*r,screenWidth*.90f,paper);
    for (int i=0;i<PageCount;++i) {
        const float x=at.x+(i-1.5f)*.124f*r;
        const bool active=i==page;
        const float thickness=std::max(1.f,.012f*r)*(active ? 2 : 1);
        DrawRectangleRec({x-.043f*r,at.y-1.084f*r-thickness*.5f,.086f*r,thickness},
                         active ? amber : Color{145,149,150,181});
    }
    text(type.regular,pad ? "Right stick to aim  |  RB or D-pad L/R for pages" :
                           "Mouse to aim  |  Mouse wheel for pages",
         at.x,at.y+1.084f*r,.093f*r,screenWidth*.90f,quiet);
    text(type.bold,pad ? "Release LB to apply  |  B to cancel" :
                        "Release Z to apply  |  Esc or right click to cancel",
         at.x,at.y+1.215f*r,.093f*r,screenWidth*.90f,paper);
}

} // namespace

int Wheel::slots() const {
    switch (group) {
        case Tools: return int(Tool::Count);
        case PropsOne: return std::min(int(props.size()),propsPerPage);
        case PropsTwo: return std::max(0,int(props.size())-propsPerPage);
        default: return int(std::size(shortcuts));
    }
}

int Wheel::propStart() const { return group==PropsTwo ? propsPerPage : 0; }

void Wheel::begin(bool gamepad) {
    cancel();
    group=Tools;
    visible=true;
    pad=gamepad;
}

void Wheel::aim(Vector2 direction) {
    pointer=direction;
    const int count=slots();
    if (!count || direction.x*direction.x+direction.y*direction.y<=centreZone*centreZone) {
        selected=-1;
        awaitCentre=false;
        return;
    }
    const float angle=bearing(direction), step=turn/count;
    // A small angular margin keeps a held selection stable at the boundary.
    if (selected>=0 && std::abs(std::remainder(angle-selected*step,turn))<=step*.61f) return;
    selected=(int(std::floor(angle/step+.5f))+count)%count;
}

void Wheel::point(Vector2 stick) {
    if (!visible || !pad || !finite(stick)) return;
    if (awaitCentre && stick.x*stick.x+stick.y*stick.y>centreZone*centreZone) return;
    aim(limitTravel(stick.x,stick.y));
}

void Wheel::move(Vector2 delta,float shortSide) {
    if (!visible || pad || !finite(delta) || !std::isfinite(shortSide) || shortSide<=0) return;
    const double radius=double(shortSide)*wheelScale;
    aim(limitTravel(pointer.x+delta.x/radius,pointer.y+delta.y/radius));
}

void Wheel::page(int direction) {
    if (!visible || !direction) return;
    awaitCentre=pad && (awaitCentre || selected>=0);
    group=(group+(direction>0 ? 1 : -1)+PageCount)%PageCount;
    selected=-1;
    pointer={};
}

void Wheel::cancel() {
    visible=false;
    awaitCentre=false;
    selected=-1;
    pointer={};
}

WheelChoice Wheel::finish() {
    const int slot=selected;
    cancel();
    if (slot<0) return {};
    if (group==Tools) return {WheelAction::Equip,Tool(slot),{}};
    if (group==Shortcuts) return {shortcuts[slot].action,Tool::Hands,{}};
    return {WheelAction::Place,Tool::Hands,props[propStart()+slot]};
}

void Wheel::draw(const Type &type,Tool current,bool executive) const {
    if (!visible) return;
    const int width=GetScreenWidth(), height=GetScreenHeight();
    const float r=wheelScale*std::min(width,height);
    if (r<=0) return;

    const Vector2 at{std::round(width*.5f),std::round(height*.49f)};
    const float hairline=std::max(1.f,.004f*r);
    const int count=slots();
    const float step=turn/std::max(1,count);
    DrawRectangle(0,0,width,height,{7,9,12,116});
    dial(at,r,hairline);
    grip(at,r,step,count,hairline);
    for (int i=0;i<count;++i) {
        const float angle=step*i;
        const bool active=i==selected;
        segment(at,r,angle,step,hairline,active);
        const auto icon=radial(at,.735f*r,angle);
        const float side=r*(active ? .290f : count<=8 ? .250f : .222f);
        const Rectangle box{icon.x-side*.5f,icon.y-side*.5f,side,side};
        const Color tint=active ? WHITE : Color{201,203,205,235};
        if (group==Tools) type.icons.tool(Tool(i),box);
        else if (group==Shortcuts) type.icons.draw(shortcuts[i].icon,box,tint);
        else type.icons.prop(propStart()+i,box);

        if (!active && group!=Shortcuts) {
            const float span=step*.465f;
            band(at,.556f*r,.920f*r,angle-span,angle+span,16,{9,11,15,44},{9,11,15,18});
        }
        if (group==Tools && Tool(i)==current) {
            const auto lamp=radial(at,.580f*r,angle);
            DrawCircleV(lamp,.016f*r,{14,18,19,245});
            DrawCircleV(lamp,.010f*r,{199,212,208,238});
        }
    }
    if (selected>=0) {
        const float heading=step*selected;
        const float offset=std::remainder(bearing(pointer)-heading,turn);
        indexMark(at,r,heading+std::clamp(offset,-.40f*step,.40f*step));
    }
    hub(at,r,hairline);
    legends(type,at,r,float(width),group,pad);

    if (awaitCentre) {
        readout(type,at,r,"EQUIPMENT WHEEL",{"New direction","Centre the stick,","then aim again."},quiet);
    } else if (selected<0) {
        readout(type,at,r,"EQUIPMENT WHEEL",{"No selection","Centre cancels."},quiet);
    } else if (group==Tools) {
        const Tool tool=Tool(selected);
        const auto &effect=toolEffects[selected];
        readout(type,at,r,tool==Tool::Pistol ? "WARNING" : tool==current ? "EQUIPPED" : "EQUIP",
                {toolName(tool),effect.first,effect.second},tool==Tool::Pistol ? warning : amber);
    } else if (group==Shortcuts) {
        const auto &shortcut=shortcuts[selected];
        const Caption exit{"Return to atrium","Leave the executive","office."};
        readout(type,at,r,"SHORTCUT",executive && shortcut.action==WheelAction::Executive ?
                exit : shortcut.caption,amber);
    } else {
        readout(type,at,r,"PLACE IN OFFICE",{props[propStart()+selected].c_str(),"Leave room in front."},amber);
    }
}

} // namespace office
