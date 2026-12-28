#pragma once
#include <string>

namespace office::glsl {

inline constexpr auto placement = R"GLSL(
in vec3 vertexPosition;
in vec2 vertexTexCoord2;
uniform mat4 world;
uniform mat4 viewProjection;
uniform vec4 bones[26];

vec3 turn(vec4 q,vec3 p) {
    return p+2.*cross(q.xyz,cross(q.xyz,p)+q.w*p);
}

vec4 place(inout vec3 n) {
    if (vertexTexCoord2.x>=-1.) {
        n=mat3(world)*n;
        return world*vec4(vertexPosition,1.);
    }

    int indices=int(-vertexTexCoord2.x)-2;
    int a=(indices>>4)*2;
    vec4 q=bones[a], d=bones[a+1];
    float weight=vertexTexCoord2.y;
    if (weight>0.) {
        int b=(indices&15)*2;
        float signB=dot(q,bones[b])<0. ? -1. : 1.;
        q=mix(q,bones[b]*signB,weight);
        d=mix(d,bones[b+1]*signB,weight);
        float scale=inversesqrt(dot(q,q));
        q*=scale;
        d*=scale;
    }
    n=turn(q,n);
    vec3 translation=2.*(q.w*d.xyz-d.w*q.xyz+cross(q.xyz,d.xyz));
    return vec4(turn(q,vertexPosition)+translation,1.);
}
)GLSL";

inline const auto vertex = std::string("#version 330\n")+placement+R"GLSL(
in vec3 vertexNormal;
in vec2 vertexTexCoord;
in vec4 vertexColor;
out vec3 position;
out vec3 grain;
out vec3 localNormal;
out vec2 edge;
out vec3 normal;
out vec4 tint;
flat out int kind;
uniform int damagedParts;
out vec4 skin[3];
void main() {
    normal = vertexNormal;
    vec4 p = place(normal);
    position = p.xyz;
    grain = vertexPosition;
    localNormal = vertexNormal;
    edge = vertexTexCoord2;
    if (damagedParts>0) {
        // Interpolate weights, never bone indices. A sleeve can touch the chest in the rest pose.
        int indices=int(-edge.x)-2;
        int a=indices>>4, b=indices&15;
        // Shoe impacts belong to the shin in the physics skeleton.
        if (a>=11) a=b;
        skin[0]=vec4(0.);
        skin[1]=vec4(0.);
        skin[2]=vec4(0.);
        skin[a/4][a%4]=1.-edge.y;
        if (edge.y>0.) skin[b/4][b%4]+=edge.y;
    }
    tint = vec4(vertexColor.rgb * vertexTexCoord.y, vertexColor.a);
    kind = int(vertexTexCoord.x + .5);
    gl_Position = viewProjection * p;
}
)GLSL";

inline const auto shadowVertex = std::string("#version 330\n")+placement+R"GLSL(
out float height;
void main() {
    vec3 unused = vec3(0.);
    vec4 p = place(unused);
    height = p.y;
    gl_Position = viewProjection * p;
}
)GLSL";

constexpr auto shadowFragment = R"GLSL(#version 330
in float height;
uniform float ceiling;
void main() {
    if (height > ceiling) discard;
}
)GLSL";

constexpr auto surface = R"GLSL(#version 330
in vec3 position;
in vec3 grain;
in vec3 localNormal;
in vec2 edge;
in vec3 normal;
in vec4 tint;
flat in int kind;
out vec4 finalColor;

uniform vec3 eye;
uniform float clockTime;
uniform int inHand;
uniform vec2 playerScan;
uniform int lightCount;
uniform vec4 bulbs[16];
uniform vec4 energy[16];
uniform vec4 beams[16];
uniform vec4 fieldCoordinates;
uniform sampler2D lightField;
uniform int quality;
uniform vec3 sunDirection;
uniform mat4 sunMatrix;
uniform mat4 localMatrix;
uniform sampler2D sunMap;
uniform sampler2D localMap;
uniform sampler2D diffuseAtlas;
uniform sampler2D bumpAtlas;
uniform int shadow;
uniform float power;
uniform float glow;
uniform float storey;
uniform float emergency;
uniform float flash;
uniform float accent;
in vec4 skin[3];
uniform int damagedParts;
uniform ivec3 partRange[11];
uniform vec4 openings[120];

