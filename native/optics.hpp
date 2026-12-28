#pragma once

namespace office::glsl {

constexpr auto markVertex = R"GLSL(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 viewProjection;
out vec2 fragTexCoord;
out vec4 fragColor;
void main() {
    fragTexCoord=vertexTexCoord;
    fragColor=vertexColor;
    gl_Position=viewProjection*vec4(vertexPosition,1.);
    gl_Position.z-=gl_Position.w*.000002;
}
)GLSL";

constexpr auto lcd = R"GLSL(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
out vec4 finalColor;
uniform sampler2D texture0;
uniform float clockTime;
uniform int gridEnabled;
uniform float renderScale;
uniform float aberration;
uniform vec2 vibration;
uniform float lost;
void main() {
    vec2 uv=fragTexCoord;
    vec2 count=vec2(textureSize(texture0,0));
    vec2 pixel=uv*count*.5;
    vec2 deriv=fwidth(pixel);
    vec2 grid=fract(pixel);
    vec2 weight=1.-smoothstep(vec2(.19),vec2(.65),deriv);
    weight*=float(gridEnabled);
    // Bound displacement by the narrowest footprint, even on a tilted panel.
    vec2 du=dFdx(uv), dv=dFdy(uv);
    vec2 dx=du*count, dy=dv*count;
    float span=sqrt(dot(dx,dx)+dot(dy,dy));
    float narrow=abs(dx.x*dy.y-dx.y*dy.x)/max(span,.00001);
    float gain=min(1.,1.414*narrow*renderScale)*(1.-smoothstep(1.6,3.8,span));
    vec2 margin=.5/count;
    vec2 sampleUV=uv+(gain*vibration-(grid-.5)*weight*.17)/count;
    vec3 screen=textureGrad(texture0,clamp(sampleUV,margin,1.-margin),du,dv).rgb;
    if (aberration*gain>0.) {
        vec2 shift=vec2(.82*aberration*gain/count.x,0.);
        screen.r=textureGrad(texture0,clamp(sampleUV+shift,margin,1.-margin),du,dv).r;
        screen.b=textureGrad(texture0,clamp(sampleUV-shift,margin,1.-margin),du,dv).b;
    }
    vec3 phases=vec3(.16667,.5,.83333);
    vec3 rgbStripe=cos((grid.x-phases)*6.2831853);
    float falloff=smoothstep(.57,.98,abs(grid.y-.5)*2.);
    float stripe=smoothstep(.84,1.,abs(grid.x-.5)*2.);
    screen*=1.+rgbStripe*.155*weight.x;
    screen*=1.-falloff*.245*weight.y-stripe*.125*weight.x;
    float band=fract(uv.y+clockTime*.23);
    screen*=1.-.017*smoothstep(.86,.99,band);
    float reflection=smoothstep(.38,1.3,uv.y+uv.x*.27);
    float bar=smoothstep(.325,.34,uv.x-.43*uv.y)-smoothstep(.41,.44,uv.x-.43*uv.y);
    screen+=vec3(.81,.928,1.)*(.012+reflection*.034+bar*.017);
    vec2 edge=smoothstep(vec2(0.),vec2(.018),min(uv,1.-uv));
    screen*=.78+.22*edge.x*edge.y;
    if (lost>.5) screen=mix(screen,vec3(dot(screen,vec3(.25,.68,.07)))*vec3(.86,.78,.76),.6);
    // The panel emits its own light. Reserve zero coverage for the optical pass.
    finalColor=vec4(screen*fragColor.rgb,0.);
}
)GLSL";

constexpr auto glare = R"GLSL(#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec2 axis;
uniform int extractLight;
vec3 point(vec2 offset) {
    vec3 c=texture(texture0,fragTexCoord+offset*axis).rgb;
    if (extractLight==0) return c;
    float l=dot(c,vec3(.275,.565,.16));
    float highlight=max(max(c.x,c.y),c.z);
    return c*smoothstep(.62,1.,max(l,highlight*.89));
}
void main() {
    vec3 light=point(vec2(0.))*.194;
    light+=(point(vec2(1.38))+point(vec2(-1.38)))*.237;
    light+=(point(vec2(3.21))+point(vec2(-3.21)))*.117;
    light+=(point(vec2(5.41))+point(vec2(-5.41)))*.039;
    light+=(point(vec2(7.21))+point(vec2(-7.21)))*.01;
    finalColor=vec4(light,1.);
}
)GLSL";

