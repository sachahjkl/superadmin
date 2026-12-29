#include "previews.hpp"
#include "../native/scene.hpp"
#include "../native/mug.hpp"

namespace office {
namespace {

constexpr int tile=256, samples=2, side=tile*samples;
constexpr int columns=6;
constexpr float empty=-10000;

// Degrees about the object, then elevation, then rotation in the image plane.
constexpr PreviewView views[]{
    {111,15,-18}, {119,24,-28}, {-51,38,6}, {-18,24,-10}, {47,20}, {31,25,-12},
    {112,18,-28}, {119,21,-22},
    {119,29,-23}, {53,27,-26}, {48,37,-12}, {110,20,-9},
    {5,22}, {143,20}, {-34,27}, {23,17}, {-18,21,-10}, {-44,43},
    {-32,20}, {30,14}, {-21,12}, {44,24}, {24,28}, {-28,14},
    {34,18}, {-25,38}, {48,30}, {-61,18}, {24,28}, {-26,17},
    {-18,60}, {28,18}, {-45,21}, {-28,16}, {143,16}
};
constexpr int rows=(int(std::size(views))+columns-1)/columns;

struct Pixel {
    float depth=empty;
    V normal{}, color{};
    Finish finish{};
    float alpha=0;
};

V triple(const vector<float> &values,int i) {
    return {values[i*3],values[i*3+1],values[i*3+2]};
}

struct Camera {
    Q rotation;
    V centre;
    float scale,base,halfWidth;

    Camera(const Geometry &model,PreviewView view,PreviewStyle style) {
        rotation=compose(rz(view.roll*DEG2RAD),compose(rx(view.pitch*DEG2RAD),ry(view.yaw*DEG2RAD)));
        V low{100,100,100},high=low*(-1.f);
        for (auto mesh:{&model.opaque,&model.glass}) {
            for (int i=0;i<mesh->triangles()*3;++i) {
                const V v=rotate(rotation,triple(mesh->vertices,i));
                low=Vector3Min(low,v);
                high=Vector3Max(high,v);
            }
        }
        centre=(low+high)*.5f;
        // Action cells need room for the bottom of the shadow and a clear mipmap gutter.
        const float span=style==PreviewStyle::Action ? .80f : .896f;
        scale=side*span/std::max(high.x-low.x,high.y-low.y);
        base=tile*.5f+(high.y-low.y)*scale/(2*samples);
        halfWidth=(high.x-low.x)*scale/(2*samples);
    }

