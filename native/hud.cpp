#include "game.hpp"
#include "menus/ui.hpp"
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
#include "device.hpp"
#endif
#include <cmath>
#include <cstdio>

namespace office {
namespace {

constexpr auto paper=rgb(0xf0f0ec);
constexpr auto amber=rgb(0xe8c38b);
constexpr auto mint=rgb(0xb9dbbd);
constexpr auto faded=rgb(0xbec1c5);
constexpr auto background=rgb(0x1e2024,235);
constexpr auto red=rgb(0xff9b86);

float scale() { return std::clamp(std::min(GetScreenWidth()/1440.f,GetScreenHeight()/900.f),.78f,2.1f); }

void drawHitMarker(const HitMarker &marker,double now,float x,float y,float unit) {
    const float opacity=marker.opacity(now);
    if (opacity<=0) return;
    const float t=std::min(1.f,float((now-marker.started)/.085));
    const float punch=(1-t)*(1-t);
    const float inner=22-7*punch;
    const float outer=inner+10+4*punch;
    const float width=2.6f+punch;
    const auto alpha=static_cast<unsigned char>(255*opacity);
    for (int dx:{-1,1}) for (int dy:{-1,1}) {
        auto point=[&](float radius) {
            const float offset=radius*unit*.707107f;
            return Vector2{x+dx*offset,y+dy*offset};
        };
        DrawLineEx(point(inner-1.4f),point(outer+1.4f),(width+2.8f)*unit,rgb(0x101318,alpha));
        DrawLineEx(point(inner),point(outer),width*unit,rgb(0xffffff,alpha));
        if (marker.head) DrawLineEx(point(inner),point(inner+5),width*unit,rgb(0xff852e,alpha));
    }
}

void box(float x,float y,float w,float h,Color c) {
    DrawRectangleRec({std::round(x),std::round(y),std::round(w),std::round(h)},c);
}
string fit(Font f,string text,float size,float maximum) {
    if (text.size()>240) {
        size_t end=237;
        while (end && (text[end]&192)==128) --end;
        text.resize(end);
        text+="...";
    }
    for (auto &ch:text) if ((unsigned char)ch<32) ch=' ';
    if (width(f,text,size)<=maximum) return text;
    float x=width(f,"…",size);
    int i=0;
    while (i<int(text.size())) {
        int n=0,cp=GetCodepointNext(text.c_str()+i,&n);
        int k=GetGlyphIndex(f,cp);
        if (n<=0 || k<0) break;
        x+=(f.glyphs[k].advanceX ? f.glyphs[k].advanceX : f.recs[k].width)*size/f.baseSize;
        if (x>maximum) break;
        i+=n;
    }
    return text.substr(0,i)+"…";
}

void centre(Font font,const string &text,float x,float y,float size,Color color) {
    write(font,text,x-.5f*width(font,text,size),y,size,color);
}

void graphite(float x,float y,float w,float h) {
    auto r=menus::pixels({x,y,w,h});
    if (r.width<5 || r.height<5) return;
    menus::UI::rim(r,rgb(0x191a1b),rgb(0x0d0e10));
    r=menus::inset(r,1);
    menus::UI::rim(r,rgb(0x828385),rgb(0x242527));
    DrawRectangleGradientV(int(r.x)+1,int(r.y)+1,int(r.width)-2,int(r.height)-2,
                           rgb(0x3b3c3e),rgb(0x232426));
}

void lamp(float x,float y,float radius,Color colour) {
    const int cx=int(std::round(x)),cy=int(std::round(y));
    DrawCircle(cx,cy+1,radius+1,rgb(0x727375));
    DrawCircle(cx,cy,radius+1,rgb(0x101113));
    DrawCircle(cx,cy,radius,ColorBrightness(colour,-.38f));
    DrawCircle(cx,cy,radius*.81f,colour);
    DrawCircle(cx-int(radius*.25f),cy-int(radius*.36f),std::max(1.f,radius*.29f),paper);
}

void statusPanel(const Type &type,const Snapshot &state,const string &project,const string &address,
                 bool mobile,bool hints) {
    const float w=GetScreenWidth();
    const float unit=mobile ? std::min(w/640,GetScreenHeight()/360.f) : scale();
    const float left=(mobile ? 11 : 26)*unit;
    const float available=w-left-(mobile ? 196*unit : left);
    if (available<8) return;
    const float height=(mobile ? 25 : 38)*unit;
    const float middle=left+height*.5f;
    const string mode=!state.online ? "Offline" : state.training ? "Training" : "Live";
    const Color light=!state.online ? red : state.training ? amber : mint;
    const bool counts=state.online && hints;
    const bool waiting=!state.attention.empty();
    const string running=counts ? std::to_string(state.working.size())+" running" : "";
    const string requests=counts ? std::to_string(state.attention.size())+" waiting"+(waiting && !mobile ? "  F" : "") : "";

    // Reserve the lamp, grooves and address before fitting the variable project name.
    const float size=(mobile ? 12 : 18)*unit;
    const float gap=.55f*size;
    const float modeWidth=width(type.bold,mode,size);
    const float slot=width(type.mono,address,size)+1.4f*gap;
    const float workWidth=width(type.bold,running,size);
    const float fixed=5*gap+.76f*size+modeWidth+slot+
                      (counts ? 4*gap+workWidth+width(type.bold,requests,size) : 0);
    const float ratio=std::min(1.f,available/(fixed+3*size));
    const string title=fit(type.bold,project,size,std::min(15*size,available/ratio-fixed));
    const float titleWidth=width(type.bold,title,size);
    const float length=(fixed+titleWidth)*ratio;
    const bool detail=!state.online && !state.connection.empty();
    const float messageSize=(mobile ? 12 : 17)*unit;
    const string message=detail ? fit(type.regular,state.connection,messageSize,available-2*gap) : "";
    const float panelWidth=detail ? std::max(length,width(type.regular,message,messageSize)+2*gap) : length;
    graphite(left,left,std::min(available,panelWidth),height+(detail ? (mobile ? 25 : 33)*unit : 0));

    const float fontSize=size*ratio;
    const float y=middle-fontSize*.55f;
    float x=left+gap*ratio;
    auto groove=[&] {
        x+=gap*ratio;
        box(x,middle-.57f*fontSize,1,1.14f*fontSize,rgb(0x151617));
        box(x+1,middle-.57f*fontSize,1,1.14f*fontSize,rgb(0x626365));
        x+=gap*ratio;
    };
    lamp(x+.27f*fontSize,middle,.26f*fontSize,light);
    x+=.76f*fontSize;
    write(type.bold,mode,x,y,fontSize,paper);
    x+=modeWidth*ratio;
    groove();
    write(type.bold,title,x,y,fontSize,paper);
    x+=(titleWidth+gap)*ratio;
    menus::UI::surface(menus::pixels({x,middle-.71f*fontSize,slot*ratio,1.42f*fontSize}),menus::deep,true);
    centre(type.mono,address,x+slot*ratio*.5f,y,fontSize,paper);
    x+=slot*ratio;
    if (counts) {
        groove();
        write(type.bold,running,x,y,fontSize,mint);
        x+=workWidth*ratio;
        groove();
        write(type.bold,requests,x,y,fontSize,waiting ? amber : faded);
    }
    if (detail) {
        box(left+gap,left+height,panelWidth-2*gap,1,rgb(0x151617));
        box(left+gap,left+height+1,panelWidth-2*gap,1,rgb(0x626365));
        write(type.regular,message,left+gap,left+height+(mobile ? 5 : 6)*unit,messageSize,red);
    }
}

// Each line belongs to one target. The text always names the action the next click will take.
void hint(Font font,const string &text,float y,Color color,int maxWidth=690) {
    float s=scale();
    float w=GetScreenWidth();
    float size=19*s;
    auto label=fit(font,text,size,std::min(w-56.f,s*maxWidth));
    float length=width(font,label,size)+34*s;
    graphite((w-length)*.5f,y,length,34*s);
    centre(font,label,w*.5f,y+7*s,size,color);
}

string action(const Entity &e,const PropState &prop) {
    switch (e.use) {
        case Use::Seat: return "Sit down";
        case Use::Throne: return "Take the throne";
        case Use::Executive: return e.value>0 ? "Executive office" : "Return to the atrium";
        case Use::Lamp: return prop.switched ? "Turn lamp on" : "Turn lamp off";
        case Use::Lights: return prop.switched ? "Turn room lights on" : "Turn room lights off";
        case Use::Radio: return prop.switched ? "Turn radio off" : "Turn radio on";
        case Use::Fan: return prop.switched ? "Turn fan off" : "Turn fan on";
        case Use::Tray: return "Queue an instruction";
        case Use::Intercom: return "Page next request";
        case Use::Door: return prop.switched ? "Close stall" : "Open stall";
        case Use::Bin: return "Shred note";
        case Use::Copier: return "Copy current conversation";
        case Use::Vending: return "Dispense a drink";
        case Use::Equipment: return string("Equip ")+toolName(Tool(e.value));
        case Use::Fountain: return "Make a splash";
        case Use::Plant: return "Check on plant";
        case Use::Paper: return "Prepare a note";
        case Use::Directory: case Use::Board: return "Open Dispatch";
        case Use::HR: return "Open Equipment";
        case Use::Screen: return "Inspect";
        case Use::Coffee: return "Get coffee";
        case Use::Clock: return prop.switched ? "Close passage" : "Turn clock key";
        case Use::None: case Use::Log: return e.mass>0 ? "Pick up "+e.label : "";
        case Use::Glass: return "";
        default: return e.label;
    }
}
} // namespace

namespace {
float welcomeScale() {
    return std::min({GetScreenWidth()/930.f,GetScreenHeight()/575.f,2.4f});
}

Rectangle trainingButton() {
    const float s=welcomeScale();
    return menus::pixels({GetScreenWidth()*.083f,GetScreenHeight()*.5f+126*s,344*s,78*s});
}
}

bool Game::trainingShortcut() {
    if (options.training || state->online || !renderer) {
        trainingTap.cancel();
        return false;
    }
    if (IsKeyPressed(KEY_T)) return true;
    if (!prefs.touchLayout()) {
        trainingTap.cancel();
        return false;
    }
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    if (device::cancelled()) trainingTap.cancel();
    const auto points=device::touches();
    const auto point=points.size()==1 ? points.front() : TouchPoint{-1,{}};
    trainingTap.update(int(points.size()),point.id,point.position.x,point.position.y);
#else
    const auto mouse=GetMousePosition();
    trainingTap.update(int(IsMouseButtonDown(MOUSE_BUTTON_LEFT)),0,mouse.x,mouse.y);
#endif
    const auto button=trainingButton();
    return trainingTap.tapped && CheckCollisionPointRec({trainingTap.startX,trainingTap.startY},button) &&
           CheckCollisionPointRec({trainingTap.x,trainingTap.y},button);
}

void Game::welcome() {
    const float w=GetScreenWidth(),h=GetScreenHeight(),s=welcomeScale();
    const float x=w*.083f,y=h*.5f-72*s,length=552*s;
    if (signs) {
        const auto texture=signs->panorama;
        const float span=std::max(w,4*h);
        const float offset=float(std::fmod(clock,95.)/95.)*span;
        DrawTexturePro(texture,{0,0,float(texture.width),float(texture.height)},
                       {-offset,(h-span*.25f)*.5f,span,span*.25f},{},0,WHITE);
        if (span-offset<w)
            DrawTexturePro(texture,{0,0,float(texture.width),float(texture.height)},
                           {span-offset,(h-span*.25f)*.5f,span,span*.25f},{},0,WHITE);
    }
    DrawRectangleGradientH(0,0,int(w),int(h),rgb(0x090a0d,224),rgb(0x090a0d,36));
    const auto bar=menus::pixels({x,y+151*s,length,13*s});
    menus::UI::surface(bar,rgb(0x212226),true);
    const auto pos=float(.5-.5*std::cos(clock*2.7));
    box(bar.x+3+pos*(bar.width-6-length*.24f),bar.y+3,length*.24f,bar.height-6,rgb(0xe4e5e9));
    if (!signs) return;
    const Font large=signs->fonts.bold,small=signs->fonts.regular;
    const auto &logo=signs->neon;
    DrawTexturePro(logo,{0,0,float(logo.width),float(logo.height)},
                   {x,y-107*s,244*s,244*s*340/1033},{},0,WHITE);
    write(large,"SUPERADMIN",x-3*s,y+3*s,82*s,rgb(0x05070a,196),1.2f*s);
    write(large,"SUPERADMIN",x-3*s,y,82*s,paper,1.2f*s);
    string label=!state->online ? state->connection : "";
    if (label.empty()) label=!renderer ? "Preparing office equipment" :
        options.training ? "Opening training office" : state->online ? "Opening "+state->server : "Connecting to OpenCode";
    write(small,fit(small,label,25*s,w*.82f),x,y+102*s,25*s,paper);
    if (renderer && !state->online && !options.training) {
        if (prefs.touchLayout()) {
            const auto button=trainingButton();
            const bool pressed=trainingTap.finger>=0 && !trainingTap.dragged &&
                CheckCollisionPointRec({trainingTap.startX,trainingTap.startY},button);
            menus::UI::surface(button,rgb(0x4e5053),pressed);
            signs->fonts.icons.draw(Icon::Tools,{button.x+15*s,button.y+9*s,60*s,60*s});
            write(large,"Training office",button.x+90*s,button.y+21*s,31*s,paper);
        } else write(small,"T  Open training office     Esc  Quit",x,y+210*s,23*s,paper);
    }
}

void TouchControls::drawPrompts(const Type &type) const {
    if (!visible) return;
    const float s=layout.scale;
    for (unsigned i=0;i<target.count;++i) {
        const auto bounds=layout.prompts[i];
        const auto &label=target.prompts[i].label;
        const float available=bounds.width-8*s;
        const float size=label.size()>240 || width(type.bold,label,13*s)>available ? 11*s : 13*s;
        const auto text=fit(type.bold,label,size,available);
        const bool down=std::ranges::any_of(fingers,[&](const Finger &finger) {
            return finger.role==Role::Prompt && finger.prompt==i;
        });
        const float x=bounds.x+(bounds.width-width(type.bold,text,size))*.5f;
        const float y=bounds.y+(bounds.height-size)*.5f+(down ? 2*s : 0);
        const float edge=std::max(1.f,s);
        for (Vector2 offset:{Vector2{-edge,0},{edge,0},{0,-edge},{0,edge}})
            write(type.bold,text,x+offset.x,y+offset.y,size,rgb(0x080a0c,235));
        write(type.bold,text,x,y,size,down ? rgb(0xffc460) : WHITE);
    }
}

void TouchTarget::addObject(const Entity &item,const PropState &prop,const Person *subject,bool nearby) {
    using P=PromptAction;
    if (item.use==Use::Screen && subject && nearby)
        add(P::Inspect,"Inspect   /   "+subject->name+"   /   "+subject->title);
    else if (item.use==Use::Shortcut && use && subject)
        add(P::Use,(prop.switched ? "Close door   /   " : "Open door   /   ")+subject->title);
    else if (use) add(P::Use,action(item,prop));
    else if (item.use==Use::Tray && subject && nearby) add(P::Inspect,"Inspect "+subject->name);
    if (pickup) add(P::Pickup,use ? "Pick up" : "Pick up "+item.label);
}

TouchTarget Game::touchTarget() const {
    using P=PromptAction;
    auto result=interaction();
    if (!floor || floor->physics.holding() || repairTarget>=0) return result;
    result.floor=floor->level.key;
    result.ticket=ticket;
    result.epoch=state->epoch;
    result.server=state->serverKey;
    result.online=state->online;
    result.tool=tool;
    result.approved=approved;
    result.seat=seatIndex;
    const auto *person=target();
    if (const auto *subject=person ? person : current()) {
        result.session=subject->id;
        result.run=subject->run;
    }
    const auto *object=result.object>=0 ? &floor->level.objects[result.object] : nullptr;
    if (object) {
        const auto &prop=floor->objects[result.object];
        result.switched=prop.switched;
        result.destination=prop.target;
    }
    if (!prefs.hints && loadedNote.empty()) return result;
    if (aligning) return result;
    if (result.command) {
        if (result.use && person) result.add(P::Use,"Inspect   /   "+person->name+"   /   "+person->title);
        return result;
    }
    if (seated && !object) {
        result.add(P::Use,"Stand up");
        return result;
    }
    const bool nearby=hit.distance<(tool==Tool::Clipboard ? 15 : 4.2f);
    if (result.person>=0 && targetingGrumbo()) {
        if (result.use) result.add(P::Use,floor->physics.fallen(hit.index) ? "Help Grumbo up" : "Tease Grumbo");
        else if (nearby) result.add(P::Inspect,"Grumbo   /   "+string(floor->grumbo.task()));
    } else if (result.person>=0 && person && nearby) {
        if (result.revive) result.add(P::Use,"Revive");
        result.add(P::Inspect,"Inspect   /   "+person->name+"   /   "+person->title);
    } else if (object) {
        const auto *subject=object->use==Use::Shortcut ? state->find(result.destination) : person;
        result.addObject(*object,floor->objects[result.object],subject,nearby);
    }
    if (result.person>=0 && result.pickup) result.add(P::Pickup,"Pick up");
    if (tool==Tool::Coffee && hit.distance<3.7f && (targetingGrumbo() || (person && !person->running)))
        result.add(P::Coffee,targetingGrumbo() ? "Give coffee" : "Offer coffee");
    if (tool==Tool::Baton && result.recall) result.add(P::Recall,"Remove prop");
    if ((tool==Tool::Baton && hit.kind!=HitKind::Miss && hit.distance<=2.2f) ||
        (tool==Tool::Door && hit.kind==HitKind::Wall && hit.distance<=16 &&
         std::abs(hit.normal.y)<=.10f && hit.point.y<=3.32f)) {
        // Physics uses the same index for every wall. Bind placement to the aimed spot.
        if (hit.kind==HitKind::Wall)
            result.wall={int(std::round(hit.point.x*10)),int(std::round(hit.point.y*10)),int(std::round(hit.point.z*10))};
        if (tool==Tool::Baton) result.add(P::Stamp,"Stamp");
        else if (const auto *dest=state->find(doorTarget);dest && !dest->archived) {
            result.destination=dest->id;
            result.add(P::PlaceDoor,"Door to "+dest->title);
        }
    }
    if (tool==Tool::Door) {
        if (result.recall) result.add(P::RemoveDoor,"Remove door");
        else if (!result.count) {
            const auto *dest=state->find(doorTarget);
            result.destination=doorTarget;
            result.add(P::ChooseDoor,dest ? "Change destination   /   "+dest->title : "Choose a destination");
        }
    }
    return result;
}

void Game::hud() {
    const bool mobile=prefs.touchLayout();
    if (frame.wrist>.2f || repairTarget>=0) {
        if (mobile) touch.setTarget({});
        return;
    }
    const Type &type=renderer->type();
    float w=GetScreenWidth(),h=GetScreenHeight(),s=scale(),x=w*.5f,y=h*.5f;
    if (!arriving && !car.busy() && !frame.teleport.active() && menu.page()==Page::Closed)
        drawHitMarker(hitMarker,clock,x,y,mobile ? std::max(s,std::min(w/960.f,h/540.f)) : s);
    if (tool==Tool::Cannon && frame.travel>0) {
        const float charge=frame.travel/.113f;
        DrawRing({x,y},14*s,17*s,-90,-90+360*charge,40,rgb(0x58faff));
    }
    if (!mobile && !prefs.hints && !state->training && state->online && loadedNote.empty() && !aligning) {
        DrawCircle(int(x),int(y),2*s,paper);
        return;
    }
    auto p=target();
    bool lock=tool==Tool::Pistol && aligning && p && hit.kind==HitKind::Person && aim.matches(*state,*p);
    Color cross=lock ? red : (p && hit.distance<3.35f ? mint : paper);
    if (tool==Tool::Grab) cross=rgb(0x72d9f0);
    if (tool==Tool::Door) cross=amber;
    DrawCircle(int(x),int(y),3.05f*s,rgb(0x101715,175));
    DrawCircle(int(x),int(y),1.85f*s,cross);
    if (tool==Tool::Grab || tool==Tool::Door || aligning) {
        for (int i=0;i<4;++i) {
            float a=i*90.f;
            DrawRing({x,y},9*s,10.5f*s,a+14,a+76,9,cross);
        }
    }
    const bool alarmed=!state->online || state->training;
    const auto eye=player.eye().pos;
    const bool executive=inExecutiveOffice(eye);
    const string building=executive ? "Executive office" : floor->level.project;
    if (alarmed || prefs.hints) {
        string address=std::to_string(floor->level.floor+1);
        if (address.size()==1) address.insert(address.begin(),'0');
        if (executive) address=std::to_string(frame.wall.number())+" / "+std::to_string(frame.wall.count());
        statusPanel(type,*state,building,address,mobile,prefs.hints);
    }
    if (mobile) {
        const float u=std::min(w/640,h/360);
        const auto target=touchTarget();
        touch.setTarget(target);
        touch.drawPrompts(type);
        if (!target.count && ((tool==Tool::Pistol && aligning) || !loadedNote.empty())) {
            const string status=tool==Tool::Pistol && aligning ? (lock ? "Locked   /   "+p->name : aim.id.empty() ?
                "No execution selected" : "Target changed") : "Note   /   "+loadedNote;
            const auto text=fit(type.bold,status,12*u,244*u);
            centre(type.bold,text,x+u,y+27*u,12*u,BLACK);
            centre(type.bold,text,x,y+26*u,12*u,lock ? red : amber);
        }
        return;
    }
    const float margin=26*s;
    string prompt;
    const auto context=interaction();
    if (context.command) {
        if (p) prompt="E   Inspect   /   "+fit(type.bold,p->title,20*s,w*.46f);
    } else if (context.object>=0 && floor->level.objects[context.object].use==Use::Page && context.use)
        prompt="E   "+floor->level.objects[context.object].label;
    else if (seated) prompt="E   Stand up";
    else if (floor->physics.holding()) prompt="G   Drop      RMB   Throw      Hold E   Rotate      Wheel   Distance";
    else if (targetingGrumbo() && hit.distance<4.2f) {
        prompt=string("Grumbo   /   ")+floor->grumbo.task();
        if (hit.distance<3.3f) prompt+=floor->physics.fallen(hit.index) ? "     E   Help up" : "     E   Tease";
    } else if (p && hit.distance<(tool==Tool::Clipboard ? 15 : 4.2f)) {
        string name=fit(type.bold,p->name+"   /   "+p->title,20*s,w*.47f);
        hint(type.bold,name,y+42*s,ink(p->duty));
        bool person=hit.kind==HitKind::Person;
        if (context.revive) prompt="E   Revive with the defibrillator";
        else if (person && tool==Tool::Coffee && hit.distance<3.7f && !p->running) prompt="LMB   Offer work over coffee";
        else if (!person && hit.distance<=3.45f && floor->level.objects[hit.index].use==Use::Tray) prompt="E   Queue an instruction";
        else if (person && hit.distance<=2.2f && tool==Tool::Hands && !loadedNote.empty()) prompt="LMB   Deliver prepared note";
        else if (person && tool==Tool::Grab) prompt="Hold LMB   Pick up     RMB   Push";
        else if (person && tool==Tool::Pistol && p->running)
            prompt=lock ? "LMB   Interrupt execution" : "Hold RMB   Aim to interrupt";
        else if (person && context.use) prompt="E   Talk to "+p->name+"     T   Inspect";
        else prompt=string(status(p->duty))+"     T   Inspect";
    } else if (hit.kind==HitKind::Object && hit.distance<3.45f) {
        auto &e=floor->level.objects[hit.index];
        auto &prop=floor->objects[hit.index];
        if (e.use==Use::Shortcut) {
            prompt=!passage.request.empty() ? "Travelling" : !context.use ? "Office closed" :
                   !prop.switched ? "E   Open express door" : prop.time<1 ? "E   Close express door" :
                   passage.distance<=.49f ? "Step back, then walk through     E   Close" : "Walk through     E   Close";
        } else {
            string label=action(e,prop);
            if (context.pickup) prompt="G   Pick up";
            if (!label.empty() && (context.use || !context.pickup))
                prompt+=(prompt.empty() ? "E   " : "      E   ")+label;
        }
    } else if (lock) prompt="LMB   Interrupt "+p->title;
    if (!prompt.empty() && (prefs.hints || lock || !loadedNote.empty()))
        hint(type.bold,prompt,y+(p ? 79.f : 44.f)*s,lock ? red : paper);
    string item=std::to_string(int(tool)+1)+"   "+toolName(tool);
    if (player.flying()) item+="   /   NOCLIP";
    if (coffee>0) item+="   /   CAFFEINATED";
    if (prefs.hints) {
        float base=h-margin-38*s;
        float len=width(type.bold,item,21*s);
        box(margin,base,len+31*s,38*s,background);
        write(type.bold,item,margin+15*s,base+7.5f*s,21*s,paper);
        string tip=executive ? "PgUp / PgDn  Change page     F6  Atrium" : "Tab  Dispatch     Q  Equipment     F1  Help";
        if (onThrone()) tip="M  Arrange     Up / Down  Seat     PgUp / PgDn  Page";
        float tipWidth=width(type.mono,tip,15*s)+24*s;
        box(w-margin-tipWidth,h-margin-30*s,tipWidth,30*s,background);
        write(type.mono,tip,w-margin-tipWidth+12*s,h-margin-22.5f*s,15*s,paper);
    }
    string extra;
    if (!loadedNote.empty()) extra="NOTE READY   /   "+loadedNote+"      Del   Clear";
    else if (tool==Tool::Door) {
        if (hit.kind==HitKind::Object && hit.distance<7 && floor->level.objects[hit.index].use==Use::Shortcut)
            extra="RMB   Remove door";
        else if (auto *dest=state->find(doorTarget)) extra="LINK   /   "+dest->title+"      RMB   Change";
        else extra="RMB   Choose a destination";
    } else if (tool==Tool::Pistol && aligning) {
        extra=aim.id.empty() ? "Aim at a running employee" : (lock ? "LOCKED   /   "+p->address : "Release aim to change target");
    } else if (tool==Tool::Grab && !floor->physics.holding() && !p) extra="Hold LMB   Pick up      RMB   Push";
    else if (tool==Tool::Shotgun) extra="LMB   Spread shot      RMB   Aim";
    else if (tool==Tool::Cannon) extra="LMB   Charge and fire      RMB   Aim";
    else if (tool==Tool::Baton) {
        extra=approved ? "ACCEPTÉ" : "REFUSÉ";
        extra+="      LMB   Stamp      RMB   Change ink";
        if (context.recall) extra+="      X   Remove prop";
    }
    else if (tool==Tool::Hands && clock<12) extra="R   Prepare a note      E   Use      Hold C   Watch";
    if (!extra.empty() && (prefs.hints || !loadedNote.empty() || aligning)) {
        float base=h-margin-76*s;
        extra=fit(type.mono,extra,16*s,w*.57f);
        box(margin,base,width(type.mono,extra,16*s)+28*s,32*s,background);
        write(type.mono,extra,margin+14*s,base+7*s,16*s,lock ? red : amber);
    }
}

void Game::overlay() {
    if (!renderer || menu.page()!=Page::Closed) return;
    auto &type=renderer->type();
    if (prefs.touchLayout()) {
        const float w=GetScreenWidth(),u=std::min(w/640,GetScreenHeight()/360.f);
        float top=state->online ? 39*u : 64*u;
        auto show=[&](const string &text,Color colour) {
            auto label=fit(type.bold,text,11*u,w-238*u);
            box(11*u,top,width(type.bold,label,11*u)+20*u,23*u,background);
            write(type.bold,label,21*u,top+5*u,11*u,colour);
            top+=26*u;
        };
        if (arriving && floor) show("Opening office…",amber);
        for (auto it=notifications.rbegin();it!=notifications.rend() && top<120*u;++it) {
            if (it->until>=clock && (state->online || it->text!=state->connection)) show(it->text,it->error ? red : paper);
        }
        return;
    }
    float s=scale(),y=state->online ? 88*s : 104*s;
    if (arriving && floor) {
        hint(type.bold,"Opening office…",y,amber);
        y+=38*s;
    }
    for (auto &note:notifications) {
        if (note.until<clock) continue;
        hint(type.bold,note.text,y,note.error ? red : paper,790);
        y+=37*s;
    }
}
} // namespace office
