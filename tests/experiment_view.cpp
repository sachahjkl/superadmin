#include "experiment_view.hpp"
#include "research.hpp"
#include <rlgl.h>
#include <cassert>
#include <cstdio>

int main() {
    using namespace office;
    using namespace office::research;
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(320,240,"Research render test");
    assert(IsWindowReady());
    RenderTexture2D target=LoadRenderTexture(320,240);
    struct Sample {
        int lit=0,red=0,green=0;
        Color centre{};
    };
    auto render=[&](V eye,V aim,float time,bool detailed,bool gates,float pull,float progress,
                    float gravity=1,bool depth=false) {
        BeginTextureMode(target);
        ClearBackground(BLACK);
        BeginMode3D({eye,aim,up,60,CAMERA_PERSPECTIVE});
        drawExperiments({eye},time,gravity,pull,gates,progress,{1.2f,1.5f,.9f},detailed);
        if (depth) {
            V direction=Vector3Normalize(aim-eye);
            DrawCube(eye+direction, .3f,.3f,.3f,RED);
            rlDrawRenderBatchActive();
            DrawCube(eye+direction*2,.4f,.4f,.4f,BLUE);
        }
        EndMode3D();
        EndTextureMode();
        auto image=LoadImageFromTexture(target.texture);
        Sample result;
        for (int y=0;y<240;++y) for (int x=0;x<320;++x) {
            Color pixel=GetImageColor(image,x,y);
            result.red+=pixel.r;
            result.green+=pixel.g;
            if (pixel.r+pixel.g+pixel.b>5) ++result.lit;
        }
        result.centre=GetImageColor(image,160,120);
        UnloadImage(image);
        return result;
    };
    for (bool detailed:{false,true}) {
        V left=west+V{4,0,0},right=east-V{4,0,0};
        auto a=render(left,west,.1f,detailed,true,0,-1);
        auto b=render(right,east,.1f,detailed,true,0,-1);
        assert(a.lit>15000 && b.lit>15000);
        assert(a.green>a.red && b.red>b.green);
        assert(a.green!=render(left,west,.7f,detailed,true,0,-1).green);
        assert(!render(left,west,0,detailed,false,0,-1).lit);
        assert(!render({10,1.34f,69},west,0,detailed,true,0,-1).lit);
        assert(!render({-12,1,69},west,0,detailed,true,24,.4f).lit);
        auto depth=render(left,west,0,detailed,true,0,-1,1,true);
        assert(depth.centre.r>depth.centre.b);
        V lab{0,1.62f,76};
        auto in=render(lab,field,.41f,detailed,false,24,-1);
        auto out=render(lab,field,.41f,detailed,false,-15,-1);
        assert(in.lit && out.lit && in.green>in.red && out.red>out.green);
        V printer{6.5f,1.62f,69};
        assert(render(printer,bed,.4f,detailed,false,0,.5f).lit>1000);
        assert(!render(printer,bed,.4f,detailed,false,0,1).lit);
        for (float gravity:{0.f,.16f,1.8f})
            assert((render(lab,{0,0,71},.5f,detailed,false,0,-1,gravity).lit>0)==detailed);
        std::printf("effects=%d: portal pixels %d / %d; flux pixels %d / %d\n",
                    detailed,a.lit,b.lit,in.lit,out.lit);
    }
    UnloadRenderTexture(target);
    CloseWindow();
}
