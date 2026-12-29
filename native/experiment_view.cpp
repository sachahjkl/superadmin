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

void membrane(V eye,V centre,float time,bool detailed) {
    const float sign=centre.x<0?1.f:-1.f;
    if ((eye.x-centre.x)*sign<0) return;
    const Color rim=sign>0?jade:copper;
    const Color remote=sign>0?copper:jade;
    const Color deep=sign>0?rgb(0x092341):rgb(0x421836);
    const int count=detailed?32:16, layers=detailed?12:5;
    const float phase=time*.46f*sign;

    // Both frames use local +Z toward the room. Keep the outside contour rectangular.
    struct Spoke { float x,y,cosine,sine; };
    Spoke spokes[32];
    for (int i=0;i<count;++i) {
        float angle=i*(2*PI/count);
        float x=std::cos(angle),y=std::sin(angle);
        float edge=std::max(std::abs(x),std::abs(y));
        spokes[i]={x/edge,y/edge,x,y};
    }
    auto contour=[&](V *points,float r) {
        const float turn=(1-r)*sign*.92f;
        const float c=std::cos(turn),s=std::sin(turn);
        const float wave=std::sin(2*PI*(phase+r));
        for (int i=0;i<count;++i) {
            const auto [x,y,u,v]=spokes[i];
            const float flute=1+.14f*wave*(1-8*u*u*v*v);
            float a=r*x+(1-r)*flute*(c*u-s*v);
            float b=r*y+(1-r)*flute*(s*u+c*v);
            float depth=r*(1-r)*(.29f+.12f*wave*u*v);
            points[i]=centre+V{sign*depth,b*r*portalHeight*.5f,-sign*a*r*portalWidth*.5f};
        }
    };
    V first[32],second[32];
    V *outer=first,*inner=second;
    contour(outer,1);
    Color previous=tint(rim,.93f);
    for (int j=1;j<=layers;++j) {
        float r=1-float(j)/layers;
        contour(inner,r);
        float band=.5f+.5f*std::cos(2*PI*(3*r+phase));
        Color shade=ColorLerp(deep,rim,.04f+.51f*r*r+.2f*band*band);
        Color next=tint(ColorLerp(shade,remote,.52f*std::pow(1-r,4.f)),.67f+.21f*r);
        for (int i=0;i<count;++i) {
            int k=(i+1)%count;
            strip(outer[i],outer[k],inner[k],inner[i],previous,next);
        }
        std::swap(outer,inner);
        previous=next;
    }
    // A pulse contracts at one end as its matching colour expands at the other.
    for (int n=0;n<2;++n) {
        float r=cycle(n*.5f-phase);
        contour(outer,r);
        contour(inner,std::max(0.f,r-.024f));
        Color light=tint(n?pearl:remote,.94f*std::sin(r*PI));
        for (int i=0;i<count;++i) {
            if (i%(count/4)==0) continue;
            int k=(i+1)%count;
            strip(outer[i],outer[k],inner[k],inner[i],light,light);
        }
    }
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

void drawExperiments(Pose eye,float time,float gravity,float pull,bool portals,float progress,V printSize,bool effects) {
    V at=eye.pos;
    if (std::abs(at.x)>11 || at.z<62 || at.z>85 || at.y<0 || at.y>6.4f) return;
    auto near=[&](V centre,float range) { return Vector3DistanceSqr(at,centre)<range*range; };
    const bool a=portals && near(west,19),b=portals && near(east,19);
    const bool flow=pull!=0 && near(magnet,15);
    const bool floor=gravity!=1 && effects && near(field,13);
    const bool printing=progress>=0 && progress<1 && near(bed,15);
    if (!a && !b && !flow && !floor && !printing) return;

    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    rlTexCoord2f(0,0);
    if (a) membrane(at,west,time,effects);
    if (b) membrane(at,east,time,effects);
    if (floor) gravityMark(at,time,gravity);
    if (flow) flux(at,time,pull,effects);
    if (printing) fabrication(at,time,progress,printSize,effects);
    rlColor4ub(255,255,255,255);
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

} // namespace office::research
