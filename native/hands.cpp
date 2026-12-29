#include "building.hpp"
#include <rlgl.h>
#include <cstdio>
#include <stdexcept>

namespace office {
namespace {

void vertex(const Arm &arm,Vector2 pixel,float u,float v) {
    Vector2 at=arm.point(pixel);
    rlTexCoord2f(u,v);
    rlVertex2f(at.x,at.y);
}

// These strips follow the near thumb. The fingers on the other side stay behind the handle.
void thumb(const Arm &arm,Texture texture,Color light,std::initializer_list<Vector3> outline) {
    rlSetTexture(texture.id);
    rlBegin(RL_QUADS);
    for (float drop:{6.f,3.f,0.f}) {
        const auto at=[&](float x,float y) { vertex(arm,{x-0.4f*drop,y+drop},x/texture.width,y/texture.height); };
        if (drop>0) rlColor4ub(0,0,0,drop>4 ? 45 : 64);
        else rlColor4ub(light.r,light.g,light.b,255);
        for (auto b=outline.begin()+1;b!=outline.end();++b) {
            const auto &a=b[-1];
            at(a.x,a.y);
            at(a.x,a.z);
            at(b->x,b->z);
            at(b->x,b->y);
        }
    }
    rlEnd();
    rlSetTexture(0);
}

void digits(int value,float x,float y,float scale) {
    constexpr int mask[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    for (int digit:{value/10,value%10}) {
        auto segment=[&](int bit,float sx,float sy,float w,float h) {
            if (mask[digit]&(1<<bit))
                DrawRectangleRec({x+scale*sx,y+scale*sy,w*scale,h*scale},rgb(0xd4e6ec));
        };
        segment(0,5,0,20,5);
        segment(1,25,4,5,20);
        segment(2,25,29,5,20);
        segment(3,5,48,20,5);
        segment(4,0,29,5,20);
        segment(5,0,4,5,20);
        segment(6,5,24,20,5);
        x+=37*scale;
    }
}

} // namespace

HandPhotos::HandPhotos(std::array<Image,handFiles.size()> &images) {
    for (size_t i=0;i<images.size();++i) {
        auto &src=images[i];
        auto &texture=textures[i];
        texture=LoadTextureFromImage({src.rgba.data(),src.width,src.height,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
        if (!texture.id) throw std::runtime_error(string("Cannot upload ")+handFiles[i]);
        GenTextureMipmaps(&texture);
        SetTextureFilter(texture,TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(texture,TEXTURE_WRAP_CLAMP);
    }
    display=LoadRenderTexture(240,110);
    if (!display.id) throw std::runtime_error("Cannot create the watch display.");
    SetTextureFilter(display.texture,TEXTURE_FILTER_BILINEAR);
}

HandPhotos::~HandPhotos() {
    for (auto texture:textures) UnloadTexture(texture);
    UnloadRenderTexture(display);
}

void HandPhotos::draw(const Arm &arm,Color light,bool foreground) const {
    if (arm.photo==Photo::None) return;
    auto texture=textures[size_t(arm.photo)];
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    if (arm.extension>0) {
        const float w=float(texture.width),h=float(texture.height);
        rlSetTexture(texture.id);
        rlBegin(RL_QUADS);
        rlColor4ub(light.r,light.g,light.b,255);
        for (auto [top,bottom]:{Vector2{0,Arm::cuff},Vector2{Arm::cuff,h}}) {
            vertex(arm,{0,top},0,top/h);
            vertex(arm,{0,bottom},0,bottom/h);
            vertex(arm,{w,bottom},1,bottom/h);
            vertex(arm,{w,top},1,top/h);
        }
        rlEnd();
        rlSetTexture(0);
    } else if (!foreground) {
        const float w=float(texture.width),h=float(texture.height);
        DrawTexturePro(texture,{0,0,w,h},{arm.position.x,arm.position.y,w*arm.scale,h*arm.scale},
                       arm.pivot*arm.scale,arm.angle*RAD2DEG,light);
    } else if (arm.photo==Photo::Pinch) {
        thumb(arm,texture,light,{{18,54,94},{30,49,93},{45,45,88},{85,44,94},{116,46,100},
                                 {143,48,128},{157,47,154},{172,41,181},{187,32,201},{208,27,232},
                                 {234,30,253},{252,38,265},{290,68,268}});
    } else if (arm.photo==Photo::RightGrip) {
        thumb(arm,texture,light,{{10,114,208},{90,139,220},{145,141,245},{168,149,258},
                                 {178,138,267},{181,124,278},{186,109,282},{196,94,283},
                                 {213,85,285},{226,83,294},{248,88,296},{279,108,306},{320,159,327}});
    } else if (arm.photo==Photo::LeftGrip) {
        thumb(arm,texture,light,{{625,158,343},{711,79,296},{742,76,293},{769,88,289},
                                 {790,110,282},{805,144,277},{810,182,276},{820,192,273},
                                 {871,184,263},{979,168,240}});
    }
    EndBlendMode();
}

void HandPhotos::watch(const Arm &arm,Color light,const WallTime &local,Font font) {
    if (shown!=local.seconds) {
        shown=local.seconds;
        BeginTextureMode(display);
        ClearBackground(rgb(0x252731));
        constexpr const char *names[]={"SU","MO","TU","WE","TH","FR","SA"};
        char date[16];
        std::snprintf(date,sizeof(date),"%s %02d",names[local.weekday],local.day);
        DrawTextEx(font,date,{127,1},31,2,rgb(0xb4ccd6));
        digits(shown/3600,9,38,1.15f);
        digits(shown/60%60,108,38,1.15f);
        digits(shown%60,192,67,.62f);
        for (int y:{54,78}) DrawRectangle(94,y,6,6,rgb(0xd4e6ec));
        EndTextureMode();
    }
    draw(arm,light);
    rlSetTexture(display.texture.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    vertex(arm,{439,365},0,1);
    vertex(arm,{465,379},0,0);
    vertex(arm,{505,345},1,0);
    vertex(arm,{480,332},1,1);
    rlEnd();
    rlSetTexture(0);
}
} // namespace office