float hash(vec2 p) {
    vec3 q = fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));
    q += dot(q,q.yzx+33.33);
    return fract((q.x + q.y)*q.z);
}
float noise(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+vec2(1)),f.x),f.y);
}
// Intersect the viewing ray with the street, two rows of buildings and the trees.
// The same section of the street is visible through adjacent panes.
vec3 campus(vec3 n,vec3 v) {
    vec3 side=cross(vec3(0,1,0),n);
    vec2 origin=vec2(dot(side,position),position.y+3.9+3.75*storey);
    vec2 slope=-vec2(dot(side,v),v.y)/max(dot(v,n),.06);
    vec3 sky=mix(vec3(.865,.918,.94),vec3(.417,.69,.889),smoothstep(.0,.68,-v.y));
    float cloud=noise(slope*vec2(4.,12.)+clockTime*.004)+.38*noise(slope*vec2(16.,32.));
    sky=mix(sky,vec3(.97,.969,.942),smoothstep(.63,1.11,cloud)*.72);
    vec3 scene=sky;
    float ground=origin.y/max(.0001,-slope.y);
    if (ground<85.) {
        vec2 p=vec2(origin.x+ground*slope.x,ground);
        float road=abs(ground-16.);
        scene=vec3(.549,.615,.431)+.08*noise(p*1.6);
        if (road<7.3) scene=vec3(.764,.752,.72)+.031*noise(p*3.);
        if (road<4.2) {
            scene=vec3(.432,.483,.52)+.04*noise(p*4.);
            if (road>3.97 || (road<.09 && fract(p.x*.2)<.55)) scene+=.33;
        }
        scene=mix(scene,sky,smoothstep(35.,100.,ground)*.68);
    }
    for (int layer=0;layer<2;layer++) {
        float distance=layer==0 ? 72. : 31.;
        vec2 p=origin+slope*distance;
        p.x+=layer==0 ? 15. : 9.;
        float site=floor(p.x/41.);
        float b=hash(vec2(site,n.z*3.+float(layer)));
        float roof=(layer==0 ? 5. : 3.)*3.35+floor(b*(layer==0 ? 8. : 3.))*3.35;
        float x=abs(mod(p.x,41.)-20.5);
        float w=12.+b*5.;
        if (p.y<0. || x>w || p.y>roof+1.15) continue;
        if (p.y>roof) {
            if (x>.55*w) continue;
            scene=vec3(.746,.784,.814);
            continue;
        }
        vec2 q=p/vec2(1.46,3.35);
        vec2 uv=fract(q);
        float room=hash(floor(q));
        vec3 wall=mix(vec3(.931,.913,.861),vec3(.7,.781,.819),b);
        vec3 glass=mix(vec3(.29,.414,.502),vec3(.54,.691,.786),.24+.76*room);
        glass+=vec3(.085,.075,.05)*noise(p*.25);
        if (uv.y>.63+room*.44 && room<.54) glass=mix(glass,wall,.59);
        if (room>.91 && uv.y>.64) glass+=vec3(.269,.192,.088);
        if (uv.x<.065 || uv.x>.974 || uv.y<.236 || uv.y>.796) glass*=.67;
        float vertical=abs(uv.x-.5);
        scene=mix(glass,wall,smoothstep(.286,.305,abs(uv.y-.498)));
        if (vertical>.48 || x>w-.46 || (vertical<.013 && b<.3)) scene=wall;
        if (uv.y>.916) scene*=.836;
        if (p.y>roof-.19) scene=vec3(.41,.486,.512);
        scene*=.86+.14*smoothstep(0.,3.4,p.y);
        scene=mix(scene,sky,layer==0 ? .57 : .22);
    }
    for (int row=0;row<2;row++) {
        float d=row==0 ? 24. : 11.;
        vec2 p=origin+slope*d+vec2(float(row)*4.,0);
        float tree=hash(vec2(floor(p.x/8.5),float(row)+n.x));
        vec2 branch=vec2(mod(p.x,8.5)-4.25,p.y-3.1-1.6*tree);
        float trunk=abs(branch.x+.046*branch.y);
        if (trunk<.12 && branch.y<0. && p.y>0.) scene=vec3(.402,.395,.351);
        if (abs(branch.x)>4.2 || abs(branch.y)>4.6) continue;
        float foliage=noise(p*1.43)+.55*noise(p*5.7)+.33*noise(p*19.)+.13*noise(p*53.);
        float crown=length(branch*vec2(1.18,1.12))-.52*tree;
        float leaves=smoothstep(.0,.37,.73+1.36*foliage-crown);
        float light=clamp(.17+.37*foliage+.09*branch.y-.058*branch.x,.05,1.);
        vec3 green=mix(vec3(.152,.299,.23),vec3(.722,.791,.453),light);
        green=mix(green,sky,row==0 ? .253 : .115);
        scene=mix(scene,green,leaves);
    }
    float reflectance=.073+.33*pow(1.-clamp(dot(n,v),0.,1.),4.);
    return mix(scene,vec3(.739,.863,.92),reflectance)+vec3(.032,.039,.037);
}
float grid(vec2 p, float thickness) {
    vec2 change=max(fwidth(p),vec2(.0001));
    vec2 line=abs(fract(p+.5)-.5);
    // Integrate each line over the pixel. A subpixel join must fade instead of becoming a dotted line.
    vec2 band=clamp((min(line+.5*change,vec2(thickness))-max(line-.5*change,vec2(-thickness)))/change,0.,1.);
    band *= 1.-smoothstep(vec2(.08),vec2(.6),change);
    return max(band.x,band.y);
}
vec3 scan(sampler2D atlas,int index,vec2 coord) {
    vec2 cell=vec2(index%4,index/4);
    vec2 scale=vec2(.25,.5);
    vec2 uv=(cell+mix(vec2(.002),vec2(.998),fract(coord)))*scale;
    return textureGrad(atlas,uv,dFdx(coord)*scale,dFdy(coord)*scale).rgb;
}
float grey(vec3 c) { return dot(c,vec3(.275,.565,.16)); }
vec3 detail(vec3 base,vec2 uv,inout vec3 n,inout float shine,inout float exponent) {
    int material=-1;
    float repeat=1.;
    float strength=.115;
    float bump=.14;
    if (kind==1 || kind==2 || kind==18) {
        material=4; repeat=kind==1 ? .93 : .58; strength=kind==2 ? .46 : .17;
    } else if (kind==3) {
        material=5; repeat=1.6; strength=.58; bump=.29;
    } else if (kind==4 || kind==14) {
        material=7; repeat=.46; strength=kind==4 ? .11 : .28; bump=.09;
    } else if (kind==5) {
        material=6; repeat=inHand>0 ? 2.45 : .81; strength=.82; bump=.27;
    } else if (kind==6 || kind==15 || kind==19 || kind==20 || kind==25 || kind==27) {
        material=0; repeat=inHand>0 ? 2.62 : .69; bump=.11;
        if (kind==19) { shine=.31; exponent=74.; strength=.13; }
        if (kind==20) { shine=.47; exponent=85.; strength=.23; }
        if (kind==25) { shine=.19; exponent=67.; strength=.08; }
        if (kind==27) { shine=.74; exponent=115.; strength=.032; }
    } else if (kind==21 || kind==9) {
        material=2; repeat=kind==21 ? 5.4 : 3.2; strength=kind==21 ? .61 : .24;
        bump=kind==21 ? .48 : .22;
        shine=kind==21 ? .18 : .065; exponent=35.;
    } else if (kind==22 || kind==30 || kind==7) {
        material=kind==7 ? 1 : 3; repeat=inHand>0 ? 3.61 : 2.72; strength=kind==7 ? .51 : .58;
        bump=kind==7 ? .25 : .42; shine=.025;
    } else if (kind==23 || kind==10) {
        material=4; repeat=inHand>0 ? 6.7 : 1.34;
        strength=kind==23 ? .26 : .09; bump=.14;
        shine=kind==23 ? .15 : .018;
    } else if (kind==24) {
        material=0; repeat=2.73; strength=.24; shine=.38; exponent=52.; bump=.23;
    } else if (kind==26) {
        shine=.51; exponent=104.;
    } else if (kind==29) {
        material=4; repeat=4.2; strength=.115; shine=.093; exponent=26.; bump=.066;
    }
    if (material<0) return base;
    vec2 coord=uv*repeat+vec2(.132,.73);
    const float averages[8]=float[](.230,.686,.198,.395,.645,.461,.485,.443);
    vec3 surface=scan(diffuseAtlas,material,coord);
    float value=clamp(grey(surface)/averages[material],.4,1.96);
    base*=clamp(mix(1.,value,strength),.46,1.78);
    if (quality==0 && inHand==0) return base;
    vec3 relief=scan(bumpAtlas,material,coord)*2.-1.;
    vec3 px=dFdx(position),py=dFdy(position);
    vec2 tx=dFdx(uv),ty=dFdy(uv);
    vec3 a=cross(py,n),b=cross(n,px);
    vec3 tangent=a*tx.x+b*ty.x, bitangent=a*tx.y+b*ty.y;
    float factor=inversesqrt(max(1.e-16,max(dot(tangent,tangent),dot(bitangent,bitangent))));
    n=normalize(n+(tangent*relief.x+bitangent*relief.y)*factor*bump);
    if (inHand!=0) {
        float bevel=smoothstep(.91,.996,max(abs(edge.x),abs(edge.y)));
        shine*=.91+.09*value+.25*bevel;
        if (kind==21 || kind==9 || kind==25)
            base+=vec3(.017,.014,.011)*bevel*value;
    }
    return base;
}
float visibility(sampler2D image, mat4 matrix, vec3 point, float bias) {
    vec4 light=matrix*vec4(point,1.);
    vec3 uv=light.xyz/light.w*.5+.5;
    if (any(lessThan(uv,vec3(0.))) || any(greaterThan(uv,vec3(1.)))) return 1.;
    vec2 texel=1./vec2(textureSize(image,0));
    vec2 pixel=uv.xy/texel;
    vec2 low=(floor(pixel)+.5)*texel;
    vec2 f=fract(pixel);
    float z=uv.z-bias;
    float filtered=0.;
    if (quality<2) {
        vec2 shift=texel*.5;
        filtered=step(z,texture(image,uv.xy-shift).r)+step(z,texture(image,uv.xy+shift).r);
        shift.y=-shift.y;
        filtered+=step(z,texture(image,uv.xy-shift).r)+step(z,texture(image,uv.xy+shift).r);
        filtered*=.25;
    } else {
        vec3 wx=vec3(1.-f.x,1.,f.x), wy=vec3(1.-f.y,1.,f.y);
        for (int y=0;y<3;++y)
            for (int x=0;x<3;++x) {
                float sampleZ=texture(image,low+vec2(x-1,y-1)*texel).r;
                filtered+=step(z,sampleZ)*wx[x]*wy[y]*.25;
            }
    }
    float edge=max(abs(uv.x-.5),abs(uv.y-.5));
    return mix(filtered,1.,smoothstep(.445,.496,edge));
}
// Each two-metre slab comes from a different cut. Keep the mineral bands fixed in the floor.
vec3 stone(vec3 base,vec2 floorPoint,vec3 view,float facing,out float shine,out float exponent) {
    vec2 slab=floor(floorPoint*.5+.5);
    float seed=hash(slab+vec2(13.17,71.19));
    float pixel=max(length(dFdx(floorPoint)),length(dFdy(floorPoint)));
    float fine=1.-smoothstep(.002,.021,pixel);
    vec2 p=floorPoint-slab*2.;
    p=mat2(.8,.6,-.6,.8)*vec2(seed<.5 ? -p.x : p.x,p.y)+seed*31.;
    float cloud=noise(p*1.67);
    float curl=noise(p*4.2+cloud*1.6);
    float band=p.x*.51+p.y*.89+cloud*.77+curl*.18;
    float grain=noise(p*19.7+band*2.);
    float seam=band+.043*grain+.013*noise(p*54.);
    float layers=noise(vec2(p.x*3.,band*14.));
    float bevel=grid(floorPoint*.5+.5,.0039);
    shine=(kind==32 ? .32 : .51)*(1.-bevel*.63);
    exponent=kind==32 ? 64. : 120.;
    if (kind==32) {
        // Thin layers change colour with the angle, including along a single shell ridge.
        float phase=13.*seam+layers*1.9+curl*3.1+facing*6.5+.72*dot(view.xz,vec2(.8,.6));
        vec3 pearl=cos(phase+vec3(0.,2.0944,4.1888));
        float shimmer=.024+.037*smoothstep(.15,.83,cloud)+.013*(1.-facing);
        float ridge=.5+.5*cos(seam*58.+5.*layers);
        float shell=.5+.5*cos(31.*seam+4.*grain+curl*7.+facing*3.);
        base*=.87+.109*cloud+.053*layers+.043*ridge*fine+.024*grain;
        base+=pearl*shimmer+vec3(.041,.037,.021)*shell*shell*fine;
    } else {
        // A broad crystalline seam has a pale core and sparse secondary fractures.
        float line=abs(fract(seam*1.43)-.5);
        float width=.004+.018*pixel+.013*layers*layers;
        float aa=clamp(pixel*1.7,.002,.095);
        float core=(1.-smoothstep(width,width+aa,line))*width/(width+.38*aa);
        float fissure=abs(fract(seam*3.7+.64*curl+.15*grain)-.5);
        float hair=(1.-smoothstep(.006,.014+aa,fissure))*(1.-smoothstep(.005,.041,pixel));
        float fleck=hash(floor(p*139.));
        float mineral=smoothstep(.77,.94,noise(p*79.))*fine;
        float silver=smoothstep(.969,.999,fleck)*fine;
        base*=.58+.45*cloud+.48*layers+.33*grain;
        base+=vec3(.39,.397,.418)*(.33*exp(-16.*line)+core*(.41+.74*curl)+hair*.44);
        base+=vec3(.54,.51,.47)*min(1.,.51*mineral+.63*silver);
        base+=vec3(.22,.135,.046)*smoothstep(.64,.94,cloud)*smoothstep(.51,.89,layers);
    }
    return base*(1.-.19*bevel);
}
vec3 material(vec3 c, vec2 uv, out float shine, out float rough) {
    float pixel=max(length(dFdx(uv)),length(dFdy(uv)));
    float near=1.-smoothstep(.006,.045,pixel);
    float fine=quality==2 ? (hash(floor(uv*380.))-.5)*(1.-smoothstep(.001,.008,pixel)) : 0.;
    float medium=quality>0 ? (noise(uv*51.)-.5)*near : 0.;
    float large=noise(uv*2.7)-.5;
    shine=.024; rough=24.;
    if (kind==1 || kind==2) {
        float concrete=kind==2 ? 1. : 0.;
        c*=1.+(.014+.046*concrete)*large+(.022+.046*concrete)*medium+fine*.032;
        if (kind==2) {
            c*=1.-.094*grid(uv/vec2(2.4,1.2),.0025);
            c*=1.+(noise(uv*vec2(2.6,.6))-.5)*.11;
        }
    } else if (kind==3) {
        vec2 square=floor(uv*2.);
        float angle=hash(square);
        float fibre=quality>0 ? noise(mix(uv,uv.yx,step(.5,angle))*vec2(190.,11.))-.5 : 0.;
        c*=1.+fine*.16+medium*.085+near*fibre*.19+.067*(angle-.5)+.014*large;
        c*=1.-.07*grid(uv*2.,.002);
        shine=.008;
    } else if (kind==4 || kind==14) {
        vec2 tile=uv*(kind==4 ? 3.125 : 1.25);
        c*=1.+.046*(hash(floor(tile))-.5)+.022*medium+.018*fine+.02*large;
        c*=1.-(kind==4 ? .26 : .15)*grid(tile,kind==4 ? .0038 : .002);
        shine=kind==4 ? .38 : .16; rough=80.;
    } else if (kind==5) {
        c*=1.+.032*large+.022*medium+fine*.027;
        shine=.073; rough=43.;
    } else if (kind==6 || kind==15) {
        c*=1.+fine*.093+medium*.043;
        if (kind==15) c*=1.+near*(noise(uv*vec2(14.,305.))-.5)*.18;
        shine=kind==15 ? .52 : .29; rough=kind==15 ? 76. : 53.;
    } else if (kind==7 || kind==9) {
        c*=1.+.057*medium+.092*fine+.023*large;
        shine=kind==7 ? .014 : .055;
    } else if (kind==8) {
        c*=1.+.045*fine; shine=.19; rough=72.;
    } else if (kind==10) {
        c*=1.+fine*.062; shine=.017;
    } else if (kind==13) {
        c*=1.+.42*medium+.41*fine+.28*large;
    } else if (kind==17) {
        vec2 brick=uv*vec2(3.2,8.);
        brick.x+=step(.5,fract(brick.y*.5))*.5;
        c*=1.+.14*large+.27*medium+.16*fine+.18*(hash(floor(brick))-.5);
        c=mix(c,vec3(.55,.53,.49),grid(brick,.028)*.5);
    } else if (kind==18) {
        c*=1.+.04*medium+.065*fine-.15*grid(uv/.6,.004);
    }
    return c;
}
// The unposed vertex coordinates follow the same skin weights as the uniform.
vec3 mechanism(vec3 shell,vec3 view,float pixel) {
    float best=1.5;
    int selected=-1;
    for (int i=0;i<damagedParts;++i) {
        ivec3 part=partRange[i];
        if (skin[part.x/4][part.x%4]<.08) continue;
        for (int j=part.y;j<part.z;j+=2) {
            vec4 hole=openings[j];
            vec3 outward=openings[j+1].xyz;
            vec3 delta=(grain-hole.xyz)/hole.w;
            float z=dot(delta,outward);
            float radial=dot(delta,delta)-z*z;
            if (radial<best && abs(z)<=.98 && dot(localNormal,outward)>=-.12) {
                best=radial;
                selected=j;
            }
        }
    }
    if (selected<0) return shell;
    float openingRadius=openings[selected].w;
    vec3 offset=(grain-openings[selected].xyz)/openingRadius;
    vec3 shellNormal=openings[selected+1].xyz;
    vec3 axis=abs(shellNormal.y)>.95 ? vec3(0.,0.,-1.) : vec3(0.,1.,0.);
    vec3 shellTangent=normalize(cross(axis,shellNormal));
    float depth=dot(offset,shellNormal);
    vec2 p=vec2(dot(offset,shellTangent),dot(offset,cross(shellNormal,shellTangent)));
    float aa=clamp(pixel/openingRadius,.009,.14);
    float r=length(p*vec2(1.05,.92))+.22*(noise(p*6.)-.5)+.1*(noise(p*15.)-.5);
    float bevel=r+.035*depth;
    vec3 steel=vec3(.69,.81,.89);
    float glint=pow(max(0.,dot(normalize(vec3(p,.32)),vec3(-.48,.8,.36))),8.);
    vec3 lip=steel*(.57+.39*sin(43.*bevel)+.85*glint);
    lip=mix(lip,shell*.26,smoothstep(.92-aa,.92+aa,r));
    lip=mix(lip,shell,smoothstep(1.-aa,1.+aa,r));
    if (r>.8+aa) return lip;

    // Recessed board, copper tracks and terminal pads.
    vec3 inner=vec3(.023,.064,.083);
    float track=abs(fract((p.y+.26*abs(p.x)) * 5.)-.5);
    inner+=vec3(.39,.21,.062)*(1.-smoothstep(.035,.07+aa*3.,track));
    float pad=length(vec2(abs(p.x)-.56,mod(p.y+.1,.2)-.1));
    inner=mix(inner,vec3(.98,.71,.29),1.-smoothstep(.036,.039+aa,pad));

    // A turned piston slides into a stack of anodised cooling fins.
    float x=abs(p.x+.17*p.y+.075);
    float fins=sin(p.y*44.);
    float width=p.y>.08 ? .117 : .235+.028*fins;
    float shine=.25+.7*exp(-155.*(x-.064)*(x-.064))+.15*dot(normalize(normal),view);
    vec3 piston=steel*shine*(p.y>.08 ? 1. : .62+.38*fins);
    inner=mix(inner,piston,1.-smoothstep(width-aa,width+aa,x));
    float collar=max(abs(p.y-.07)-.052,x-.269);
    inner=mix(inner,vec3(.26,.9,1.15),1.-smoothstep(-aa,aa,collar));
    for (int i=0;i<2;++i) {
        float side=i==0 ? -1. : 1.;
        float wire=abs(p.x-side*(.37+.095*sin(5.*p.y+side)));
        vec3 jacket=i==0 ? vec3(1.,.46,.065) : vec3(.035,.52,.89);
        inner=mix(inner,vec3(.012,.026,.037),1.-smoothstep(.063,.075+aa,wire));
        inner=mix(inner,jacket*max(.15,1.-wire*9.),1.-smoothstep(.04-aa,.045+aa,wire));
    }
    float led=length(p-vec2(.52,.245));
    inner+=vec3(.08,.72,1.)*exp(-11.*led)+vec3(.75,1.,1.)*(1.-smoothstep(.047,.054+aa,led));
    inner*=1.-.72*smoothstep(.59,.79,r);
    return mix(inner,lip,smoothstep(.78-aa,.78+aa,bevel));
}
void main() {
    vec3 n=normalize(normal);
    vec3 v=eye-position;
    float distanceToEye=max(length(v),.0001);
    v/=distanceToEye;
    if (kind==31) {
        finalColor=vec4(campus(n,v),1.);
        return;
    }
    vec3 axis=abs(localNormal);
    vec2 uv=axis.y>max(axis.x,axis.z) ? grain.xz : (axis.x>axis.z ? grain.zy : grain.xy);
    float reflectivity,exponent;
    float facing=max(dot(n,v),0.);
    vec3 albedo;
    if (kind==32 || kind==33) {
        albedo=stone(tint.rgb,position.xz,v,facing,reflectivity,exponent);
    } else {
        albedo=material(tint.rgb,uv,reflectivity,exponent);
        albedo=detail(albedo,uv,n,reflectivity,exponent);
        facing=max(dot(n,v),0.);
    }
    float rim=pow(1.-facing,3.);
    float sunDot=max(0.,dot(n,sunDirection));
    float court=1.-smoothstep(4.4,11.8,max(abs(position.x),abs(position.z)));
    float sunshine=smoothstep(.36,.93,court);
    float overhead=1.;
    if (shadow!=0 && inHand==0) {
        sunshine=visibility(sunMap,sunMatrix,position+n*.018,.00026+.00032*(1.-sunDot));
        vec3 surface=normalize(normal);
        float coverage=smoothstep(.0,.72,surface.y);
        overhead=mix(1.,visibility(localMap,localMatrix,position+surface*.014,
                     .00028+.00018*(1.-coverage)),.18+.82*coverage);
    }
    vec2 at=(position.xz-fieldCoordinates.xy)*fieldCoordinates.zw;
    vec4 field=texture(lightField,at);
    vec2 window=(field.rg*255.-128.)/125.;
    float aperture=clamp(length(window),0.,1.);
    vec3 daylight=normalize(vec3(window.x,.26*aperture+.01,window.y));
    float ceiling=field.b*(1.-court)*power;
    float height=smoothstep(.03,3.3,position.y);
    float shelter=field.a*(.46+.54*abs(n.y));
    float sky=clamp(.5+.47*n.y+.12*n.x-.09*n.z,0.,1.);
    vec3 ambient=mix(vec3(.444,.399,.361),vec3(.545,.592,.665),sky);
    ambient*=.58+.42*power;
    ambient+=vec3(.055,.078,.115)*court;
    ambient*=1.-shelter*(.19+.13*abs(height*2.-1.));
    ambient*=mix(.78,1.,overhead);
    float roomLight=(.135+.22*max(0.,n.y)+.07*height)*ceiling;
    ambient+=vec3(1.,.945,.851)*roomLight*mix(.23,1.,overhead);
    // Broad windows illuminate faces and the underside of a ceiling even in the roof shadow.
    float windowDot=max(0.,dot(n,daylight));
    float bounce=.095+.097*height+.14*max(0.,n.y);
    ambient+=vec3(.754,.90,1.)*aperture*(bounce+.55*windowDot)*mix(.73,1.,overhead);
    vec3 sun=vec3(.693,.603,.468)*sunshine;
    vec3 light=ambient+sun*(.078+.67*sunDot);
    vec3 spec=vec3(0.);
    spec+=vec3(.45,.60,.78)*aperture*pow(max(dot(n,normalize(daylight+v)),0.),exponent*.46);
    if (sunDot>.0) spec+=sun*pow(max(dot(n,normalize(sunDirection+v)),0.),exponent);
    for (int i=0;i<lightCount;++i) {
        vec3 delta=bulbs[i].xyz-position;
        float d2=max(dot(delta,delta),.0001);
        float r=bulbs[i].w;
        if (d2>=r*r) continue;
        vec3 l=delta*inversesqrt(d2);
        float norm=d2/(r*r);
        float attenuation=(1.-norm)*(1.-norm)/(1.+5.4*norm);
        float diffuse=max(0.,dot(n,l));
        float alignment=dot(beams[i].xyz,-l);
        float cone=1.;
        if (beams[i].w>0.) {
            float penumbra=smoothstep(.35,.91,alignment);
            cone=.06+.98*penumbra*penumbra;
            attenuation/=1.+2.9*norm;
        } else if (beams[i].w<0.) cone=.09+.91*max(0.,alignment);
        vec3 value=energy[i].rgb*energy[i].w*attenuation*mix(.75,1.,overhead)*cone;
        light+=value*(.135+diffuse*.86);
        if (reflectivity>.035 && diffuse>.02)
            spec+=value*pow(max(dot(n,normalize(v+l)),0.),exponent)*1.8;
    }
    if (edge.x < -1.) {
        // Light reflected from the pale floor reaches the shadow side of a moving face.
        vec3 wall=normalize(vec3(window.x+.35,.63,window.y-.56));
        float scatter=.68+.32*overhead;
        float wrap=clamp(.38+.62*dot(n,wall),0.,1.);
        float indirect=.27+.44*power+.24*court+.18*aperture;
        light+=vec3(.143,.148,.156)*indirect*scatter;
        if (kind==29) {
            light+=vec3(.249,.218,.193)*indirect*(.42+.76*wrap)*scatter;
            light+=vec3(.108,.072,.054)*sunshine*(1.-sunDot)*(.45+.55*rim);
            spec+=vec3(.41,.44,.49)*pow(max(0.,dot(n,normalize(wall+v))),15.)*indirect;
        }
    }
    if (emergency>0.) light+=vec3(1.,.086,.008)*emergency*(.47+.28*n.y);
    if (inHand!=0) {
        vec3 softbox=normalize(vec3(-.59,1.,.51));
        light+=vec3(.135,.137,.14)*(.43+.28*n.y+.38*facing);
        light+=vec3(.224,.246,.26)*max(0.,dot(n,softbox));
        spec+=vec3(.93,.92,.84)*pow(max(dot(n,normalize(softbox+v)),0.),exponent);
        light+=flash*vec3(1.,.51,.18);
        spec+=vec3(.19,.22,.24)*rim;
    }
    light+=vec3(.81,.75,.68)*(.055*max(dot(n,normalize(vec3(-.41,.63,.74))),0.));
    vec3 color=albedo*light+reflectivity*spec+rim*reflectivity*vec3(.19,.23,.26);
    if (kind==20 || kind==24 || kind==27 || kind==15) {
        vec3 r=reflect(-v,n);
        float band=smoothstep(.64,.99,cos(r.y*8.+r.z*1.1));
        vec3 environment=mix(vec3(.159,.113,.077),vec3(.35,.442,.55),r.y*.5+.5)+vec3(.4,.364,.26)*band;
        color+=environment*reflectivity*(.18+.65*rim);
    }
    if (kind==32 || kind==33) {
        // Reflect the ceiling coffers only where the reflected ray meets the ceiling.
        vec3 ray=reflect(-v,n);
        vec2 ceilingPoint=position.xz+ray.xz*((6.68-position.y)/max(ray.y,.04))-vec2(0.,36.);
        float inside=1.-smoothstep(8.7,10.,max(abs(ceilingPoint.x),abs(ceilingPoint.y)));
        float rail=grid(ceilingPoint*.25+.5,.027);
        float boss=length(fract(ceilingPoint*.25+.5)-.5);
        vec3 coffer=vec3(.095,.116,.173)+vec3(.85,.55,.21)*(rail+.7*(1.-smoothstep(.026,.085,boss)));
        color+=inside*coffer*reflectivity*(.17+.28*rim)*power;
    }
    float alpha=tint.a;
    if (kind==11 || kind==16) {
        vec3 reflection=reflect(-v,n);
        float stripe=smoothstep(.88,.996,sin(reflection.y*11.+reflection.x*4.+position.y*.7));
        if (kind==16) {
            float t=clockTime*.54;
            float wave=noise(uv*7.+t)+noise(uv*18.-t*.81);
            stripe+=.33*wave;
            alpha=max(alpha,.65);
        }
        color=mix(albedo*vec3(.74,.87,.91),vec3(.67,.84,.93),.23+rim*.43)+stripe*.124+spec*.36;
        alpha=min(.91,alpha+rim*.33+stripe*.035);
    }
    if (kind==12) {
        color=mix(albedo*.21,albedo*1.19+albedo*albedo*.18,glow);
        if (inHand!=0) color=albedo*1.24;
    }
    color+=accent*vec3(1.,.605,.20)*(.07+.38*rim);
    if (damagedParts>0) color=mechanism(color,v,length(fwidth(grain)));
    float fog=1.-exp(-.000102*distanceToEye*distanceToEye);
    color=mix(color,vec3(.68,.75,.78),fog*.91);
    // Scale all channels together to keep the tint of the oak in a pool of warm light.
    if (kind!=12) {
        float peak=max(color.r,max(color.g,color.b));
        float excess=max(0.,peak-.68);
        float white=.68+.32*excess/(.32+excess);
        color*=min(1.,white/max(peak,.0001));
    }
    if (playerScan.y>0.) {
        // World cells give adjacent meshes one continuous, broken scan edge.
        vec3 cell=floor(position*vec3(39.,92.,39.));
        float seed=fract(dot(cell,vec3(.1031,.317,.713)));
        seed=fract(seed*(seed+31.7));
        float distanceBelow=playerScan.x-position.y;
        if (distanceBelow<(seed-.5)*.24) discard;
        float band=1.-smoothstep(.015,.23,abs(distanceBelow));
        vec3 glowColor=mix(vec3(.24,.36,1.),vec3(.12,1.,.98),seed);
        color=mix(color,glowColor,band);
        color+=band*band*vec3(.5,.8,1.);
        color+=glowColor*rim*.58*playerScan.y;
        alpha=max(alpha,band);
    }
    finalColor=vec4(max(vec3(.001),color),alpha);
}
)GLSL";

