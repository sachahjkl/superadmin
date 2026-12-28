#pragma once
#include "scene.hpp"

namespace office::liquid {

Geometry mesh();

inline constexpr const char *vertex=R"GLSL(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
uniform mat4 viewProjection;
uniform mat4 world;
uniform vec3 eye;
uniform float clockTime;
uniform vec3 surface;
uniform float wave;
uniform float inset;
out vec2 disk;
out vec2 gradient;
out vec3 toEye;
out float height;

void main() {
    vec2 q=vertexTexCoord;
    float r=length(q);
    float t=clockTime;
    vec2 phase=vec2(dot(q,vec2(6.,3.)),dot(q,vec2(-4.,8.)));
    vec2 amplitude=vec2(.00075,.00046)*wave*cos(vec2(4.3,5.7)*t);
    vec2 lift=amplitude*sin(phase);
    vec2 response=amplitude*cos(phase);
    float curl=max(0.,(r-.93)/.07);
    float rise=.00135*curl*curl;

    // Solve y = height + slope dot xz, with xz = q * radius(y).
    // Sink the last 0.12 mm into the shell to cover the chords between vertices.
    float slope=dot(surface.xy,q);
    float offset=.041-inset+.00012*curl;
    float h=surface.z+dot(lift,vec2(1.))+rise;
    float y=min(.050,(h+slope*offset)/(1.-.070*slope));
    float radius=offset+.070*y;
    vec2 xz=vertexPosition.xz+q*(.070*(y-vertexPosition.y)-inset+.00012*curl);
    vec3 local=vec3(xz.x,y,xz.y);
    height=y;
    disk=q;
    gradient=surface.xy+(vec2(6.,3.)*response.x+vec2(-4.,8.)*response.y
                        +.03857*curl*q)/radius;
    gradient*=1.-smoothstep(.0494,.050,y);
    vec4 position=world*vec4(local,1.);
    toEye=transpose(mat3(world))*(eye-position.xyz);
    gl_Position=viewProjection*position;
}
)GLSL";

inline constexpr const char *fragment=R"GLSL(#version 330
in vec2 disk;
in vec2 gradient;
in vec3 toEye;
in float height;
uniform float clockTime;
uniform float wave;
uniform float brightness;
out vec4 finalColor;

vec3 foam(vec3 color,vec2 p,float pixel,float coverage) {
    // Keep each bubble inside its cell. Fade subpixel bubbles before they shimmer.
    vec2 cell=floor(p);
    vec3 seed=fract(vec3(cell.xyx)*vec3(.1031,.1030,.0973));
    seed+=dot(seed,seed.yzx+33.33);
    vec3 random=fract((seed.xxy+seed.yzz)*seed.zyx);
    vec2 d=fract(p)-.5+.32*(random.xy-.5);
    float radius=.12+.20*random.z;
    float dist=length(d);
    float mask=1.-smoothstep(radius-pixel,radius+pixel,dist);
    float rim=smoothstep(radius*.35,radius,dist);
    float spark=1.-smoothstep(.03,.09+pixel,length(d+radius*vec2(.32,.45)));
    vec3 bubble=mix(vec3(.23,.092,.032),vec3(.97,.68,.33),rim)+spark*vec3(.85,.76,.59);
    return mix(color,bubble,mask*coverage*(1.-smoothstep(.19,.52,pixel)));
}

void main() {
    if (height<-.042) discard;
    float t=clockTime;
    float r=length(disk);
    float pixel=max(.001,length(fwidth(disk))*.5);
    vec2 drift=.025*vec2(sin(.61*t),cos(.49*t));
    vec2 p=disk+drift+(.019+.023*wave)*sin(disk.yx*6.+vec2(.73,-.84)*t);
    float swirl=sin(9.*p.x+3.*p.y+sin(7.*p.y))+sin(13.*p.y-5.*p.x);
    float lace=r+.032*swirl+.013*sin(23.*p.x+12.*p.y);
    float width=.022+pixel;
    float crema=smoothstep(.864-width,.864+width,lace);
    float streak=1.-smoothstep(.004,.016+pixel,abs(lace-.796));
    vec3 coffee=mix(vec3(.114,.047,.027),vec3(.36,.138,.047),r*r);
    coffee+=vec3(.085,.044,.014)*swirl*.38;
    vec3 caramel=mix(vec3(.62,.304,.094),vec3(.96,.684,.366),.46+.23*swirl);
    vec3 color=mix(coffee,caramel,max(crema,.32*streak));
    color=foam(color,(disk+drift)*10.,pixel*10.,crema);
    color*=1.-.55*smoothstep(.943,1.,r);

    // A passing capillary wave breaks up the reflected ceiling strips.
    vec2 delta=disk-vec2(-.37,.24);
    float distanceToSource=length(delta);
    float ripple=sin(26.*distanceToSource-6.*t);
    vec2 slope=gradient+(.009+.031*wave)*ripple*delta/(.18+distanceToSource);
    slope+=.009*sin(15.*p.yx+5.*p+1.6*t);
    vec3 n=normalize(vec3(-slope.x,1.,-slope.y));
    vec3 v=normalize(toEye);
    vec3 ray=reflect(-v,n);
    float grazing=1.-clamp(dot(n,v),0.,1.);
    float fresnel=.12+.88*grazing*grazing*grazing;
    float strip=ray.y+.16*ray.x;
    float aa=clamp(.5*fwidth(strip),.004,.055);
    float band=1.-smoothstep(.012,.026+aa,abs(strip-.388));
    float rail=1.-smoothstep(.002,.009+aa,abs(strip-.435));
    float aperture=1.-smoothstep(.036,.104,abs(ray.x-.55));
    float gleam=(band+.56*rail)*aperture;
    float sky=1.-smoothstep(.02,.23,abs(strip-.41));
    color+=fresnel*(1.-.74*crema)*(sky*vec3(.24,.30,.37)+gleam*vec3(1.48,1.42,1.30));
    float lip=smoothstep(.935,.978,r)*(1.-smoothstep(.978,1.,r));
    color+=lip*vec3(.72,.53,.30)*smoothstep(.0,.68,ray.y);
    finalColor=vec4(color*brightness,1.);
}
)GLSL";

} // namespace office::liquid