    V project(V point) const {
        const V v=(rotate(rotation,point)-centre)*scale;
        return {side*.5f+v.x,side*.5f-v.y,v.z};
    }
};

float cross(V a,V b) { return a.x*b.y-a.y*b.x; }

void rasterize(vector<Pixel> &buffer,const MeshData &mesh,const Camera &camera) {
    for (int i=0;i<mesh.triangles()*3;i+=3) {
        const V a=camera.project(triple(mesh.vertices,i));
        const V b=camera.project(triple(mesh.vertices,i+1));
        const V c=camera.project(triple(mesh.vertices,i+2));
        const V ab=b-a,ac=c-a;
        const float area=cross(ab,ac);
        if (std::abs(area)<.00001f) continue;
        const V n=rotate(camera.rotation,triple(mesh.normals,i));
        const V dn=rotate(camera.rotation,triple(mesh.normals,i+1))-n;
        const V en=rotate(camera.rotation,triple(mesh.normals,i+2))-n;
        const auto *color=&mesh.colors[i*4];
        const int right=int(std::max({a.x,b.x,c.x})),bottom=int(std::max({a.y,b.y,c.y}));
        for (int y=int(std::min({a.y,b.y,c.y}));y<=bottom;++y) {
            for (int x=int(std::min({a.x,b.x,c.x}));x<=right;++x) {
                const V offset{x+.5f-a.x,y+.5f-a.y,0};
                const float u=cross(offset,ac)/area,v=cross(ab,offset)/area;
                if (u<0 || v<0 || u+v>1) continue;
                Pixel &pixel=buffer[y*side+x];
                const float depth=a.z+u*ab.z+v*ac.z;
                if (depth<=pixel.depth) continue;
                pixel.depth=depth;
                pixel.normal=Vector3Normalize(n+dn*u+en*v);
                pixel.color={float(color[0]),float(color[1]),float(color[2])};
                pixel.finish=Finish(int(mesh.uv[i*2]));
                pixel.alpha=color[3]/255.f;
            }
        }
    }
}

// Recover the angle on the cup wall so the artwork follows its taper and silhouette.
void printCup(vector<Pixel> &buffer,const Camera &camera,const Imprint &mark,const Image &logo) {
    if (mark.radius<=0 || logo.width<=0 || logo.height<=0 ||
        logo.rgba.size()!=size_t(logo.width)*logo.height*4) return;
    const Q inverse=QuaternionInvert(camera.rotation);
    for (int y=0;y<side;++y) for (int x=0;x<side;++x) {
        auto &pixel=buffer[y*side+x];
        if (pixel.finish!=Finish::Ceramic) continue;
        const V p{(x+.5f-side*.5f)/camera.scale,(side*.5f-y-.5f)/camera.scale,pixel.depth/camera.scale};
        const V local=mark.pose.local(rotate(inverse,p+camera.centre));
        const float v=.5f-local.y/mark.size.y;
        const float u=.5f+std::atan2(local.x,local.z)*mark.radius/mark.size.x;
        if (u<0 || u>=1 || v<0 || v>=1) continue;
        if (std::abs(std::hypot(local.x,local.z)-mark.radius-local.y*mark.taper)>.001f) continue;
        const auto *ink=&logo.rgba[4*(int(v*logo.height)*logo.width+int(u*logo.width))];
        pixel.color=Vector3Lerp(pixel.color,{float(ink[0]),float(ink[1]),float(ink[2])},ink[3]/255.f);
    }
}

// Opposite neighbours at three radii darken joints without shading the silhouette.
float occlusion(const vector<Pixel> &buffer,int x,int y) {
    const Pixel &p=buffer[y*side+x];
    float sum=0;
    for (int radius:{3,10,31}) {
        for (int dy:{-radius,0,radius}) for (int dx:{-radius,0,radius}) {
            if ((!dx && !dy) || x+dx<0 || x+dx>=side || y+dy<0 || y+dy>=side) continue;
            const float dz=buffer[(y+dy)*side+x+dx].depth-p.depth;
            if (std::abs(dz)>radius*5) continue;
            const float height=dx*p.normal.x-dy*p.normal.y+dz*p.normal.z;
            const float distance=std::sqrt(float(dx*dx+dy*dy)+dz*dz);
            sum+=std::max(0.f,height/distance-.08f)*(1-distance/(radius*6));
        }
    }
    return std::max(.52f,1-sum*.084f);
}

float lobe(float dot,int power) {
    float value=std::max(0.f,dot);
    for (int i=1;i<power;i*=2) value*=value;
    return value;
}

V shade(const Pixel &p,float ambient) {
    const V n=p.normal;
    const bool metal=p.finish==Finish::Metal || p.finish==Finish::Gunmetal ||
                     p.finish==Finish::Brushed || p.finish==Finish::Chrome;
    const bool gloss=p.finish==Finish::Ceramic || p.finish==Finish::Enamel ||
                     p.finish==Finish::Glass || p.finish==Finish::Water;
    const float key=std::max(0.f,Vector3DotProduct(n,{-.54f,.72f,.43f}));
    const float fill=std::max(0.f,Vector3DotProduct(n,{.8f,.17f,.57f}));
    const float rim=lobe(Vector3DotProduct(n,{.78f,.61f,-.12f}),4);
    const float reflection=lobe(Vector3DotProduct(n,{-.32f,.425f,.846f}),metal?16:32);
    const float edge=lobe(1-std::abs(n.z),4);
    const float shine=metal?120.f:gloss?62.f:23.f;
    const float diffuse=p.finish==Finish::Light?1.18f:.63f+.49f*key+.19f*fill+.09f*n.y;
    const float strip=lobe(Vector3DotProduct(n,{.84f,.22f,.495f}),8);
    const V light=V{1,.96f,.9f}*(reflection*shine)+
                  V{.78f,.9f,1}*((rim+edge*.65f+strip*.58f)*(shine*.76f+32));
    return (p.color*diffuse+light)*ambient;
}

unsigned char byte(float channel) {
    return (unsigned char)std::clamp(channel+.5f,0.f,255.f);
}

// Build both contours from the same silhouette. The display then samples a single
// texture, even when the icon spans only a few dozen pixels on a phone.
void outline(Image &out,int left,int top) {
    auto pixel=[&](int x,int y) { return &out.rgba[4*((top+y)*out.width+left+x)]; };
    auto inside=[&](int x,int y) {
        return unsigned(x)<tile && unsigned(y)<tile && pixel(x,y)[3]>=96;
    };
    constexpr int reach=16;
    vector<int> squared(tile*tile,reach*reach);
    for (int y=0;y<tile;++y) for (int x=0;x<tile;++x) {
        if (!inside(x,y)) continue;
        squared[y*tile+x]=0;
        if (inside(x-1,y) && inside(x+1,y) && inside(x,y-1) && inside(x,y+1)) continue;
        for (int j=std::max(0,y-reach);j<=std::min(tile-1,y+reach);++j) {
            for (int i=std::max(0,x-reach);i<=std::min(tile-1,x+reach);++i) {
                int &d=squared[j*tile+i];
                d=std::min(d,(i-x)*(i-x)+(j-y)*(j-y));
            }
        }
    }
    for (int y=0;y<tile;++y) for (int x=0;x<tile;++x) {
        const int d=squared[y*tile+x];
        if (!d) continue;
        const float distance=std::sqrt(float(d));
        const float light=std::clamp(5.f-distance,0.f,1.f);
        const float dark=std::clamp(10.5f-distance,0.f,1.f);
        const float drop=y>=5 ? std::sqrt(float(squared[(y-5)*tile+x])) : reach;
        const float soft=std::clamp((reach-drop)/10.f,0.f,1.f);
        const float shadow=.82f*soft*soft*(3-2*soft);
        const float opacity=dark+(1-dark)*shadow;
        if (opacity==0) continue;
        const V rim=Vector3Lerp({14,18,24},{242,246,247},light);
        auto *p=pixel(x,y);
        const float alpha=p[3]/255.f;
        const float total=alpha+(1-alpha)*opacity;
        const V object{float(p[0]),float(p[1]),float(p[2])};
        const V colour=Vector3Lerp(rim,object,alpha/total);
        p[0]=byte(colour.x); p[1]=byte(colour.y); p[2]=byte(colour.z); p[3]=byte(255*total);
    }
}

} // namespace

void renderPreview(Image &out,int index,const Parts &parts,PreviewView view,const Image &logo,PreviewStyle style) {
    const int stride=out.width/tile;
    if (!stride || index<0 || index>=stride*(out.height/tile) ||
        out.rgba.size()!=size_t(out.width)*out.height*4) return;
    const Geometry model=tessellate(parts);
    const Camera camera(model,view,style);
    vector<Pixel> solid(side*side),glass;
    rasterize(solid,model.opaque,camera);
    for (auto &mark:model.marks) printCup(solid,camera,mark,logo);
    if (model.glass.triangles()) {
        glass.resize(side*side);
        rasterize(glass,model.glass,camera);
    }
    for (int y=0;y<tile;++y) for (int x=0;x<tile;++x) {
        V color{};
        float alpha=0;
        for (int j=0;j<samples;++j) for (int i=0;i<samples;++i) {
            const int sx=x*samples+i,sy=y*samples+j,k=sy*side+sx;
            const Pixel &p=solid[k];
            const Pixel *pane=glass.empty()?nullptr:&glass[k];
            const float cover=pane && pane->depth>p.depth ? pane->alpha : 0;
            if (cover) color+=shade(*pane,1)*cover;
            if (p.alpha) color+=shade(p,occlusion(solid,sx,sy))*(1-cover);
            alpha+=cover+p.alpha*(1-cover);
        }
        if (alpha) color=color*(1/alpha);
        alpha/=samples*samples;
        const float dx=(x-tile*.5f)/(camera.halfWidth*.91f),dy=(y-camera.base)/10;
        const float shadow=style==PreviewStyle::Model ? .32f*lobe(1-dx*dx-dy*dy,2) : 0;
        // Composite the shadow in premultiplied space, then store straight RGBA.
        const float opacity=alpha+shadow*(1-alpha);
        if (opacity==0) continue;
        color=color*(alpha/opacity);
        const int u=index%stride*tile+x,v=index/stride*tile+y;
        auto *dest=&out.rgba[4*(v*out.width+u)];
        dest[0]=byte(color.x); dest[1]=byte(color.y); dest[2]=byte(color.z); dest[3]=byte(255*opacity);
    }
    if (style==PreviewStyle::Action) outline(out,index%stride*tile,index/stride*tile);
}

void renderToolIcon(Image &out,int index,Tool tool,const Image &logo) {
    renderPreview(out,index,makeTool(tool,false),views[int(tool)-1],logo);
}

Image previewAtlas(const Image &froment) {
    Image out{columns*tile,rows*tile,{}};
    out.rgba.resize(out.width*out.height*4);
    int index=0;
    auto add=[&](const Parts &parts) {
        if (index>=int(std::size(views))) return;
        renderPreview(out,index,parts,views[index],froment,PreviewStyle::Model);
        ++index;
    };
    for (int i=1;i<int(Tool::Count);++i) add(makeTool(Tool(i),false));
    for (auto &name:propNames()) {
        auto item=makeProp(name,"",{});
        if (item.use==Use::Coffee) ceramic::coffeeSurface(item.parts,ceramic::desk,20,4);
        add(item.parts);
    }
    return out;
}
} // namespace office