constexpr auto occlusion = R"GLSL(#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D depthImage;
uniform vec2 slopes, clip;
uniform int taps;

vec3 point(ivec2 pixel,ivec2 size) {
    ivec2 at=clamp(pixel,ivec2(0),size-1);
    float z=1./mix(clip.x,clip.y,texelFetch(depthImage,at,0).r);
    return vec3(((vec2(at)+.5)/vec2(size)*2.-1.)*slopes,1.)*z;
}

vec3 tangent(vec3 centre,ivec2 pixel,ivec2 stepBy,ivec2 size) {
    // At an outline only the nearer neighbour belongs to the centre surface.
    vec3 a=point(pixel+stepBy,size)-centre;
    vec3 b=centre-point(pixel-stepBy,size);
    return abs(a.z)<abs(b.z) ? a : b;
}

void main() {
    ivec2 size=textureSize(depthImage,0);
    ivec2 pixel=ivec2(fragTexCoord*vec2(size));
    vec3 p=point(pixel,size);
    float packedZ=min(p.z/32.,1.)*255.;
    finalColor=vec4(0.,floor(packedZ)/255.,fract(packedZ),1.);
    if (p.z>26.) return;
    vec3 dx=tangent(p,pixel,ivec2(1,0),size);
    vec3 dy=tangent(p,pixel,ivec2(0,1),size);
    vec3 normal=cross(dy,dx);
    normal*=inversesqrt(max(1.e-20,dot(normal,normal)));
    float metresPerPixel=2.*slopes.y*p.z/float(size.y);
    float radius=clamp(.17+.053*p.z,.22,.85);
    float reach=min(radius/metresPerPixel,float(size.y)*.132);
    float phase=fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
    vec2 axis=vec2(cos(phase*6.2831853),sin(phase*6.2831853));
    mat2 turn=mat2(-.737369,.67549,-.67549,-.737369);
    float sum=0.;
    float bias=max(.0012,metresPerPixel*.19);
    for (int i=0;i<20;++i) {
        if (i>=taps) break;
        // Bias the spiral toward small occluders such as a caster or a pen.
        float u=(float(i)+.5+phase*.47)/float(taps);
        float r=1.5+reach*u*(.29+.71*u);
        ivec2 at=pixel+ivec2(round(axis*r));
        axis=turn*axis;
        if (any(lessThan(at,ivec2(0))) || any(greaterThanEqual(at,size))) continue;
        vec3 delta=point(at,size)-p;
        float d2=max(dot(delta,delta),1.e-8);
        float height=max(0.,(dot(normal,delta)-bias)*inversesqrt(d2)-.045);
        sum+=height*max(0.,1.-d2/(radius*radius));
    }
    finalColor.r=min(.62,sum*2.35/float(taps))*(1.-smoothstep(15.,26.,p.z));
}
)GLSL";

constexpr auto lens = R"GLSL(#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0, depthImage, ambient, halo;
uniform vec2 texel, clip;
uniform float flight, gain;
uniform int effects, ao;

