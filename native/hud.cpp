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

void keycap(Font font,const string &key,float x,float mid,float size) {
    const float w=width(font,key,size)+size;
    menus::UI::surface(menus::pixels({x,mid-.79f*size,w,1.58f*size}),rgb(0x515356),false);
    centre(font,key,x+w*.5f,mid-.55f*size,size,paper);
}

struct Controls {
    struct Cell {
        string key, second, label;
        Color colour;
    };
    vector<Cell> cells;
    void add(string key,string label,string second={}) {
        cells.push_back({std::move(key),std::move(second),std::move(label),paper});
    }
    void field(string text,Color colour=amber) {
        cells.push_back({{},{},std::move(text),colour});
    }
    void draw(const Type &type,float x,float y,float size,float anchor=0,float room=0) const {
        if (cells.empty()) return;
        auto cap=[&](const string &key) { return key.empty() ? 0.f : width(type.bold,key,size)+1.35f*size; };
        float length=0;
        for (const auto &cell:cells)
            length+=cap(cell.key)+cap(cell.second)+width(type.bold,cell.label,size)+1.48f*size;
        if (room<=0) room=GetScreenWidth()*.94f;
        if (length>room) {
            size*=room/length;
            length=room;
        }
        x-=length*anchor;
        const float mid=y+1.1f*size;
        graphite(x,y,length,2.2f*size);
        for (const auto &cell:cells) {
            if (&cell!=&cells.front()) {
                box(x,y+.34f*size,1,1.52f*size,rgb(0x111214));
                box(x+1,y+.34f*size,1,1.52f*size,rgb(0x656669));
            }
            x+=.74f*size;
            for (const auto *key:{&cell.key,&cell.second}) {
                if (key->empty()) continue;
                keycap(type.bold,*key,x,mid,size);
                x+=cap(*key);
            }
            const float length=width(type.bold,cell.label,size);
            if (cell.key.empty())
                menus::UI::surface(menus::pixels({x-.4f*size,mid-.8f*size,length+.8f*size,1.6f*size}),menus::deep,true);
            write(type.bold,cell.label,x,mid-.55f*size,size,cell.colour);
            x+=length+.74f*size;
        }
    }
};

TargetLabel employee(const Person &p) { return {p.name,p.title,status(p.duty)}; }

void outlined(Font font,const string &text,float x,float y,float size,Color colour) {
    const float edge=std::max(1.f,std::round(size*.074f));
    for (Vector2 offset:{Vector2{-edge,0},{edge,0},{0,-edge},{0,edge}})
        write(font,text,x+offset.x,y+offset.y,size,rgb(0x080a0c,222));
    write(font,text,x,y,size,colour);
}

void drawIdentity(const Type &type,const TargetLabel &label,Rectangle r,float size) {
    if (label.name.empty() && label.detail.empty() && label.duty.empty()) return;
    const float pad=.65f*size;
    const float line=r.height*.5f;
    const float duty=label.duty.empty() ? 0 : width(type.bold,label.duty,size)+2*pad;
    const auto name=fit(type.bold,label.name,size,r.width-2*pad-duty);
    const auto detail=fit(type.regular,label.detail,size,r.width-2*pad);
    const float text=std::max(width(type.bold,name,size)+duty,width(type.regular,detail,size));
    const float span=std::min(r.width,text+2*pad);
    r.x+=(r.width-span)*.5f;
    r.width=span;
    if (detail.empty()) {
        r.y+=.36f*line;
        r.height=1.28f*line;
    }
    // The target stays visible through the tint. Contrast comes from the letter outlines.
    const auto panel=menus::pixels(r);
    DrawRectangleRec(panel,rgb(0x11151a,95));
    menus::UI::rim(panel,rgb(0xf0f0ec,83),rgb(0x080a0c,122));
    const float mid=r.y+(detail.empty() ? r.height : line)*.5f;
    const float left=r.x+pad;
    if (duty) {
        const float x=r.x+r.width-duty-pad*.5f;
        box(x,mid-line*.45f,duty,line*.9f,rgb(0x081518,78));
        outlined(type.bold,label.duty,x+pad,mid-.53f*size,size,rgb(0xc3ffda));
    }
    outlined(type.bold,name,left,mid-.53f*size,size,WHITE);
    if (!detail.empty())
        outlined(type.regular,detail,left,r.y+1.5f*line-.56f*size,size,rgb(0xf2f4f6));
}

