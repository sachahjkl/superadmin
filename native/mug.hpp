#pragma once
#include "scene.hpp"

namespace office::ceramic {

// Profile dimensions are in millimetres. Keep the taper parallel to the wrapped print.
struct Cup {
    float centre, radius, taper, grip, height, depth;
    float inner(float y) const { return radius-5.5f+.07f*y; }
    struct Sample { float y, offset, slope; };
    static constexpr Sample profile[]{
        {-43.5f,-4.5f,.64f},{-38,-2,.28f},{-30,-1.2f,.08f},{-20,-.7f,.035f},
        {21,.735f,.035f},{33,.85f,0},{41,1,.055f},{48,1.8f,.145f},{50,2,.07f}
    };
    float wall(float y) const {
        auto a=profile[0];
        for (auto b:profile) {
            if (b.y>a.y && y<=b.y)
                return radius+a.offset+(b.offset-a.offset)*(y-a.y)/(b.y-a.y);
            a=b;
        }
        return radius+2;
    }
    float slope(float y) const { return wall(y+.5f)-wall(y-.5f); }
    V point(float x,float y,float z) const { return V{centre+x,y,z}*.001f; }
};

constexpr Cup held{0,46.5f,.035f,101,32,6};
constexpr Cup desk{-17,39.5f,.035f,71.5f,28,0};
constexpr Color glaze=rgb(0xfffaf0);

inline void join(Surface &mesh,int sides,bool reverse) {
    const int base=int(mesh.vertices.size())-2*sides;
    for (int i=0;i<sides;++i) {
        const int a=base+i,b=base+(i+1)%sides;
        const int first=reverse ? b : a, next=reverse ? a : b;
        for (int index:{first,first+sides,next, next,first+sides,next+sides})
            mesh.indices.push_back(static_cast<unsigned short>(index));
    }
}

inline void shell(Parts &parts,Cup cup,int sides,int lipSteps) {
    Surface mesh;
    mesh.finish=Finish::Ceramic;
    const auto ring=[&](float radius,float y,float radial,float vertical,Color color=glaze) {
        for (int i=0;i<sides;++i) {
            const float angle=2*PI*i/sides,c=std::cos(angle),s=std::sin(angle);
            mesh.vertices.push_back({cup.point(radius*c,y,radius*s),
                                     Vector3Normalize({radial*c,vertical,radial*s}),color});
        }
        if (int(mesh.vertices.size())>sides) join(mesh,sides,false);
    };
    const float foot=cup.radius-14;
    ring(foot-5,-49,0,-1);
    ring(foot-3,-50,-1,-1);
    ring(foot-2.5f,-51.8f,-.5f,-1,rgb(0xe4d6be));
    ring(foot,-52,0,-1,rgb(0xe4d6be));
    ring(foot+.8f,-51.3f,1,-.2f);
    ring(foot+1,-49,1,-.45f,rgb(0xe9e0d1));
    ring(foot+2,-48,.42f,-1);
    ring(foot+6,-46.5f,.55f,-1);
    for (auto p:cup.profile) ring(cup.radius+p.offset,p.y,1,-p.slope);
    for (int i=1;i<=lipSteps;++i) {
        const float angle=PI*i/lipSteps,c=std::cos(angle),s=std::sin(angle);
        ring(cup.radius+2*c,50+2*s,c,s-.07f*c,s>.65f ? rgb(0xfffef9) : glaze);
    }
    ring(cup.inner(-28),-28,-1,.07f,rgb(0xdfd5c6));
    ring(foot+5.5f,-37,-1,.34f);
    ring(foot+2,-41,-.56f,1);
    ring(foot-5,-43,0,1);
    for (bool inside:{false,true}) {
        const int centre=int(mesh.vertices.size());
        const int start=inside ? centre-sides-1 : 0;
        mesh.vertices.push_back({cup.point(0,inside ? -43 : -49,0),inside ? up : up*(-1.f),glaze});
        for (int i=0;i<sides;++i) {
            const int a=start+i,b=start+(i+1)%sides;
            for (int index:{centre,inside ? b : a,inside ? a : b})
                mesh.indices.push_back(static_cast<unsigned short>(index));
        }
    }
    parts.surfaces.push_back(std::move(mesh));
}

inline void handle(Parts &parts,Cup cup,int sides,int steps,int filletSteps) {
    Surface mesh;
    mesh.finish=Finish::Ceramic;
    const float scale=cup.height/32;
    const float fillet=5*scale;
    const float span=cup.grip-cup.radius-fillet;
    const auto section=[&](float angle,float flare) {
        const float c=std::cos(angle),s=std::sin(angle);
        // A broad thumb rest leads into a tighter bend below the fingers.
        const float y=cup.height*c*(1+.23f*s*s)+2*s*s*c*c;
        const float z=cup.depth*s*s;
        const float reach=s*(1+.15f*c*c+.09f*c*c*c);
        const float dx=span*(c*(1+.15f*c*c+.09f*c*c*c)-s*s*(.30f*c+.27f*c*c));
        const float dy=-cup.height*s*(1+.23f*s*s-.46f*c*c)+4*s*c*(c*c-s*s);
        const V outward=Vector3Normalize({-dy,dx,0});
        const float spread=fillet*(1-std::cos(flare));
        const float offset=fillet*(1-std::sin(flare));
        for (int i=0;i<sides;++i) {
            const float theta=2*PI*i/sides;
            const float across=((7.1f-1.6f*c*c+.5f*c)*scale+spread)*std::cos(theta);
            const float py=y+across*outward.y;
            const float pz=z+((9.6f+1.4f*c)*scale+spread)*std::sin(theta);
            const float radius=cup.wall(py);
            const float wall=std::sqrt(radius*radius-pz*pz);
            const float x=wall+offset+reach*(cup.radius-wall+span)+across*outward.x;
            const V normal=Vector3Normalize({wall,-radius*cup.slope(py),pz});
            mesh.vertices.push_back({cup.point(x,py,pz),normal,glaze});
        }
        if (int(mesh.vertices.size())>sides) join(mesh,sides,true);
    };
    for (int i=filletSteps;i>0;--i) section(0,PI*.5f*i/filletSteps);
    for (int i=0;i<=steps;++i) section(PI*i/steps,0);
    for (int i=1;i<=filletSteps;++i) section(PI,PI*.5f*i/filletSteps);

    const int end=int(mesh.vertices.size())-sides;
    for (int i=sides;i<end;++i) {
        const int row=i-i%sides;
        const V p=mesh.vertices[i].point;
        const V along=Vector3Normalize(p-mesh.vertices[i-sides].point)+
                      Vector3Normalize(mesh.vertices[i+sides].point-p);
        const V around=mesh.vertices[row+(i+1)%sides].point-mesh.vertices[row+(i+sides-1)%sides].point;
        mesh.vertices[i].normal=Vector3Normalize(Vector3CrossProduct(around,along));
    }
    // Hide the boundary even at the midpoint of a polygon on the wall.
    for (int row:{0,end}) for (int i=0;i<sides;++i) mesh.vertices[row+i].point.x-=.00055f;
    parts.surfaces.push_back(std::move(mesh));
}

inline void coffeeSurface(Parts &parts,Cup cup,int sides,int bubbles) {
    Surface mesh;
    mesh.finish=Finish::Ink;
    const float radius=cup.inner(42);
    // Concentric bands turn up at the wall. Crema collects along one side.
    const auto ring=[&](float inset,float height,float slope,Color color,float foam) {
        for (int i=0;i<sides;++i) {
            const float a=2*PI*i/sides,c=std::cos(a),s=std::sin(a);
            const float r=radius-inset-foam*(1+c)*(.9f+.35f*std::sin(7*a)+.15f*std::cos(13*a));
            mesh.vertices.push_back({cup.point(r*c,height,r*s),
                                     Vector3Normalize({-slope*c,1,-slope*s}),color});
        }
        if (int(mesh.vertices.size())>sides) join(mesh,sides,true);
    };
    ring(5,42,0,rgb(0x422316),1.2f);
    ring(3,42.1f,.05f,rgb(0x99572b),1);
    ring(1.2f,42.35f,.2f,rgb(0xe4ac67),.4f);
    ring(.45f,42.8f,.8f,rgb(0xb97439),0);
    ring(-.3f,44,3,rgb(0x613418),0);
    const int centre=int(mesh.vertices.size());
    mesh.vertices.push_back({cup.point(0,42,0),up,rgb(0x301b11)});
    for (int i=0;i<sides;++i)
        for (int index:{centre,(i+1)%sides,i}) mesh.indices.push_back(static_cast<unsigned short>(index));
    parts.surfaces.push_back(std::move(mesh));

    for (int i=0;i<bubbles;++i) {
        const float a=-.86f+1.94f*i/bubbles;
        const float r=radius-3.8f+1.7f*std::cos(4.3f*i);
        const float d=1.1f+.31f*(i%6);
        const V at=cup.point(r*std::cos(a),42.24f,r*std::sin(a));
        parts.ball(at,V{d,.68f,d}*.001f,rgb(0xe7b574),Finish::Ink,identity,8);
        parts.ball(at+up*.00022f,V{d*.74f,.51f,d*.74f}*.001f,rgb(0x77411e),Finish::Ink,identity,7);
        parts.ball(at+V{-.17f*d,.44f,-.1f*d}*.001f,{.00052f,.00017f,.0004f},
                   rgb(0xffe6af),Finish::Ink,identity,6);
    }
    for (int i=0;i<3;++i)
        parts.ball(cup.point(-16+6*i,42,-20+2*i),{.0046f,.00022f,.0015f},
                   rgb(0xc9a888),Finish::Ink,ry(-.32f),8);
}

} // namespace office::ceramic

namespace office {

inline void deskMug(Parts &parts) {
    constexpr auto cup=ceramic::desk;
    ceramic::shell(parts,cup,20,4);
    ceramic::handle(parts,cup,10,14,3);
    ceramic::coffeeSurface(parts,cup,20,4);
    for (float yaw:{0.f,PI}) parts.froment({cup.point(0,0,0),ry(yaw)},.03985f,cup.taper);
}

} // namespace office
