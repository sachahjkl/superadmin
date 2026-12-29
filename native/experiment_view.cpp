#include "experiment_view.hpp"
#include "research.hpp"
#include <rlgl.h>

namespace office::research {
namespace {

constexpr Color jade=rgb(0x54f7d8), copper=rgb(0xff823d), pearl=rgb(0xfff9d5);

float cycle(float x) { return x-std::floor(x); }

Color tint(Color c,float alpha) {
    c.a=static_cast<unsigned char>(255*std::clamp(alpha,0.f,1.f));
    return c;
}

void vertex(V v,Color color) {
    rlColor4ub(color.r,color.g,color.b,color.a);
    rlVertex3f(v.x,v.y,v.z);
}

void strip(V a,V b,V c,V d,Color start,Color end) {
    rlCheckRenderBatchLimit(4);
    vertex(a,start);
    vertex(b,start);
    vertex(c,end);
    vertex(d,end);
}

// A camera-facing ribbon keeps its width on devices that only support one-pixel lines.
void ribbon(V eye,V a,V b,float width,Color start,Color end) {
    const V side=Vector3Normalize(Vector3CrossProduct(b-a,eye-a))*(width*.5f);
    strip(a-side,a+side,b+side,b-side,start,end);
}

void flux(V eye,float time,float pull,bool detailed) {
    const int count=detailed?12:6;
    const float direction=pull>0?1.f:-1.f;
    const Color color=pull>0?jade:copper;
    for (int i=0;i<count;++i) {
        float angle=i*(2*PI/count);
        V radial{std::cos(angle),0,std::sin(angle)};
        auto point=[&](float t) {
            float radius=.54f+1.6f*(1-t)*(.7f+.3f*std::sin(t*PI));
            return V{magnet.x,.07f+t*(magnet.y-.08f),magnet.z}+radial*radius;
        };
        float head=cycle(time*.68f+i*.381966f);
        float t=direction>0?head:1-head;
        V tip=point(t);
        const int steps=detailed?5:2;
        for (int j=1;j<=steps;++j) {
            float u=float(j)/steps;
            V tail=point(std::clamp(t-direction*.27f*u,0.f,1.f));
            ribbon(eye,tip,tail,.035f,tint(j==1?pearl:color,.9f*(1-u+1.f/steps)),tint(color,.9f*(1-u)));
            tip=tail;
        }
    }
}

void gravityMark(V eye,float time,float gravity) {
    float wave=cycle(time*.66f);
    float radius=2.16f+.15f*(gravity>1?1-wave:wave);
    Color color=tint(gravity>1?copper:jade,.58f*std::sin(wave*PI));
    for (int i=0;i<16;++i) {
        float angle=i*PI/8;
        V centre{magnet.x+radius*std::sin(angle),.024f,magnet.z+radius*std::cos(angle)};
        V tangent{.17f*std::cos(angle),0,-.17f*std::sin(angle)};
        ribbon(eye,centre-tangent,centre+tangent,.034f,color,color);
    }
}

void fabrication(V eye,float time,float progress,V size,bool detailed) {
    float height=size.y*progress;
    V half{size.x*.5f,0,size.z*.5f};
    V top=bed+up*(height+.008f);
    V corners[]={{-half.x,0,-half.z},{half.x,0,-half.z},{half.x,0,half.z},{-half.x,0,half.z}};
    for (int i=0;i<4;++i) {
        V a=corners[i],b=corners[(i+1)%4];
        if (Vector3DotProduct(eye-top,a+b)<0) continue;
        strip(bed+b,bed+a,top+a,top+b,tint(jade,.13f),tint(jade,.43f));
        if (detailed) {
            for (int layer=1;layer<=16;++layer) {
                V origin=bed+up*(layer*size.y/17);
                if (origin.y>=top.y) break;
                ribbon(eye,origin+a,origin+b,.006f,tint(jade,.42f),tint(jade,.42f));
            }
        }
        ribbon(eye,top+a,top+b,.014f,pearl,jade);
        ribbon(eye,bed+a,top+a,.012f,tint(jade,.3f),jade);
    }
    float sweep=2*std::abs(2*cycle(time*1.35f)-1)-1;
    V bead=top+V{half.x*sweep,0,half.z*std::sin(time*2.7f)};
    V nozzle=bead+up*.036f;
    // The fixed feed on the carriage supplies the moving deposition tip.
    V feed=bed+V{.46f,2.07f,-.5f};
    ribbon(eye,feed,nozzle,.025f,tint(copper,.32f),pearl);
    ribbon(eye,nozzle+up*.075f,nozzle,.064f,copper,pearl);
    ribbon(eye,nozzle,bead,.022f,pearl,pearl);
    ribbon(eye,{top.x-half.x,bead.y,bead.z},bead,.023f,copper,pearl);
}

} // namespace

void drawExperiments(Pose eye,float time,float gravity,float pull,float progress,V printSize,bool effects) {
    V at=eye.pos;
    if (std::abs(at.x)>11 || at.z<62 || at.z>85 || at.y<0 || at.y>6.4f) return;
    auto near=[&](V centre,float range) { return Vector3DistanceSqr(at,centre)<range*range; };
    const bool flow=pull!=0 && near(magnet,15);
    const bool floor=gravity!=1 && effects && near(field,13);
    const bool printing=progress>=0 && progress<1 && near(bed,15);
    if (!flow && !floor && !printing) return;

    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    rlTexCoord2f(0,0);
    if (floor) gravityMark(at,time,gravity);
    if (flow) flux(at,time,pull,effects);
    if (printing) fabrication(at,time,progress,printSize,effects);
    rlColor4ub(255,255,255,255);
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

} // namespace office::research