void statusPanel(const Type &type,const Snapshot &state,const string &project,const string &address,
                 bool mobile,bool hints,bool pad) {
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
    const string requests=counts ? std::to_string(state.attention.size())+" waiting" : "";

    // Reserve the lamp, grooves and address before fitting the variable project name.
    const float size=(mobile ? 12 : 18)*unit;
    const float gap=.55f*size;
    const float modeWidth=width(type.bold,mode,size);
    const float slot=width(type.mono,address,size)+1.4f*gap;
    const float workWidth=width(type.bold,running,size);
    const float shortcut=waiting && !mobile && !pad ? width(type.bold,"F",size)+size+gap : 0;
    const float fixed=5*gap+.76f*size+modeWidth+slot+
                      (counts ? 4*gap+workWidth+width(type.bold,requests,size)+shortcut : 0);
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
        if (shortcut) {
            keycap(type.bold,"F",x,middle,fontSize);
            x+=shortcut*ratio;
        }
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
        case Use::Forks: return "Compare forks";
        case Use::Seat: return rollingChair(e) ? "Ride chair" : "Sit down";
        case Use::Cart: return "Push cart";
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
    if (IsKeyPressed(KEY_T) || pad.pressed(PadButton::South)) return true;
    if (!prefs.touchLayout() || padHints) {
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
    write(signs->fonts.mono,"v" SA_VERSION,x,y+177*s,17*s,faded);
    string label=!state->online ? state->connection : "";
    if (label.empty()) label=!renderer ? "Preparing office equipment" :
        options.training ? "Opening training office" : state->online ? "Opening "+state->server : "Connecting to OpenCode";
    write(small,fit(small,label,25*s,w*.82f),x,y+102*s,25*s,paper);
    if (renderer && !state->online && !options.training) {
        if (prefs.touchLayout() && !padHints) {
            const auto button=trainingButton();
            const bool pressed=trainingTap.finger>=0 && !trainingTap.dragged &&
                CheckCollisionPointRec({trainingTap.startX,trainingTap.startY},button);
            menus::UI::surface(button,rgb(0x4e5053),pressed);
            signs->fonts.icons.draw(Icon::Tools,{button.x+15*s,button.y+9*s,60*s,60*s});
            write(large,"Training office",button.x+90*s,button.y+21*s,31*s,paper);
        } else {
            Controls choices;
            choices.add(padHints ? "A" : "T","Open training office");
            choices.add(padHints ? "B" : "Esc","Quit");
            choices.draw(signs->fonts,x,y+210*s,21*s);
        }
    }
}

void TouchControls::drawPrompts(const Type &type) const {
    if (!visible) return;
    const float s=layout.scale;
    drawIdentity(type,target.identity,layout.identity,12*s);
    for (unsigned i=0;i<target.count;++i) {
        const auto bounds=layout.prompts[i];
        const auto &label=target.prompts[i].label;
        const float available=bounds.width-8*s;
        const bool down=std::ranges::any_of(fingers,[&](const Finger &finger) {
            return finger.role==Role::Prompt && finger.prompt==i;
        });
        const float mid=bounds.y+bounds.height*.5f+(down ? 2*s : 0);
        const float size=width(type.bold,label,13*s)>available ? 11*s : 13*s;
        auto line=[&](const string &text,float centreY) {
            const float x=bounds.x+(bounds.width-width(type.bold,text,size))*.5f;
            const float y=centreY-size*.5f;
            outlined(type.bold,text,x,y,size,down ? amber : paper);
        };
        if (width(type.bold,label,size)<=available) {
            line(label,mid);
            continue;
        }
        auto split=label.rfind(' ');
        while (split!=string::npos && split && width(type.bold,label.substr(0,split),size)>available)
            split=label.rfind(' ',split-1);
        if (split==string::npos || !split) line(fit(type.bold,label,size,available),mid);
        else {
            line(label.substr(0,split),mid-.65f*size);
            line(fit(type.bold,label.substr(split+1),size,available),mid+.65f*size);
        }
    }
}

void TouchTarget::addObject(const Entity &item,const PropState &prop,const Person *subject,bool nearby) {
    using P=PromptAction;
    if ((item.use==Use::Screen || item.use==Use::Tray) && subject && nearby) {
        identity=employee(*subject);
        if (item.use==Use::Tray && use) add(P::Use,action(item,prop));
        add(P::Inspect,"Inspect");
    } else if (item.use==Use::Shortcut) {
        if (subject && (use || recall)) identity={"Express door",subject->title,{}};
        if (use) add(P::Use,prop.switched ? "Close door" : "Open door");
    } else if (use) add(P::Use,action(item,prop));
    if (pickup) {
        if (!use && identity.name.empty()) identity={item.label,{},{}};
        add(P::Pickup,"Pick up");
    }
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
    if (tool==Tool::Door && portalMode && hit.kind==HitKind::Wall) {
        // A print belongs to this wall, independently of the session in the nearest suite.
        result.wall={int(std::round(hit.point.x*10)),int(std::round(hit.point.y*10)),int(std::round(hit.point.z*10))};
        return result;
    }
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
        if (object->use==Use::Research) result.experiment=floor->bench.revision;
    }
    if (result.pushing) {
        result.add(P::Use,"Let go");
        return result;
    }
    if (!prefs.hints && loadedNote.empty()) return result;
    if (aligning) return result;
    if (result.command) {
        if (result.use && person) {
            result.identity=employee(*person);
            result.add(P::Use,"Inspect");
        }
        return result;
    }
    if (object && object->use==Use::Cart && result.use) {
        if (result.bell) result.add(P::Use,"Ring for Grumbo");
        else {
            result.add(P::Use,"Push cart");
            result.add(P::Ring,floor->grumbo.cartIndex==result.object ? "Cancel delivery" : "Call Grumbo");
        }
        result.add(P::Pickup,"Pick up");
        return result;
    }
    if (seated && !object) {
        result.add(P::Use,drivingChair() ? "Get off" : "Stand up");
        return result;
    }
    const bool nearby=hit.distance<(tool==Tool::Clipboard ? 15 : 4.2f);
    if (result.person>=0 && targetingGrumbo()) {
        if (nearby) result.identity={"Grumbo",floor->grumbo.task(),{}};
        if (result.use) result.add(P::Use,floor->physics.fallen(hit.index) ? "Help up" : "Tease");
        else if (nearby) result.add(P::Inspect,"Inspect");
    } else if (result.person>=0 && person && nearby) {
        result.identity=employee(*person);
        if (result.revive) result.add(P::Use,"Revive");
        result.add(P::Inspect,"Inspect");
    } else if (object) {
        const auto *subject=object->use==Use::Shortcut ? state->find(result.destination) : person;
        result.addObject(*object,floor->objects[result.object],subject,nearby);
    }
    if (result.person>=0 && result.pickup) result.add(P::Pickup,"Pick up");
    if (tool==Tool::Coffee && hit.distance<3.7f && (targetingGrumbo() || (person && !person->running)))
        result.add(P::Coffee,targetingGrumbo() ? "Give coffee" : "Offer coffee");
    if (tool==Tool::Baton && result.recall) result.add(P::Recall,"Remove prop");
    if ((tool==Tool::Baton && hit.kind!=HitKind::Miss && hit.distance<=2.2f) ||
        (tool==Tool::Door && !portalMode && hit.kind==HitKind::Wall && hit.distance<=16 &&
         std::abs(hit.normal.y)<=.10f && hit.point.y<=3.32f)) {
        // Bind a tap to the aimed spot, including movement along one wall.
        if (hit.kind==HitKind::Wall)
            result.wall={int(std::round(hit.point.x*10)),int(std::round(hit.point.y*10)),int(std::round(hit.point.z*10))};
        if (tool==Tool::Baton) result.add(P::Stamp,"Stamp");
        else if (const auto *dest=state->find(doorTarget);dest && !dest->archived) {
            result.destination=dest->id;
            result.identity={"Express door",dest->title,{}};
            result.add(P::PlaceDoor,"Place door");
        }
    }
    if (tool==Tool::Door && !portalMode) {
        if (result.recall) result.add(P::RemoveDoor,"Remove door");
        else if (!result.count) {
            const auto *dest=state->find(doorTarget);
            result.destination=doorTarget;
            if (dest) result.identity={"Express door",dest->title,{}};
            result.add(P::ChooseDoor,dest ? "Change destination" : "Choose destination");
        }
    }
    return result;
}

