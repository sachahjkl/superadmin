#include "experiment_view.hpp"
#include "portal_draw.hpp"
#include "research.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace office;
using namespace office::research;

struct Sample {
    int lit=0,red=0,green=0,room=0,marker=0;
    float markerX=0;
    Color centre{},corner{};
};

Sample sample(Texture texture) {
    auto image=LoadImageFromTexture(texture);
    assert(image.data && image.width==320 && image.height==240);
    Sample result;
    for (int y=0;y<240;++y) for (int x=0;x<320;++x) {
        const Color pixel=GetImageColor(image,x,y);
        result.red+=pixel.r;
        result.green+=pixel.g;
        if (pixel.r+pixel.g+pixel.b>5) ++result.lit;
        if (pixel.g>190 && pixel.r<15 && pixel.b<15) ++result.room;
        if (pixel.b>190 && pixel.r<15 && pixel.g<15) {
            ++result.marker;
            result.markerX+=x;
        }
    }
    if (result.marker) result.markerX/=result.marker;
    result.centre=GetImageColor(image,160,120);
    result.corner=GetImageColor(image,2,2);
    UnloadImage(image);
    return result;
}

void portalViews(RenderTexture target) {
    PortalDrawing draw;
    const Level level;
    const Visibility visibility;
    const PortalWindow screen{320,240};
    const Opening entry{{{0,1.22f,0}},0};
    const Opening exit{{{10,1.22f,-10},ry(PI)},1};
    const Link link{entry,exit};
    const Color green{0,240,0,255},blue{0,0,255,255},red{255,0,0,255};
    auto render=[&](Pose eye,bool block=false,bool nested=false) {
        const View view{eye,65,4.f/3};
        const auto apertureA=aperture(view,entry,level,visibility);
        assert(apertureA);
        const auto destination=apertureA->destination(view,link);
        const PortalWindow crop{apertureA->ndc,320,240,{}};
        const PortalWindow same{apertureA->ndc,320,240,{0,crop.width,crop.height,1,7}};
        assert(crop.width==same.width && crop.height==same.height);
        const auto remote=LoadRenderTexture(crop.width,crop.height);
        const PortalImage image{remote.texture,crop};
        const Opening inner{{{10,1.22f,-11}},2};
        const auto targetB=LoadRenderTexture(160,120);
        const PortalImage nestedImage{targetB.texture,{160,120}};
        if (nested) {
            BeginTextureMode(targetB);
            ClearBackground(blue);
            DrawRectangle(0,0,48,120,red);
            EndTextureMode();
        }
        BeginTextureMode(remote);
        crop.restrictDrawing();
        ClearBackground(MAGENTA);
        BeginMode3D(destination.camera);
        rlSetMatrixProjection(crop.projection(destination));
        // Red backs the exit. It hides the entire view if the projection uses an ordinary near plane.
        DrawCube({10,1.22f,-9.9f},60,30,.08f,red);
        DrawCube({10,1.22f,-14},140,50,.08f,green);
        DrawCube({10.48f,1.22f,-12},.28f,.61f,.07f,blue);
        if (nested) draw.draw(crop,destination,inner,portalColour(0),.5f,&nestedImage);
        EndMode3D();
        rlDisableScissorTest();
        EndTextureMode();

        BeginTextureMode(target);
        ClearBackground(BLACK);
        BeginMode3D(view.camera);
        if (block) DrawCube({0,1.22f,1.5f},.39f,2,.4f,red);
        DrawCube({0,1.22f,-.2f},30,20,.1f,rgb(0x606060));
        draw.draw(screen,view,entry,portalColour(0),.5f,&image);
        EndMode3D();
        EndTextureMode();
        UnloadRenderTexture(remote);
        UnloadRenderTexture(targetB);
        return sample(target.texture);
    };
    const Pose centre{{0,1.22f,3.8f}};
    const auto flat=render(centre);
    std::printf("Portal: %d room pixels, %d marker pixels at %.1f, centre %d %d %d\n",
                flat.room,flat.marker,flat.markerX,flat.centre.r,flat.centre.g,flat.centre.b);
    assert(flat.centre.g>200 && flat.room>8000 && flat.marker>80 && flat.corner.g==96);
    const auto moved=render({{.34f,1.22f,3.8f}});
    const float focal=120/std::tan(32.5f*DEG2RAD);
    assert(std::abs(flat.markerX-(159.5f+.48f*focal/5.8f))<1.6f);
    assert(std::abs((flat.markerX-moved.markerX)-.34f*focal/5.8f)<1.6f);
    const auto blocked=render(centre,true);
    assert(blocked.centre.r==255 && blocked.room>1400 && blocked.room<flat.room);
    const auto nested=render(centre,false,true);
    assert(nested.centre.b>240 && nested.marker>1500 && nested.room>0);
    for (float distance:{.042f,.007f,.00055f}) {
        const auto close=render({{0,1.22f,distance}});
        assert(close.centre.g>220 && close.room>70000 && close.corner.g>220);
    }
    const auto grazing=render({{-.66f,1.22f,.13f},ry(-1.16f)});
    assert(grazing.room>12000 && grazing.centre.g>200);
}

void experiments(RenderTexture target) {
    auto render=[&](V eye,V aim,float time,bool detailed,float pull,float progress,float gravity=1) {
        BeginTextureMode(target);
        ClearBackground(BLACK);
        BeginMode3D({eye,aim,up,60,CAMERA_PERSPECTIVE});
        drawExperiments({eye},time,gravity,pull,progress,{1.2f,1.5f,.9f},detailed);
        EndMode3D();
        EndTextureMode();
        return sample(target.texture);
    };
    for (bool detailed:{false,true}) {
        assert(!render({-12,1,69},west,0,detailed,24,.4f).lit);
        V lab{0,1.62f,76};
        auto in=render(lab,field,.41f,detailed,24,-1);
        auto out=render(lab,field,.41f,detailed,-15,-1);
        assert(in.lit && out.lit && in.green>in.red && out.red>out.green);
        V printer{6.5f,1.62f,69};
        assert(render(printer,bed,.4f,detailed,0,.5f).lit>1000);
        assert(!render(printer,bed,.4f,detailed,0,1).lit);
        for (float gravity:{0.f,.16f,1.8f})
            assert((render(lab,{0,0,71},.5f,detailed,0,-1,gravity).lit>0)==detailed);
        std::printf("effects=%d: flux pixels %d in, %d out\n",detailed,in.lit,out.lit);
    }
}
} // namespace

int main() {
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(320,240,"Research render test");
    assert(IsWindowReady());
    rlSetClipPlanes(office::viewNearPlane,office::farPlane);
    const RenderTexture target=LoadRenderTexture(320,240);
    portalViews(target);
    experiments(target);
    UnloadRenderTexture(target);
    CloseWindow();
}