float luminance(vec3 c) { return dot(c,vec3(.29,.592,.118)); }
vec3 antialias(vec2 uv) {
    vec3 center=texture(texture0,uv).rgb;
    vec3 a=texture(texture0,uv+vec2(-1,1)*texel*.78).rgb;
    vec3 b=texture(texture0,uv+vec2(1,1)*texel*.78).rgb;
    vec3 c=texture(texture0,uv+vec2(-1,-1)*texel*.78).rgb;
    vec3 d=texture(texture0,uv+vec2(1,-1)*texel*.78).rgb;
    float high=max(max(luminance(a),luminance(b)),max(luminance(c),luminance(d)));
    float low=min(min(luminance(a),luminance(b)),min(luminance(c),luminance(d)));
    float range=high-low;
    if (range<.067) return center;
    vec2 dir=vec2(luminance(c+d-a-b),luminance(a+c-b-d));
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+.035),vec2(-4.),vec2(4.))*texel;
    vec3 edge=.5*(texture(texture0,uv+dir*.245).rgb+texture(texture0,uv-dir*.245).rgb);
    return mix(center,edge,smoothstep(.035,.18,range)*.58);
}
float contact(vec2 uv) {
    float z=1./mix(clip.x,clip.y,texture(depthImage,uv).r);
    if (z>26.) return 0.;
    ivec2 size=textureSize(ambient,0);
    vec2 pixel=uv*vec2(size)-.5;
    ivec2 centre=ivec2(round(pixel));
    float invRange=1./(.007+z*.008);
    float sum=0.,weight=.0001;
    // A bilateral reconstruction keeps foreground occlusion off the wall behind it.
    for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
        ivec2 at=clamp(centre+ivec2(x,y),ivec2(0),size-1);
        vec3 sampleValue=texelFetch(ambient,at,0).rgb;
        float dz=(dot(sampleValue.gb,vec2(32.,32./255.))-z)*invRange;
        vec2 d=vec2(at)-pixel;
        float w=exp2(-dot(d,d)*.96-dz*dz);
        sum+=sampleValue.r*w;
        weight+=w;
    }
    return sum/weight;
}
// Each angular lane carries one tapered filament. The two broken rings share
// the same vanishing point, independent of resolution and camera aspect.
vec3 tunnel(vec2 p,float radius) {
    float angle=atan(p.y,p.x)*.15915494+.5;
    float lane=angle*192.;
    float seed=fract(floor(lane)*.618034);
    float speed=fract(seed*37.21);
    float across=abs(fract(lane)-.5);
    float tip=.16+(speed*.88+.32)*(.25+flight*1.65)+seed*.58;
    float tail=clamp(1.-(tip-radius)/(.15+.65*seed),0.,1.);
    float ray=tail*tail*(1.-smoothstep(tip,tip+.018,radius));
    float width=.04+.14*speed;
    float core=1.-smoothstep(width*.45,width+.055,across);
    float halo=1.-smoothstep(.0,.5,across);
    vec3 cyan=vec3(.17,.95,1.);
    vec3 tint=mix(vec3(.37,.28,1.),cyan,seed);
    vec3 light=tint*(.08+.28*halo*seed+ray*(.94*core+.43*halo));
    float arc=fract(angle*12.+flight*.21);
    float gate=smoothstep(.03,.07,arc)*(1.-smoothstep(.79,.85,arc));
    float d=radius-(.26+flight*1.35);
    float ring=abs(d);
    float echo=abs(d-.095);
    float ticks=1.-smoothstep(.07,.22,abs(fract(lane*.5)-.5));
    light+=gate*cyan*(.64*(1.-smoothstep(.003,.012,ring))+.32*(1.-smoothstep(.0,.085,ring)));
    light+=ticks*vec3(.75,.59,1.)*(1.-smoothstep(.01,.038,echo));
    return light;
}
void main() {
    vec2 p=fragTexCoord-.5;
    float r=dot(p,p);
    vec2 radial=p*(2.*max(texel.x,texel.y))/texel;
    float radius=length(radial);
    float strength=(1.-smoothstep(.38,1.,flight))*smoothstep(.22,.86,radius);
    vec2 uv=.5+p*(1.-strength*.095*min(radius,1.5));
    vec4 surface=texture(texture0,uv);
    vec3 c=effects!=0 ? antialias(uv) : surface.rgb;
    if (ao!=0 && surface.a>.01) c*=1.-surface.a*contact(uv);
    if (effects!=0) {
        vec3 bloom=texture(halo,uv).rgb;
        c+=bloom*vec3(.061,.053,.041);
        float vignette=1.-.134*r-.056*r*r;
        c*=vignette;
        float l=luminance(c);
        c=mix(vec3(l),c,1.018);
        c=(c-.37)*1.022+.37;
        c+=vec3(.012,.017,.024)*(1.-smoothstep(.0,.57,l));
    }
    c*=gain;
    if (strength>0.) {
        vec3 light=tunnel(radial,radius);
        c=mix(c,c*vec3(.28,.39,.56)+light,strength);
    }
    finalColor=vec4(max(c,vec3(0.)),1.);
}
)GLSL";
} // namespace office::glsl