constexpr auto sky = R"GLSL(#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform vec3 forward, rightAxis, topAxis, sunDirection;
uniform vec2 size;
uniform float clockTime;
float hash(vec2 p) {
    vec3 x=fract(p.xyx*.1031); x+=dot(x,x.yzx+33.33);
    return fract((x.x+x.y)*x.z);
}
float noise(vec2 p) {
    vec2 i=floor(p),f=fract(p); f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1)),f.x),f.y);
}
void main(){
    vec2 xy=gl_FragCoord.xy/size*2.-1.;
    vec3 ray=normalize(forward+rightAxis*xy.x+topAxis*xy.y);
    float height=max(.0,ray.y);
    vec3 color=mix(vec3(.87,.884,.857),vec3(.255,.557,.77),sqrt(height));
    vec2 cloud=ray.xz/(height+.19)*2.1+vec2(clockTime*.003,0.);
    float density=noise(cloud)*.68+noise(cloud*3.1)*.233+noise(cloud*7.9)*.087;
    color=mix(color,vec3(.98,.94,.87),smoothstep(.47,.78,density)*.77);
    float sun=max(dot(ray,sunDirection),0.);
    color+=vec3(1.,.83,.57)*(.35*pow(sun,12.)+.41*pow(sun,240.)+1.1*pow(sun,2200.));
    finalColor=vec4(color,1.);
}
)GLSL";
} // namespace office::glsl