void Game::raceHud(const Type &type) const {
    const auto at=player.eye();
    if (!drivingChair() || at.pos.x<10 || at.pos.z<59) return;
    const bool mobile=prefs.touchLayout() && !padHints;
    const float w=GetScreenWidth(),u=mobile ? std::min(w/640,GetScreenHeight()/360.f) : scale();
    const float x=w*.5f, y=(mobile ? 41 : 78)*u;
    char elapsed[32],best[32];
    std::snprintf(elapsed,sizeof elapsed,"%05.2f s",lap.elapsed);
    std::snprintf(best,sizeof best,"%05.2f s",lap.best);
    const auto label=lap.finished ? "Finish" : !lap.running ? "Start" :
                     lap.next==0 ? "Finish line" : "Gate "+std::to_string(lap.next);
    const float s=mobile ? .72f*u : u;
    graphite(x-157*s,y,344*s,41*s);
    centre(type.bold,label,x-91*s,y+10*s,18*s,lap.finished ? mint : amber);
    menus::UI::surface(menus::pixels({x-34*s,y+5*s,106*s,31*s}),menus::deep,true);
    centre(type.mono,elapsed,x+19*s,y+9*s,20*s,paper);
    if (lap.best>0) {
        write(type.bold,"Best",x+78*s,y+12*s,15*s,faded);
        centre(type.mono,best,x+148*s,y+11*s,16*s,paper);
    } else centre(type.bold,"First lap",x+128*s,y+11*s,16*s,faded);
    // Keep the pointer tied to the next physical gate, including when it is behind the driver.
    const V d=at.local(race::gates[lap.next]);
    const Vector2 dir=Vector2Normalize({d.x,d.z});
    const Vector2 p{x-138*s,y+20*s};
    const Vector2 wing{-dir.y,dir.x};
    DrawTriangle(p+dir*(10*s),p-dir*(7*s)-wing*(7*s),p-dir*(7*s)+wing*(7*s),amber);
}

