#include "portal_draw.hpp"
#include <bit>

namespace office::research {
namespace {

int capacity(int size,int previous,int limit) {
    return std::min(limit,std::max({64,previous,int(std::bit_ceil(unsigned(size)))}));
}

constexpr auto vertex=R"GLSL(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
uniform mat4 mvp;
out vec2 localPoint;
out vec2 depthClip;
void main() {
    vec4 clip=mvp*vec4(vertexPosition,1.);
    localPoint=vertexTexCoord;
    // Keep x, y and w when a corner passes behind the eye. Test the original depth per pixel.
    depthClip=clip.zw;
    gl_Position=vec4(clip.xy,0.,clip.w);
}
)GLSL";

constexpr auto fragment=R"GLSL(#version 330
in vec2 localPoint;
in vec2 depthClip;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec2 size, pixelScale, pixelOffset;
uniform vec3 ink;
uniform float time;
uniform int nested, live, preview;
void main() {
    float z=depthClip.x/depthClip.y;
    if (z>1. || (nested!=0 && z< -1.)) discard;
    gl_FragDepth=max(0.,z*.5+.5);

    vec2 gap=size-abs(localPoint);
    float edge=min(gap.x,gap.y);
    float along=gap.x<gap.y ? localPoint.y*sign(localPoint.x) : -localPoint.x*sign(localPoint.y);
    float corner=max(gap.x,gap.y);
    float pixel=clamp(fwidth(edge),.0004,.018);
    if (preview!=0) {
        if (abs(edge)>.012+pixel || (corner>.21 && fract(along*5.)>.48)) discard;
        finalColor=vec4(abs(edge)<.006 ? ink : ink*.26,.91);
        return;
    }
    if (edge>0.) {
        if (live==0) discard;
        // A ray maps to the same screen coordinate in the other camera, even at grazing incidence.
        vec3 room=texture(texture0,gl_FragCoord.xy*pixelScale+pixelOffset).rgb;
        float glow=.28*exp(-edge*64.);
        finalColor=vec4(mix(room,ink,glow),1.);
        return;
    }

    // The label has a luminous inner lip and diagonal cuts on the dark adhesive border.
    float travel=fract(along*.48-time*.58);
    float pulse=smoothstep(.72,.99,travel);
    float strip=1.-smoothstep(.021-pixel,.021+pixel,-edge);
    float cuts=step(.49,fract(14.*(along+edge)));
    vec3 tape=mix(vec3(.028,.042,.049),ink,.09+.13*cuts);
    if (corner<.115) tape=ink*(.65+.35*cuts);
    vec3 rim=mix(ink,vec3(1.),.13+.66*pulse);
    finalColor=vec4(mix(tape,rim,strip),1.);
}
)GLSL";

} // namespace

PortalWindow::PortalWindow(Rectangle ndc,int w,int h,Texture previous) : PortalWindow(w,h) {
    // Two extra texels cover fractional pixels and bilinear filtering. Grow only when a crop outgrows its slot.
    left=std::clamp(int(std::floor((ndc.x+1)*w*.5f))-2,0,w-1);
    bottom=std::clamp(int(std::floor((ndc.y+1)*h*.5f))-2,0,h-1);
    right=std::clamp(int(std::ceil((ndc.x+ndc.width+1)*w*.5f))+2,left+1,w);
    top=std::clamp(int(std::ceil((ndc.y+ndc.height+1)*h*.5f))+2,bottom+1,h);
    width=capacity(right-left,previous.width,w);
    height=capacity(top-bottom,previous.height,h);
    x=std::min(w-width,left);
    y=std::min(h-height,bottom);
}

void PortalWindow::restrictDrawing() const {
    rlEnableScissorTest();
    rlScissor(left-x,bottom-y,right-left,top-bottom);
}

Matrix PortalWindow::projection(const View &view) const {
    const float l=(2.f*x/columns-1)*view.tanH,r=(2.f*(x+width)/columns-1)*view.tanH;
    const float b=(2.f*y/rows-1)*view.tanV,t=(2.f*(y+height)/rows-1)*view.tanV;
    const float n=viewNearPlane;
    Matrix result=MatrixFrustum(l*n,r*n,b*n,t*n,n,farPlane);
    const auto *plane=view.exitPlane();
    if (!plane) return result;

    // Replace z + w with the exit plane in eye space. Keep the opposite far corner on z = w.
    const V normal=plane->normal;
    const float a=Vector3DotProduct(normal,view.right),v=Vector3DotProduct(normal,view.upAxis);
    const float c=-Vector3DotProduct(normal,view.forward);
    const float d=Vector3DotProduct(view.eye.pos-plane->point,normal)-.001f;
    const float farthest=std::max(a*l,a*r)+std::max(v*b,v*t)-c+d/farPlane;
    const float k=2/std::max(.00001f,farthest);
    result.m2=k*a;
    result.m6=k*v;
    result.m10=k*c+1;
    result.m14=k*d;
    return result;
}

PortalDrawing::PortalDrawing() : program(vertex,fragment,"portal") {}

void PortalDrawing::draw(const PortalWindow &screen,const View &view,const Opening &opening,
                         Color colour,float time,const PortalImage *image,bool preview) {
    if (!opening.placed() || opening.distance(view.eye.pos)<=0) return;
    if (!view.sees(opening.pose.pos,std::hypot(opening.halfWidth,opening.halfHeight)+.09f)) return;
    const auto texture=image ? image->texture.id : rlGetTextureIdDefault();
    program.begin();
    program.set("ink",V{colour.r/255.f,colour.g/255.f,colour.b/255.f});
    program.set("size",Vector2{opening.halfWidth,opening.halfHeight});
    program.set("time",time);
    program.set("live",int(image!=nullptr));
    program.set("nested",int(view.throughPortal()));
    program.set("preview",int(preview));
    if (image) {
        const auto &crop=image->window;
        const Vector2 scale{float(crop.columns)/screen.columns,float(crop.rows)/screen.rows};
        program.set("pixelScale",Vector2{scale.x/crop.width,scale.y/crop.height});
        program.set("pixelOffset",Vector2{(screen.x*scale.x-crop.x)/crop.width,
                                          (screen.y*scale.y-crop.y)/crop.height});
    }
    const float w=opening.halfWidth+.056f,h=opening.halfHeight+.056f;
    auto vertex=[&](float x,float y) {
        const V p=opening.pose.point({x,y,preview ? .008f : 0.f});
        rlTexCoord2f(x,y);
        rlVertex3f(p.x,p.y,p.z);
    };
    rlSetTexture(texture);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    vertex(-w,h);
    vertex(-w,-h);
    vertex(w,-h);
    vertex(w,h);
    rlEnd();
    rlSetTexture(0);
    EndShaderMode();
}

} // namespace office::research