void Game::hud() {
    const bool mobile=prefs.touchLayout() && !padHints;
    if (frame.wrist>.2f || repairTarget>=0) {
        if (mobile) touch.setTarget({});
        return;
    }
    const Type &type=renderer->type();
    float w=GetScreenWidth(),h=GetScreenHeight(),s=scale(),x=w*.5f,y=h*.5f;
    if (!arriving && !car.busy() && !frame.teleport.active() && menu.page()==Page::Closed)
        drawHitMarker(hitMarker,clock,x,y,mobile ? std::max(s,std::min(w/960.f,h/540.f)) : s);
    raceHud(type);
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
    if (frame.portalMode) {
        cross=frame.preview.allowed ? mint : red;
        const float u=mobile ? std::min(w/640,h/360)*.75f : s;
        for (int i:{0,1}) {
            const auto ink=research::portalColour(i);
            const bool set=frame.gates.ends[i].placed();
            const Vector2 centre{x+(i ? 1.f : -1.f)*25*u,y};
            DrawCircleV(centre,9*u,rgb(0x101419,187));
            if (set) DrawRing(centre,7.6f*u,9*u,0,360,24,ink);
            const char *letter=i ? "B" : "A";
            const float size=12*u;
            outlined(type.bold,letter,centre.x-width(type.bold,letter,size)*.5f,y-size*.56f,size,ink);
        }
    }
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
    const bool lab=lift::deckAt(eye)==lift::Deck::Research;
    const string building=lab ? (eye.x<-11 ? "Fork room" : eye.x>11 ? "Chair racing" : "Research lab") :
                          executive ? "Executive office" : floor->level.project;
    if (alarmed || prefs.hints) {
        string address=std::to_string(floor->level.floor+1);
        if (address.size()==1) address.insert(address.begin(),'0');
        if (executive) address=frame.wall.pageLabel();
        statusPanel(type,*state,building,lab ? "-1" : address,mobile,prefs.hints,padHints);
    }
    if (mobile) {
        const float u=std::min(w/640,h/360);
        const auto target=touchTarget();
        touch.setTarget(target);
        touch.drawPrompts(type);
        if (!target.count && ((tool==Tool::Pistol && aligning) || !loadedNote.empty())) {
            TargetLabel label{"Note ready",loadedNote,{}};
            if (tool==Tool::Pistol && aligning) {
                if (lock) label=employee(*p);
                else label={aim.id.empty() ? "No execution selected" : "Target changed",{},{}};
            }
            drawIdentity(type,label,{x-124*u,y+17*u,248*u,36*u},12*u);
            if (lock) hint(type.bold,"Locked",y+56*u,red);
        }
        return;
    }
    const float margin=26*s;
    const auto context=interaction();
    const auto *object=context.object>=0 ? &floor->level.objects[context.object] : nullptr;
    const auto interact=padHints ? "X" : "E";
    const auto lift=padHints ? "Y" : "G";
    const auto fire=padHints ? "RT" : "LMB";
    const auto alternate=padHints ? "LT" : "RMB";
    const auto remove=padHints ? "Down" : "X";
    const bool cart=object && object->use==Use::Cart && hit.distance<=3.45f && !seated &&
                    !floor->physics.holding() && !context.pushing;
    const bool desk=onThrone() && !floor->physics.holding();
    Controls actions;
    TargetLabel identity;
    const bool door=object && object->use==Use::Shortcut;
    if (context.pushing || (drivingChair() && !object)) {
        if (padHints) {
            actions.add("LS","Roll and turn");
            actions.add("B","Brake");
        } else {
            actions.add("W","Roll","S");
            actions.add("A","Turn","D");
        }
        if (!context.pushing) actions.add(padHints ? "L3" : "Shift","Sprint");
        actions.add(interact,context.pushing ? "Let go" : "Get off");
    } else if (context.command) {
        if (p) {
            identity=employee(*p);
            actions.add(interact,"Inspect");
        }
    } else if (object && (object->use==Use::Forks || object->use==Use::Page) && context.use)
        actions.add(interact,action(*object,floor->objects[context.object]));
    else if (seated) actions.add(interact,"Stand up");
    else if (floor->physics.holding()) {
        actions.add(lift,"Drop");
        actions.add(alternate,"Throw");
        actions.add(interact,"Hold to rotate");
        actions.add(padHints ? "Left / Right" : "Wheel","Distance");
    } else if (targetingGrumbo() && hit.distance<4.2f) {
        identity={"Grumbo",floor->grumbo.task(),{}};
        if (context.use) actions.add(interact,floor->physics.fallen(hit.index) ? "Help up" : "Tease");
        if (context.pickup) actions.add(lift,"Pick up");
        if (tool==Tool::Coffee && hit.distance<3.7f) actions.add(fire,"Give coffee");
    } else if (p && (lock || hit.distance<(tool==Tool::Clipboard ? 15 : 4.2f))) {
        identity=employee(*p);
        const bool person=hit.kind==HitKind::Person;
        if (context.revive) actions.add(interact,"Revive with defibrillator");
        else if (person && tool==Tool::Coffee && hit.distance<3.7f && !p->running) actions.add(fire,"Offer work over coffee");
        else if (object && object->use==Use::Tray && context.use) actions.add(interact,"Queue an instruction");
        else if (context.deliver) actions.add(fire,"Deliver prepared note");
        else if (person && tool==Tool::Grab) {
            actions.add(fire,"Hold to pick up");
            actions.add(alternate,"Push");
        } else if (person && tool==Tool::Pistol && p->running) {
            if (lock) actions.add(fire,"Interrupt execution");
            else actions.add(alternate,"Hold to aim");
        } else if (person && context.use) actions.add(interact,"Talk");
        actions.add(padHints ? "R3" : "T","Inspect");
    } else if (object && (hit.distance<=3.45f || (door && context.recall))) {
        const auto &prop=floor->objects[context.object];
        if (object->use==Use::Cart) {
            const string call=floor->grumbo.cartIndex==context.object ? "Cancel delivery" : "Call Grumbo";
            if (!context.bell) actions.add(interact,"Push cart");
            actions.add(context.bell ? interact : padHints ? "RB" : "B",call);
        } else if (door) {
            const auto *dest=state->find(prop.target);
            identity={"Express door",dest ? dest->title : "",{}};
            if (!passage.request.empty()) actions.field("Travelling");
            else if (context.use) {
                if (prop.switched && prop.time>=1)
                    actions.field(passage.distance<=.49f ? "Step back, then walk through" : "Walk through");
                actions.add(interact,prop.switched ? "Close" : "Open");
            } else if (hit.distance<=3.45f) actions.field("Office closed");
            if (context.recall) actions.add(alternate,"Remove door");
        } else if (context.use) {
            const auto label=action(*object,prop);
            if (!label.empty()) actions.add(interact,label);
        } else if (context.pickup) identity={object->label,{},{}};
        if (context.pickup) actions.add(lift,"Pick up");
    }
    if (prefs.hints || lock || !loadedNote.empty()) {
        const float top=y+42*s;
        const bool named=!identity.name.empty() || !identity.detail.empty() || !identity.duty.empty();
        if (named) drawIdentity(type,identity,{x-250*s,top,500*s,58*s},19*s);
        actions.draw(type,x,top+(named ? 62*s : 0),18*s,.5f);
    }

    if (prefs.hints) {
        Controls equipment, shortcuts;
        if (!padHints && !officeToy(tool)) equipment.add(std::to_string(int(tool)+1),{});
        equipment.field(toolName(tool),paper);
        if (tool==Tool::Door && (!padHints || (!cart && !desk && !context.pushing)))
            equipment.add(padHints ? "RB" : "P",portalMode ? "Doors" : "Portals");
        if (player.flying()) equipment.field("Noclip");
        if (coffee>0) equipment.field("Caffeinated");
        const float room=x-margin-5*s;
        equipment.draw(type,margin,h-margin-42*s,19*s,0,room);
        if (desk) {
            shortcuts.add(padHints ? "RB" : "M","Arrange");
            shortcuts.add("Up","Seat","Down");
            shortcuts.add(padHints ? "Left" : "PgUp","Page",padHints ? "Right" : "PgDn");
        } else if (padHints) {
            shortcuts.add("LB","Wheel");
            if (tool!=Tool::Door && !cart && !context.pushing) shortcuts.add("RB","Equipment");
            shortcuts.add("View","Dispatch");
            shortcuts.add("Start","Settings");
        } else if (executive) {
            shortcuts.add("PgUp","Change page","PgDn");
            shortcuts.add("F6","Atrium");
        } else {
            shortcuts.add("Tab","Dispatch");
            shortcuts.add("Q","Equipment");
            shortcuts.add("Z","Wheel");
            shortcuts.add("F1","Help");
        }
        shortcuts.draw(type,w-margin,h-margin-38*s,17*s,1,room);
    }
    Controls extra;
    if (frame.portalMode) {
        extra.add(fire,frame.gates.ends[0].placed() ? "Move A" : "Place A");
        extra.add(alternate,frame.gates.ends[1].placed() ? "Move B" : "Place B");
        if (frame.gates.labelled() && (!padHints || !desk)) extra.add(remove,"Clear");
    } else if (!loadedNote.empty()) {
        extra.field("Note ready");
        extra.field(fit(type.bold,loadedNote,17*s,w*.47f),paper);
        if (!padHints || (!desk && tool!=Tool::Baton)) extra.add(padHints ? "Down" : "Del","Clear");
    } else if (tool==Tool::Door && !(door && context.recall)) {
        if (auto *dest=state->find(doorTarget)) {
            extra.field("Destination");
            extra.field(fit(type.bold,dest->title,17*s,w*.47f),paper);
            extra.add(alternate,"Change");
        } else extra.add(alternate,"Choose a destination");
    } else if (tool==Tool::Pistol && aligning) {
        if (lock) {
            extra.field("Locked",red);
            extra.field(p->address,paper);
        } else extra.field(aim.id.empty() ? "Aim at a running employee" : "Release aim to change target");
    } else if (tool==Tool::Grab && !floor->physics.holding() && !p) {
        extra.add(fire,"Hold to pick up");
        extra.add(alternate,"Push");
    } else if (tool==Tool::Shotgun || tool==Tool::Cannon) {
        extra.add(fire,tool==Tool::Shotgun ? "Spread shot" : "Charge and fire");
        extra.add(alternate,"Aim");
    } else if (officeToy(tool)) {
        extra.add(fire,tool==Tool::Plane ? "Throw" : tool==Tool::Extinguisher ? "Spray" : "Fire");
        extra.add(alternate,"Stow");
    } else if (tool==Tool::Baton) {
        extra.field(approved ? "ACCEPTÉ" : "REFUSÉ");
        extra.add(fire,"Stamp");
        extra.add(alternate,"Change ink");
        if (context.recall && (!padHints || !desk)) extra.add(remove,"Remove prop");
    } else if (tool==Tool::Hands && clock<12 && !context.pushing && !floor->physics.holding()) {
        extra.add(padHints ? "LT" : "R","Prepare a note");
        if (actions.cells.empty()) extra.add(interact,"Use");
        if (!padHints || !desk) extra.add(padHints ? "Up" : "C","Hold to watch");
    }
    if (prefs.hints || !loadedNote.empty() || aligning)
        extra.draw(type,margin,h-margin-84*s,17*s);
}

void Game::overlay() {
    if (!renderer || menu.page()!=Page::Closed || wheel.open()) return;
    auto &type=renderer->type();
    if (prefs.touchLayout() && !padHints) {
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
