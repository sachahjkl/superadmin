#include "renderer.hpp"
#include "monitor_arm.hpp"
#include "decals.hpp"
#include "liquid.hpp"
#include "mug.hpp"
#include "materials.hpp"
#include "optics.hpp"
#include "monitors.hpp"
#include "toy_view.hpp"
#include "experiment_view.hpp"
#include "portal_draw.hpp"
#include "staff_props.hpp"
#include "rise.hpp"
#include <rlgl.h>
#include <cstdio>
#include <stdexcept>

namespace office {
namespace {

void drawPressure(const Frame &frame) {
    const float d=frame.pressureDistance;
    if (d<=0) return;
    const float opacity=std::min(1.f,(12.f-d)*.5f);
    const V centre=frame.pressure.point(front*d);
    const auto vertex=[&](V at,float brightness) {
        rlColor4ub(97,229,255,static_cast<unsigned char>(opacity*brightness));
        rlVertex3f(at.x,at.y,at.z);
    };
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    rlBegin(RL_QUADS);
    for (int ring=0;ring<3;++ring) {
        const float radius=(.078f+.164f*d)*(1-.18f*ring);
        const V at=centre+rotate(frame.pressure.rot,{0,0,ring*std::min(.23f,d*.074f)});
        const float peak=218.f/(1+ring);
        V previous=rotate(frame.pressure.rot,{radius,0,0});
        for (int i=1;i<=40;++i) {
            const float a=i*PI/20;
            const V next=rotate(frame.pressure.rot,{radius*std::cos(a),radius*std::sin(a),0});
            vertex(at+previous*.78f,0);
            vertex(at+previous,peak);
            vertex(at+next,peak);
            vertex(at+next*.78f,0);
            vertex(at+previous,peak);
            vertex(at+previous*1.04f,0);
            vertex(at+next*1.04f,0);
            vertex(at+next,peak);
            previous=next;
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

constexpr int maxLights=16;
const V sunlight=Vector3Normalize({-.48f,.94f,.31f});

struct Target {
    RenderTexture rt{};
    Target()=default;
    Target(const Target &)=delete;
    ~Target() { reset(); }
    void reset() {
        if (rt.id) UnloadRenderTexture(rt);
        rt={};
    }
    void make(int w,int h,bool depth=false) {
        if (rt.id && rt.texture.width==w && rt.texture.height==h) return;
        reset();
        if (!depth) rt=LoadRenderTexture(w,h);
        else {
            rt.id=rlLoadFramebuffer();
            rlEnableFramebuffer(rt.id);
            constexpr int format=PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
            rt.texture={rlLoadTexture(nullptr,w,h,format,1),w,h,1,format};
            rt.depth={rlLoadTextureDepth(w,h,false),w,h,1,19};
            rlFramebufferAttach(rt.id,rt.texture.id,RL_ATTACHMENT_COLOR_CHANNEL0,RL_ATTACHMENT_TEXTURE2D,0);
            rlFramebufferAttach(rt.id,rt.depth.id,RL_ATTACHMENT_DEPTH,RL_ATTACHMENT_TEXTURE2D,0);
            bool okay=rlFramebufferComplete(rt.id);
            rlDisableFramebuffer();
            if (!okay) throw std::runtime_error("The graphics driver cannot allocate a depth texture.");
            SetTextureWrap(rt.depth,TEXTURE_WRAP_CLAMP);
        }
        if (!rt.id || !rt.texture.id) throw std::runtime_error("The graphics driver cannot allocate a render target.");
        SetTextureFilter(rt.texture,TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(rt.texture,TEXTURE_WRAP_CLAMP);
    }
    void begin() const { BeginTextureMode(rt); }
    void show(int w,int h) const {
        DrawTexturePro(rt.texture,{0,0,float(rt.texture.width),-float(rt.texture.height)},
                       {0,0,float(w),float(h)},{},0,WHITE);
    }
};

// UploadMesh borrows vector storage here. Only the VAO and the VBOs outlive the upload.
struct Batch {
    Mesh mesh{};
    Batch()=default;
    Batch(Batch &&from) noexcept : mesh(std::exchange(from.mesh,{})) {}
    Batch(const Batch &)=delete;
    ~Batch() { if (mesh.vaoId) UnloadMesh(mesh); }
    void load(MeshData &m) {
        if (!m.triangles()) return;
        mesh.triangleCount=m.triangles();
        mesh.vertexCount=mesh.triangleCount*3;
        mesh.vertices=m.vertices.data();
        mesh.normals=m.normals.data();
        mesh.texcoords=m.uv.data();
        mesh.texcoords2=m.edges.data();
        mesh.colors=m.colors.data();
        UploadMesh(&mesh,false);
        mesh.vertices=mesh.normals=mesh.texcoords=mesh.texcoords2=nullptr;
        mesh.colors=nullptr;
        if (!mesh.vaoId) throw std::runtime_error("The graphics driver did not upload an office model.");
    }
    void draw() const {
        if (!mesh.vaoId) return;
        rlEnableVertexArray(mesh.vaoId);
        rlDrawVertexArray(0,mesh.vertexCount);
    }
};
struct Model {
    Batch solid,glass;
    vector<Imprint> marks;
    void load(Geometry &geometry) {
        solid.load(geometry.opaque);
        glass.load(geometry.glass);
        marks=std::move(geometry.marks);
    }
};
struct Character {
    Model model;
    RestPose rest;
    Palette palette;
    void load(SkinMesh &skin) {
        model.load(skin.geometry);
        rest=skin.rest;
    }
};
struct StaticModel {
    Model model;
    V centre;
    float radius;
};
struct Monitor {
    Target target;
    double painted=-10;
    uint64_t revision=0, selection=0, experiment=0;
    int64_t epoch=0;
    int safeDays=-1, assignment=-1;
    bool valid=false, online=false;

    void update(const Frame &frame,const Type &fonts,Texture logo,const Panel &panel,
                const Snapshot &state,bool detailed) {
        const int scale=detailed ? 1 : 4;
        const int w=panel.content==Display::Forks ? 1280 : panel.content==Display::Directory ? 1024 : 768;
        const int h=std::clamp(int(w*panel.size.y/std::max(.01f,panel.size.x)),128,904);
        target.make(w/scale,h/scale);
        const auto *person=state.find(panel.person);
        const auto *media=person && panel.content==Display::Work ? person->image.get() : nullptr;
        struct Upload {
            Texture image{};
            ~Upload() { if (image.id) UnloadTexture(image); }
        } work;
        if (media && media->width>0 && media->height>0 && media->rgba.size()==size_t(media->width)*media->height*4) {
            ::Image pixels{(void*)media->rgba.data(),media->width,media->height,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
            work.image=LoadTextureFromImage(pixels);
            if (work.image.id) SetTextureFilter(work.image,TEXTURE_FILTER_BILINEAR);
        }
        target.begin();
        const double seconds=panel.content==Display::Clock ? frame.local.seconds : frame.time;
        paintScreen({w/scale,h/scale,frame.safeDays,seconds,fonts,state,panel,frame.bench,frame.forks,work.image,logo});
        EndTextureMode();
        GenTextureMipmaps(&target.rt.texture);
        SetTextureFilter(target.rt.texture,TEXTURE_FILTER_TRILINEAR);
        revision=state.revision;
        selection=frame.forks.revision;
        experiment=frame.bench.revision;
        epoch=state.epoch;
        online=state.online;
        safeDays=frame.safeDays;
        painted=frame.time;
        valid=true;
    }
};
struct Gallery {
    vector<StaticModel> fixed;
    vector<Model> objects;
    vector<Character> staff;
    Lighting lighting;
    Texture field{};
    explicit Gallery(Prepared &scene) {
        fixed.reserve(scene.fixed.size());
        for (auto &block:scene.fixed) {
            auto &piece=fixed.emplace_back();
            piece.centre=block.centre;
            piece.radius=block.radius;
            piece.model.load(block.mesh);
        }
        objects.resize(scene.objects.size());
        for (size_t i=0;i<objects.size();++i) objects[i].load(scene.objects[i]);
        staff.resize(scene.staff.size());
        for (size_t i=0;i<staff.size();++i) staff[i].load(scene.staff[i]);
        auto &map=scene.lighting.field;
        field=LoadTextureFromImage({map.rgba.data(),map.width,map.height,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
        if (!field.id) throw std::runtime_error("Cannot upload the office light map.");
        SetTextureFilter(field,TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(field,TEXTURE_WRAP_CLAMP);
        lighting.coordinates=scene.lighting.coordinates;
        lighting.columns=scene.lighting.columns;
        lighting.rows=scene.lighting.rows;
        lighting.nearby=std::move(scene.lighting.nearby);
    }
    ~Gallery() { UnloadTexture(field); }
};
struct Draw {
    const Model *model;
    Matrix transform;
    float glow,accent;
    Pose pose;
    const Character *character;
    const Employee *damaged;
    void position(int world,int bones) const {
        if (character) rlSetUniform(bones,character->palette.data(),SHADER_UNIFORM_VEC4,int(character->palette.size()));
        else rlSetUniformMatrix(world,transform);
    }
};
Matrix transform(Pose pose) {
    Matrix m=QuaternionToMatrix(pose.rot);
    m.m12=pose.pos.x; m.m13=pose.pos.y; m.m14=pose.pos.z;
    return m;
}
Matrix projection() { return MatrixMultiply(rlGetMatrixModelview(),rlGetMatrixProjection()); }
void vertex(V p,float u,float v) { rlTexCoord2f(u,v); rlVertex3f(p.x,p.y,p.z); }
void quad(Pose frame,float l,float r,float b,float t,float u0,float v0,float u1,float v1,Color c) {
    rlColor4ub(c.r,c.g,c.b,c.a);
    vertex(frame.point({l,t,0}),u0,v0);
    vertex(frame.point({l,b,0}),u0,v1);
    vertex(frame.point({r,b,0}),u1,v1);
    vertex(frame.point({r,t,0}),u1,v0);
}
void lettering(const Font &font,Pose pose,Vector2 size,string_view value,Color color,int align=0) {
    if (value.empty() || size.x<=0 || size.y<=0) return;
    std::array<int,128> indices;
    int count=0;
    float x=0;
    while (!value.empty() && count<int(indices.size())) {
        int n=0;
        int cp=GetCodepointNext(value.data(),&n);
        if (n<=0 || size_t(n)>value.size()) break;
        value.remove_prefix(n);
        if (cp<32) cp=32;
        int k=GetGlyphIndex(font,cp);
        if (k<0) continue;
        indices[count++]=k;
        x+=font.glyphs[k].advanceX ? font.glyphs[k].advanceX : font.recs[k].width;
    }
    float scale=std::min(size.y*1.23f/font.baseSize,size.x/std::max(1.f,x));
    float pen=align==0 ? -x*scale*.5f : (align<0 ? -size.x*.5f : size.x*.5f-x*scale);
    const float top=font.baseSize*scale*.512f;
    rlCheckRenderBatchLimit(count*4);
    rlSetTexture(font.texture.id);
    rlBegin(RL_QUADS);
    for (int j=0;j<count;++j) {
        int i=indices[j];
        const auto &g=font.glyphs[i];
        const auto &r=font.recs[i];
        if (r.width>0 && g.value!=32) {
            float l=pen+(g.offsetX-1)*scale,t=top-(g.offsetY-1)*scale;
            quad(pose,l,l+(r.width+2)*scale,t-(r.height+2)*scale,t,
                 (r.x-1)/font.texture.width,(r.y-1)/font.texture.height,
                 (r.x+r.width+1)/font.texture.width,(r.y+r.height+1)/font.texture.height,color);
        }
        pen+=(g.advanceX ? g.advanceX : r.width)*scale;
    }
    rlEnd();
}

// Project a miniature office onto the backing plate. The real panels mask it during the fold.
Pose preview(Pose frame,V eye,Color lamp,float time,bool running) {
    const Pose screen=frame.at({0,0,-.032f});
    const V local=frame.local(eye);
    const float x=std::clamp(local.x*.52f,-.23f,.23f);
    const float y=std::clamp(local.y*.72f,-.35f,.48f);
    const float range=std::clamp(local.z,.45f,3.f);
    auto depth=[&](float d) { return range/(range+d); };
    auto point=[&](float u,float v,float k) { return V{x+(u-x)*k,y+(v-y)*k,0}; };
    rlCheckRenderBatchLimit(384);
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    auto rect=[&](float k,float l,float r,float b,float t,Color c) {
        V a=point(l,b,k),z=point(r,t,k);
        quad(screen,a.x,z.x,a.y,z.y,0,1,1,0,c);
    };
    auto strip=[&](float a,float b,float l,float r,float h,Color c) {
        rlColor4ub(c.r,c.g,c.b,c.a);
        for (auto v:{point(l,h,b),point(l,h,a),point(r,h,a),point(r,h,b)})
            vertex(screen.point(v),0,0);
    };
    const float far=depth(2.4f);
    rect(1,-.55f,.55f,-1.18f,1.10f,rgb(0x345055));
    strip(1,far,-.55f,.55f,-1.18f,rgb(0x28373e));
    strip(far,1,-.55f,.55f,1.10f,rgb(0x9ca99e));
    for (int i=0;i<6;++i) {
        const float k=depth(.4f*i);
        strip(depth(.4f*i+.13f),k,-.29f,.29f,1.095f,rgb(0xffedb5));
        strip(k,depth(.4f*i+.015f),-.54f,.54f,-1.18f,rgb(0x637277));
        for (float u:{-.49f,.49f}) {
            strip(k,depth(.4f*i+.32f),u-.009f,u+.009f,-1.18f,rgb(0x70ffe1));
            rect(k,u-.008f,u+.008f,-1.15f,1.08f,rgb(0x71928b));
        }
    }
    rect(far,-.55f,.55f,-1.18f,1.10f,rgb(0x17313a));
    for (int i=0;i<5;++i) {
        float u=-.49f+.2f*i;
        rect(far,u,u+.18f,-.38f,.94f,rgb(0xf6c783));
        rect(far,u,u+.18f,-.38f,.09f*(i%3),rgb(0x52737c));
    }
    const float desk=depth(.89f);
    for (float u:{-.39f,.39f}) rect(desk,u-.028f,u+.028f,-1.18f,-.36f,rgb(0x142125));
    rect(desk,-.48f,.48f,-.42f,-.34f,rgb(0xdf9a5d));
    rect(desk,-.48f,.48f,-.37f,-.34f,rgb(0xffd99d));
    rect(desk,-.04f,.04f,-.34f,-.21f,rgb(0x141d24));
    rect(desk,-.36f,.36f,-.25f,.31f,rgb(0x10191e));
    rect(desk,-.33f,.33f,-.21f,.28f,rgb(0x233440));
    rect(desk,-.33f,.33f,.24f,.28f,lamp);
    for (int i=0;i<5;++i) {
        float row=.18f-i*.033f;
        float width=.11f+.045f*((i*3+(running ? int(time*5)%5 : 0))%5);
        rect(desk,-.28f,width,row,row+.014f,i%2 ? lamp : rgb(0xb4c9d4));
    }
    rect(desk,.374f,.462f,-.34f,-.20f,rgb(0xfffaf0));
    rect(desk,.374f,.462f,-.29f,-.26f,lamp);
    rlEnd();
    return screen.at(point(0,-.102f,desk));
}

void ceramicPrint(Pose centre,const Imprint &mark,Texture logo) {
    constexpr int steps=48;
    const float h=.5f*mark.size.y;
    const auto point=[&](float u,float y) {
        float angle=(u-.5f)*mark.size.x/mark.radius;
        float r=mark.radius+mark.taper*y;
        return centre.point({std::sin(angle)*r,y,std::cos(angle)*r});
    };
    rlCheckRenderBatchLimit(4*steps);
    rlSetTexture(logo.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    for (int i=0;i<steps;++i) {
        const float u=float(i)/steps,v=float(i+1)/steps;
        vertex(point(u,h),u,0);
        vertex(point(u,-h),u,1);
        vertex(point(v,-h),v,1);
        vertex(point(v,h),v,0);
    }
    rlEnd();
}

} // namespace

Signs::Signs(Artwork &art) {
    const auto upload=[](Image &artwork) {
        auto image=LoadTextureFromImage({artwork.rgba.data(),artwork.width,artwork.height,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
        if (!image.id) throw std::runtime_error("Cannot upload the office artwork.");
        GenTextureMipmaps(&image);
        SetTextureFilter(image,TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(image,TEXTURE_WRAP_CLAMP);
        return image;
    };
    froment=upload(art.froment);
    neon=upload(art.neon);
    panorama=upload(art.panorama);
    SetTextureWrap(panorama,TEXTURE_WRAP_REPEAT);
    fonts.icons.actions=upload(art.actions);
    fonts.icons.models=upload(art.models);
    for (size_t i=0;i<pictures.size();++i) pictures[i]=upload(art.pictures[i]);
    Font *destinations[]={&fonts.regular,&fonts.bold,&fonts.mono};
    for (int i=0;i<3;++i) {
        auto &face=art.fonts[i];
        auto &font=*destinations[i];
        font=std::exchange(face.font,{});
        font.texture=LoadTextureFromImage(face.atlas);
        if (!font.texture.id) throw std::runtime_error("Cannot upload the office typefaces.");
        GenTextureMipmaps(&font.texture);
        SetTextureFilter(font.texture,TEXTURE_FILTER_TRILINEAR);
    }
}

Signs::~Signs() {
    UnloadTexture(froment);
    UnloadTexture(neon);
    UnloadTexture(panorama);
    UnloadTexture(fonts.icons.actions);
    UnloadTexture(fonts.icons.models);
    for (auto texture:pictures) UnloadTexture(texture);
    for (auto f:{fonts.regular,fonts.bold,fonts.mono}) UnloadFont(f);
}

struct Renderer::Impl {
    const Type &fonts;
    Program material{glsl::vertex.c_str(),glsl::surface,"material"};
    Program depth{glsl::shadowVertex.c_str(),glsl::shadowFragment,"shadow"};
    Program sky{nullptr,glsl::sky,"sky"};
    Program lcd{nullptr,glsl::lcd,"LCD"};
    Program glare{nullptr,glsl::glare,"glare"};
    Program occlusion{nullptr,glsl::occlusion,"ambient occlusion"};
    Program lens{nullptr,glsl::lens,"optical"};
    Program print{glsl::markVertex,nullptr,"equipment imprint"};
    Program decals{glsl::decalVertex,glsl::decalFragment,"surface marks"};
    Program fluid{liquid::vertex,liquid::fragment,"coffee"};
    std::array<Texture,2> surfaces{};
    Texture froment{}, neon{};
    Target scene,sun,local,bloom,blur,ambient;
    research::PortalDrawing portals;
    struct Pass {
        View view;
        Target *target;
        research::PortalWindow window;
        int level=0;
        std::array<research::PortalImage,research::PortalSet::count> images{};
    };
    static constexpr int portalDepth=2;
    std::array<Target,portalDepth*research::PortalSet::count> destinations;
    vector<Pass> passes;
    Matrix sunView{},localView{};
    std::array<Model,int(Tool::Count)> tools;
    std::array<Model,avatar::Count> body;
    std::array<Model,2> paddles;
    Model approved, drink;
    std::array<Model,2> slides;
    std::array<int,CommandWall::size> painted{};
    const std::array<Texture,pictureFiles.size()> &pictures;
    std::array<Model,2> staffProps;
    Character grumbo;
    std::array<Model,4> burdens;
    std::unordered_map<string,Model> props;
    Model door, fold, lever, pendulum, arm, column;
    std::array<Model,2> stands;
    HandPhotos hands;
    std::unordered_map<const Floor*,std::unique_ptr<Gallery>> worlds;
    const Floor *screenFloor=nullptr;
    ScreenSlots slots;
    std::array<Monitor,ScreenSlots::capacity> monitors;
    vector<int> moving,people;
    vector<Draw> opaque,glass,shadows;
    struct Serving { Pose pose; V surface; };
    vector<Serving> mugs;
    size_t playerOpaque=0,playerGlass=0,playerShadows=0;
    Vector2 scan{};
    const Floor *sunFloor=nullptr;
    V sunCentre{};
    double nextSun=-1;
    int width=1,height=1;

    Impl(const Signs &signs,Resources &assets)
        : fonts(signs.fonts),froment(signs.froment),neon(signs.neon),pictures(signs.pictures),hands(assets.hands) {
        for (size_t i=0;i<surfaces.size();++i) {
            auto &a=assets.surfaces[i];
            ::Image pixels{a.rgba.data(),a.width,a.height,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
            auto &tex=surfaces[i];
            tex=LoadTextureFromImage(pixels);
            if (!tex.id) throw std::runtime_error("Cannot upload the surface maps.");
            GenTextureMipmaps(&tex);
            SetTextureFilter(tex,TEXTURE_FILTER_TRILINEAR);
            SetTextureWrap(tex,TEXTURE_WRAP_CLAMP);
        }
        auto &equipment=assets.equipment;
        for (size_t i=0;i<tools.size();++i) tools[i].load(equipment.tools[i]);
        for (size_t i=0;i<body.size();++i) body[i].load(equipment.avatar[i]);
        for (size_t i=0;i<paddles.size();++i) paddles[i].load(equipment.paddles[i]);
        approved.load(equipment.approved);
        for (size_t i=0;i<slides.size();++i) slides[i].load(equipment.slides[i]);
        drink.load(equipment.liquid);
        for (size_t i=0;i<staffProps.size();++i) staffProps[i].load(equipment.staffProps[i]);
        grumbo.load(equipment.grumbo);
        for (size_t j=0;j<burdens.size();++j) burdens[j].load(equipment.burdens[j]);
        for (auto &[key,mesh]:equipment.props) props[key].load(mesh);
        door.load(equipment.door);
        pendulum.load(equipment.pendulum);
        fold.load(equipment.fold);
        lever.load(equipment.lever);
        arm.load(equipment.arm);
        column.load(equipment.column);
        for (int side:{0,1}) stands[side].load(equipment.stands[side]);
        passes.reserve(1+destinations.size());
        rlSetClipPlanes(viewNearPlane,farPlane);
    }
    ~Impl() {
        for (auto texture:surfaces) UnloadTexture(texture);
    }

    void displays(const Frame &frame,const Floor &floor,const Snapshot &state) {
        if (screenFloor!=&floor) {
            slots.panels.fill(-1);
            screenFloor=&floor;
        }
        const auto &screens=floor.level.screens;
        // A monitor visible from both rooms keeps one assignment and one refresh budget.
        floor.visibility.screens.query([&](V p,float radius) {
            for (const auto &pass:passes) if (pass.view.sees(p,radius,26)) return true;
            return false;
        },[&](int i) {
            const auto &panel=screens[i];
            const bool desk=panel.content==Display::Desk || panel.content==Display::Work;
            float nearest=farPlane*farPlane;
            for (const auto &pass:passes) {
                if (pass.view.reads(panel.pose,panel.size,desk ? 14.f : 26.f))
                    nearest=std::min(nearest,Vector3DistanceSqr(panel.pose.pos,pass.view.eye.pos));
            }
            if (nearest<farPlane*farPlane) slots.consider(i,nearest);
        });
        slots.select([&](int i) { monitors[i].valid=false; });

        const auto refresh=[&](int i) {
            const auto &panel=screens[slots.panels[i]];
            auto &m=monitors[i];
            if (panel.content==Display::Command) {
                Panel assigned=panel;
                const auto &slot=frame.wall[panel.slot];
                assigned.person=slot.id;
                m.update(frame,fonts,neon,assigned,state,i<ScreenSlots::detailed);
                m.assignment=slot.assignment;
            } else m.update(frame,fonts,neon,panel,state,i<ScreenSlots::detailed);
        };
        // Fill empty targets first. Refresh the oldest stale panel to avoid starving distant desks.
        int budget=frame.instant ? slots.visible : 2;
        for (int n=0;n<slots.visible;++n) {
            const int i=slots.order[n];
            auto &m=monitors[i];
            const auto &panel=screens[slots.panels[i]];
            if (m.epoch!=state.epoch || m.online!=state.online ||
                (panel.content==Display::Command && m.assignment!=frame.wall[panel.slot].assignment) ||
                (panel.content==Display::Forks && m.selection!=frame.forks.revision) ||
                (panel.content==Display::Research && m.experiment!=frame.bench.revision)) m.valid=false;
            if (budget && (!m.valid || frame.instant)) {
                refresh(i);
                --budget;
            }
        }
        while (budget-- > 0) {
            int oldest=-1;
            for (int n=0;n<slots.visible;++n) {
                const int i=slots.order[n];
                const auto &m=monitors[i];
                const auto content=screens[slots.panels[i]].content;
                const bool clock=content==Display::Clock || content==Display::News ||
                                 (content==Display::Research && frame.bench.printing() && screens[slots.panels[i]].slot==1);
                if (content==Display::Research && !clock) continue;
                if (content==Display::Incident ? m.safeDays==frame.safeDays : !clock && m.revision==state.revision) continue;
                if (frame.time-m.painted>.27 && (oldest<0 || m.painted<monitors[oldest].painted)) oldest=i;
            }
            if (oldest<0) break;
            refresh(oldest);
        }
    }

    void gather(const Frame &frame,const Floor &floor,const View &view,Gallery &g,bool castShadows) {
        opaque.clear(); glass.clear(); shadows.clear();
        mugs.clear();
        auto queue=[&](const Model &model,Pose pose,V centre,float radius,float limit,float glow,float accent,
                       const Character *character=nullptr,const Employee *damaged=nullptr,float length=1) {
            const bool cast=castShadows && model.solid.mesh.vaoId && view.casts(centre,radius);
            const bool seen=view.sees(centre,radius,limit);
            if (!cast && !seen) return;
            Draw draw{&model,transform(pose),glow,accent,pose,character,damaged};
            if (length!=1) draw.transform=MatrixMultiply(MatrixScale(1,length,1),draw.transform);
            if (cast) shadows.push_back(draw);
            if (!seen) return;
            if (model.solid.mesh.vaoId || !model.marks.empty()) opaque.push_back(draw);
            if (model.glass.mesh.vaoId) glass.push_back(draw);
        };
        const auto &index=floor.visibility;
        index.fixed.query([&](V p,float r) {
            return view.sees(p,r) || (castShadows && view.casts(p,r));
        },[&](int i) {
            const auto &block=g.fixed[i];
            queue(block.model,{},block.centre,block.radius,farPlane,floor.lights ? 1.f : .07f,0);
        });

        auto telescope=[&](const Model &model,V start,V end) {
            const float length=Vector3Distance(start,end);
            const Pose pose{start,QuaternionFromVector3ToVector3(up,Vector3Normalize(end-start))};
            queue(model,pose,(start+end)*.5f,length*.5f+.21f,objectRange,1,0,nullptr,nullptr,length);
        };
        auto object=[&](int i) {
            if (!floor.physics.present(i)) return;
            const auto &o=floor.objects[i];
            const auto &e=floor.level.objects[i];
            const Model *model=nullptr;
            if (size_t(i)<g.objects.size()) model=&g.objects[i];
            else if (!o.target.empty()) model=&door;
            else if (auto it=props.find(o.prop);it!=props.end()) model=&it->second;
            if (!model) return;
            const Pose pose=floor.physics.object(i);
            if (e.use==Use::Coffee && e.mass>0 && o.fill>=-.028f && view.sees(pose.pos,.09f,10.f) &&
                pose.local(view.eye.pos).y>.05f) {
                const V surface=Coffee::deskSurface(pose,o.fill);
                if (surface.z>=-.028f)
                    mugs.push_back({pose.at(ceramic::desk.point(0,0,0)),surface});
            }
            if (e.use==Use::Command) {
                if (e.value>=5 && e.value<10) {
                    const int col=e.value%5;
                    queue(stands[col>=2],{mast(col)},mast(col)+up*1.5f,1.1f,objectRange,1,0);
                }
                telescope(arm,elbow(e.value),pose.point({0,0,-.068f}));
            }
            if (e.use==Use::Throne) telescope(column,{0,.19f,37},pose.point({0,-.255f,0}));
            if (e.use==Use::Clock) {
                const Pose pivot=pendulumPose(pose,frame.time);
                queue(pendulum,pivot,pivot.point({0,-.87f,0}),1.05f,objectRange,1,0);
            }
            const float size=Vector3Length(e.bounds.size);
            float glow=(o.switched && (e.use==Use::Lamp || e.use==Use::Lights)) ? 0.f : 1.f;
            queue(*model,pose,pose.pos,e.use==Use::Throne ? 2.f : size*.68f,std::clamp(size*42.f,10.f,objectRange),glow,
                  frame.highlight==i && !view.throughPortal() ? 1.f : 0.f);
            if (e.use==Use::Shortcut) {
                const float f=std::clamp((o.time-.14f)/.86f,0.f,1.f);
                const float angle=1.44f*f*f*(3-2*f);
                for (float side:{-1.f,1.f}) {
                    Pose outer=pose.at({side*.548f,0,0},ry(side*angle));
                    Pose inner=outer.at({-side*.274f,0,0},ry(-2*side*angle));
                    for (auto pivot:{outer,inner}) {
                        auto centre=pivot.at({-side*.137f,0,0});
                        queue(fold,centre,centre.pos,1.24f,objectRange,1,0);
                    }
                    if (side<0) {
                        float turn=.47f*std::clamp(std::min(o.time,.37f-o.time)*8,0.f,1.f);
                        auto handle=inner.at({.213f,-.202f,.016f},rz(turn));
                        queue(lever,handle,handle.pos,.18f,objectRange,1,0);
                    }
                }
            }
        };
        index.objects.query([&](V p,float r) {
            return view.sees(p,r,objectRange) || (castShadows && view.casts(p,r));
        },object);
        for (int i:floor.shortcuts) object(i);
        floor.physics.nearby(view.eye.pos,view.movingExtent(index.movingRadius),moving,people);
        for (int i:moving) object(i);

        for (int i:people) {
            const auto &employee=floor.staff[i];
            const auto &bones=employee.bones;
            if (Vector3DistanceSqr(bones[Hips].pos,view.eye.pos)>staffRange*staffRange) continue;
            const bool caretaker=i==floor.grumbo.index;
            auto &character=caretaker ? grumbo : g.staff[i];
            const bool fallen=floor.physics.fallen(i);
            Vector2 planted=fallen ? Vector2{} : Vector2{1,1};
            if (!fallen && employee.recovery)
                planted=footPlants(employee.recovery->fallen,employee.recovery->progress);
            character.palette=skinPose(bones,character.rest,planted);
            queue(character.model,bones[Chest],bones[Hips].pos,1.42f,31,1,0,&character,
                  !caretaker && employee.damage.active() ? &employee : nullptr);
            if (fallen || employee.recovery) continue;
            if (caretaker) {
                if (floor.grumbo.pushingCart) continue;
                const auto job=floor.grumbo.job;
                const auto pose=burdenPose(bones,job);
                queue(burdens[size_t(job)],pose,pose.pos,1.24f,31,1,0);
                continue;
            }
            if (employee.gesture < 1 || (employee.initialized && !employee.connected)) continue;
            if (auto prop=staffPropPose(bones,employee.last))
                queue(staffProps[size_t(prop->prop)],prop->pose,prop->pose.pos,.25f,22,1,0);
        }
        // The player ends each batch. Switch uniforms once for the whole avatar.
        playerOpaque=opaque.size();
        playerGlass=glass.size();
        playerShadows=shadows.size();
        scan={};
        if (const auto &bodyPose=frame.actor(view)) {
            const auto &actor=*bodyPose;
            if (frame.teleport.active()) {
                const float hip=actor.poses[avatar::Torso].pos.y;
                scan={frame.teleport.height(hip),frame.teleport.strength()};
            }
            const auto drawPart=[&](int part) {
                const auto &pose=actor.poses[part];
                queue(body[part],pose,pose.pos,.66f,12,1,0);
            };
            for (int i=0;i<avatar::LeftHand;++i) drawPart(i);
            drawPart(actor.left);
            drawPart(actor.right);
            if (frame.tool!=Tool::Hands && !frame.thrown)
                queue(heldModel(frame),actor.tool,actor.poses[actor.right].pos,.86f,12,1,0);
            if (sandboxWeapon(frame.tool))
                queue(slides[int(frame.tool)-int(Tool::Shotgun)],frame.slidePose(actor.tool),
                      actor.poses[actor.right].pos,.86f,12,1,0);
        }
    }

    Matrix shadowPass(Target &target,Camera camera,float ceiling) {
        target.begin();
        ClearBackground(WHITE);
        BeginMode3D(camera);
        rlColorMask(false,false,false,false);
        Matrix vp=projection();
        depth.start();
        depth.set("viewProjection",vp);
        depth.set("ceiling",ceiling);
        int loc=depth.location("world"),bones=depth.location("bones[0]");
        for (size_t i=0;i<shadows.size();++i) {
            if (i==playerShadows && scan.y>0) depth.set("ceiling",std::min(ceiling,scan.x));
            const auto &d=shadows[i];
            d.position(loc,bones);
            d.model->solid.draw();
        }
        rlDisableVertexArray();
        rlDisableShader();
        rlColorMask(true,true,true,true);
        EndMode3D();
        EndTextureMode();
        return vp;
    }
    void lighting(const Frame &frame,const Settings &settings,const Floor &floor,const View &view) {
        const int quality=settings.quality;
        const int exterior=quality==2 ? 2048 : quality==1 ? 1024 : 768;
        const int interior=quality==2 ? 1536 : quality==1 ? 896 : 576;
        if (sunFloor!=&floor || frame.time>=nextSun || frame.instant || sun.rt.texture.width!=exterior ||
            Vector3DistanceSqr(sunCentre,view.eye.pos)>144.f) {
            sun.make(exterior,exterior,true);
            sunCentre={std::round(view.eye.pos.x*.125f)*8,0,std::round(view.eye.pos.z*.125f)*8};
            sunView=shadowPass(sun,{sunCentre+sunlight*49,sunCentre,up,62,CAMERA_ORTHOGRAPHIC},300);
            nextSun=frame.time+1.6;
            sunFloor=&floor;
        }
        local.make(interior,interior,true);
        const V focus=view.eye.pos+view.forward*3.f;
        const float spacing=19.f/interior;
        const V centre{std::round(focus.x/spacing)*spacing,0,std::round(focus.z/spacing)*spacing};
        const float cutoff=view.eye.pos.z>57 ? (view.eye.pos.x<-11 ? 4.5f : view.eye.pos.x>11 ? 5.f : 6.25f) :
                           !inExecutiveOffice(view.eye.pos) ? 3.045f :
                           view.eye.pos.x>=10 ? 3.12f : view.eye.pos.x<=-10 ? 4.25f : 6.32f;
        localView=shadowPass(local,{centre+V{2.1f,18.f,-1.47f},centre,{0,0,-1},19,CAMERA_ORTHOGRAPHIC},cutoff);
    }

    void lamps(const Frame &frame,const Settings &settings,const Floor &floor,const Snapshot &state,
               const View &view,const Gallery &gallery) {
        std::array<Vector4,maxLights> positions{},power{},directions{};
        const int budget=settings.quality==2 ? maxLights : settings.quality==1 ? 12 : 8;
        int count=0;
        auto add=[&](V position,float radius,Color color,float energy,V axis=V{},float cone=0) {
            positions[count]={position.x,position.y,position.z,radius};
            directions[count]={axis.x,axis.y,axis.z,cone};
            power[count++]={color.r/255.f,color.g/255.f,color.b/255.f,energy};
        };
        if (frame.muzzle>.01f) add(frame.muzzlePoint(),3.6f,
            frame.tool==Tool::Cannon ? rgb(0x74edff) : rgb(0xffa354),frame.muzzle*2.15f);
        for (int i:floor.shortcuts) {
            const auto &entry=floor.objects[i];
            if (!entry.time || !view.sees(entry.home.pos,2,6)) continue;
            const float near=std::clamp(2.f-Vector3Distance(view.eye.pos,entry.home.pos),0.f,1.f);
            add(entry.home.point({0,-.54f,.56f}),2.3f,rgb(0x71ffda),entry.time*(.74f+near));
            break;
        }
        // Physics can change the traversal order between ticks. Keep the first five lamp IDs.
        std::array<int,5> lamps;
        lamps.fill(-1);
        for (int i:moving) {
            if (floor.level.objects[i].use!=Use::Lamp || floor.objects[i].switched) continue;
            if (!view.sees(floor.physics.object(i).pos,2.4f,11)) continue;
            for (auto &id:lamps) {
                if (id<0) { id=i; break; }
                if (i<id) std::swap(id,i);
            }
        }
        for (int i:lamps) {
            if (i<0 || count>=5) break;
            const auto pose=floor.physics.object(i);
            add(pose.point({0,.15f,.13f}),2.1f,rgb(0xff9f45),1.42f,rotate(pose.rot,{0,-.8727f,.4882f}),1);
        }
        for (int idx:gallery.lighting.lamps(view.eye.pos)) {
            if (count>=budget) break;
            auto light=floor.level.lights[idx];
            if (!floor.physics.present(light.owner) || floor.objects[light.owner].switched) continue;
            if (floor.level.objects[light.owner].use==Use::Command)
                light.pos=floor.physics.object(light.owner).point({0,0,.159f});
            if (!view.sees(light.pos,light.range,13.f)) continue;
            if (light.station>=0) {
                const auto &station=floor.level.stations[light.station];
                if (const auto *person=state.find(station.id);person && person->needsYou()) {
                    light.color=person->duty==Duty::Failed ? rgb(0xff5033) : rgb(0xff911b);
                    light.power*=1.13f+.27f*std::sin(float(frame.time)*4.2f);
                }
            }
            const float distance=Vector3Distance(view.eye.pos,light.pos);
            const float fade=std::clamp((14.f-distance)*.25f,0.f,1.f);
            if (fade>0) add(light.pos,light.range,light.color,light.power*fade,light.direction,
                           light.source==Source::Task ? 1.f : light.source==Source::Screen ? -1.f : 0.f);
        }
        material.set("lightCount",count);
        if (count) {
            rlSetUniform(material.location("bulbs[0]"),positions.data(),SHADER_UNIFORM_VEC4,count);
            rlSetUniform(material.location("energy[0]"),power.data(),SHADER_UNIFORM_VEC4,count);
            rlSetUniform(material.location("beams[0]"),directions.data(),SHADER_UNIFORM_VEC4,count);
        }
    }

    void atmosphere(const Frame &frame,const Pass &pass) {
        const auto &view=pass.view;
        const auto &r=pass.window;
        const V right=view.right*view.tanH,top=view.upAxis*view.tanV;
        sky.begin();
        sky.set("forward",view.forward+right*((2.f*r.x+r.width)/r.columns-1)+top*((2.f*r.y+r.height)/r.rows-1));
        sky.set("rightAxis",right*(float(r.width)/r.columns));
        sky.set("topAxis",top*(float(r.height)/r.rows));
        sky.set("sunDirection",sunlight);
        sky.set("clockTime",float(frame.time));
        sky.set("size",Vector2{float(r.width),float(r.height)});
        DrawRectangle(0,0,r.width,r.height,WHITE);
        EndShaderMode();
    }

    void setup(const Frame &frame,const Settings &settings,const Floor &floor,
               const Snapshot &state,const View &view,Gallery &g) {
        material.start();
        material.set("viewProjection",projection());
        material.set("eye",view.eye.pos);
        material.set("inHand",0);
        material.set("clockTime",float(frame.time));
        material.set("storey",float(floor.level.floor));
        material.set("sunDirection",sunlight);
        const bool shadow=settings.shadows && !view.throughPortal();
        material.set("shadow",int(shadow));
        material.set("quality",settings.quality);
        material.bind("lightField",g.field,9);
        rlSetUniform(material.location("fieldCoordinates"),&g.lighting.coordinates,SHADER_UNIFORM_VEC4,1);
        material.set("power",state.online ? (floor.lights ? 1.f : .36f) : .42f);
        float emergency=state.online ? frame.alarm : .25f+.18f*std::sin(float(frame.time)*3.2f);
        material.set("emergency",emergency);
        material.set("flash",frame.muzzle*.42f);
        material.bind("diffuseAtlas",surfaces[0],7);
        material.bind("bumpAtlas",surfaces[1],8);
        if (shadow) {
            material.set("sunMatrix",sunView);
            material.set("localMatrix",localView);
            material.bind("sunMap",sun.rt.depth,5);
            material.bind("localMap",local.rt.depth,6);
        }
        lamps(frame,settings,floor,state,view,g);
    }

    void showDamage(const Character &character,const RobotDamage &damage) {
        static_assert(BoneCount==11 && RobotDamage::capacity*2==120);
        std::array<Vector4,RobotDamage::capacity*2> openings;
        std::array<std::array<int,3>,BoneCount> ranges;
        int parts=0, used=0;
        for (const auto &hole:damage.openings()) {
            if (!parts || ranges[parts-1][0]!=hole.bone)
                ranges[parts++]={int(hole.bone),used,used};
            const V p=character.rest[hole.bone]+hole.point;
            openings[used++]={p.x,p.y,p.z,hole.radius()};
            openings[used++]={hole.normal.x,hole.normal.y,hole.normal.z,0};
            ranges[parts-1][2]=used;
        }
        rlSetUniform(material.location("openings[0]"),openings.data(),SHADER_UNIFORM_VEC4,used);
        rlSetUniform(material.location("partRange[0]"),ranges.data(),SHADER_UNIFORM_IVEC3,parts);
        material.set("damagedParts",parts);
    }

    std::array<const Employee *,8> paint(const vector<Draw> &list,bool transparent) {
        std::array<const Employee *,8> arcs{};
        size_t count=0;
        material.start();
        int pose=material.location("world"),light=material.location("glow"),outline=material.location("accent");
        int bones=material.location("bones[0]");
        float glow=-1,accent=-1;
        if (transparent) rlDisableDepthMask();
        const auto first=transparent ? playerGlass : playerOpaque;
        for (size_t i=0;i<list.size();++i) {
            if (i==first && scan.y>0) material.set("playerScan",scan);
            const auto &entry=list[i];
            entry.position(pose,bones);
            if (glow!=entry.glow) {
                glow=entry.glow;
                rlSetUniform(light,&glow,SHADER_UNIFORM_FLOAT,1);
            }
            if (accent!=entry.accent) {
                accent=entry.accent;
                rlSetUniform(outline,&accent,SHADER_UNIFORM_FLOAT,1);
            }
            const auto &mesh=transparent ? entry.model->glass : entry.model->solid;
            if (entry.damaged && !transparent) {
                const auto &damage=entry.damaged->damage;
                showDamage(*entry.character,damage);
                if (damage.sparking() && count<arcs.size()) arcs[count++]=entry.damaged;
            }
            mesh.draw();
            if (entry.damaged && !transparent) material.set("damagedParts",0);
        }
        if (scan.y>0 && first<list.size()) material.set("playerScan",Vector2{});
        if (transparent) rlEnableDepthMask();
        rlDisableVertexArray();
        rlDisableShader();
        return arcs;
    }

    void imprint(const Imprint &mark,Pose pose,const Person *subject=nullptr,const research::PortalSet *labels=nullptr) {
        if (mark.radius>0) return ceramicPrint(pose,mark,froment);
        if (mark.face!=Imprint::Face::Text) {
            const float x=mark.size.x*.5f,y=mark.size.y*.5f;
            rlCheckRenderBatchLimit(4);
            using Face=Imprint::Face;
            const auto texture=[&]() {
                switch (mark.face) {
                    case Face::Neon: return neon;
                    case Face::Halo: return pictures[8];
                    case Face::Notice: return pictures[std::clamp(mark.design,0,3)];
                    case Face::Poster: return pictures[9+std::clamp(mark.design,0,posterCount-1)];
                    case Face::Rug: return pictures[4];
                    case Face::Founder: return pictures[5];
                    case Face::Landscape: return pictures[6];
                    case Face::YellowKing: return pictures[7];
                    default: return froment;
                }
            }();
            if (mark.face==Face::Halo) BeginBlendMode(BLEND_ADDITIVE);
            rlSetTexture(texture.id);
            rlBegin(RL_QUADS);
            quad(pose,-x,x,-y,y,0,0,1,1,mark.color);
            rlEnd();
            if (mark.face==Face::Halo) EndBlendMode();
            return;
        }
        char buffer[48];
        string_view label=mark.text;
        if (label=="$ROOM") {
            if (labels) {
                label=labels->linked(0) ? "A  LINK  B" : labels->ends[0].placed() ? "A  SET" :
                      labels->ends[1].placed() ? "B  SET" : "PORTALS";
            } else label=subject && !subject->archived ? string_view(subject->address) : "—";
        } else if (label.starts_with('$')) {
            if (!subject) label=label=="$NAME" ? "Select an employee" : "";
            else if (label=="$NAME") label=subject->name;
            else if (label=="$SESSION") label=subject->title;
            else if (label=="$OFFICE") label=subject->address;
            else if (label=="$STATUS") label=status(subject->duty);
            else if (label=="$COST") {
                std::snprintf(buffer,sizeof(buffer),"$%.4f",subject->cost);
                label=buffer;
            } else if (label=="$TOKENS") {
                std::snprintf(buffer,sizeof(buffer),"%lld",static_cast<long long>(subject->tokens));
                label=buffer;
            }
        }
        lettering(mark.mono ? fonts.mono : fonts.bold,pose,mark.size,label,mark.color);
    }

    const Model &heldModel(const Frame &frame) const {
        return frame.tool==Tool::Baton && frame.approved ? approved : tools[int(frame.tool)];
    }

    void coffee(const Frame &frame,const Settings &settings,const View &view,Pose pose,Matrix vp,
                V surface,float wave,float inset=0) {
        if (surface.z<-.028f) return;
        fluid.start();
        fluid.set("world",transform(pose));
        fluid.set("viewProjection",vp);
        fluid.set("eye",view.eye.pos);
        fluid.set("clockTime",float(frame.time));
        fluid.set("surface",surface);
        fluid.set("wave",wave);
        fluid.set("inset",inset);
        fluid.set("brightness",settings.brightness);
        drink.solid.draw();
        rlDisableVertexArray();
        rlDisableShader();
    }

    void carried(const Frame &frame,const Model &tool,Pose pose,const Person *subject) {
        material.start();
        material.set("inHand",1);
        material.set("glow",1.f);
        material.set("accent",0.f);
        auto world=transform(frame.eye*pose);
        material.set("world",world);
        auto proj=MatrixPerspective(equipment::field*DEG2RAD,double(GetScreenWidth())/GetScreenHeight(),viewNearPlane,farPlane);
        material.set("viewProjection",MatrixMultiply(rlGetMatrixModelview(),proj));
        tool.solid.draw();
        rlDisableDepthMask();
        tool.glass.draw();
        rlDisableVertexArray();
        rlDisableShader();
        if (!tool.marks.empty()) {
            print.begin();
            print.set("viewProjection",proj);
            for (const auto &mark:tool.marks)
                imprint(mark,pose*mark.pose,subject,frame.portalMode ? &frame.gates : nullptr);
            rlSetTexture(0);
            EndShaderMode();
        }
        rlEnableDepthMask();
    }

    void weapon(const Frame &frame,const Snapshot &state,const Settings &settings,const Floor &floor,
                const View &view) {
        if (!frame.showWeapon) return;
        const Vector2 screen{float(GetScreenWidth()),float(GetScreenHeight())};
        const auto channel=[](float value) { return static_cast<unsigned char>(255*std::clamp(value,0.f,1.f)); };
        float light=(floor.lights ? .95f : .69f)*settings.brightness;
        Color tint{channel(light+frame.muzzle),channel(light*.995f+frame.muzzle*.42f),
                   channel(light*.991f+frame.muzzle*.18f),255};
        if (frame.cart) {
            const auto grip=cartHands(screen,frame.eye,frame.fov,*frame.cart);
            hands.draw(grip.left,tint);
            hands.draw(grip.right,tint);
            return;
        }
        if (frame.repair>=0) {
            const auto shock=defibrillate(screen,frame.repair);
            hands.draw(shock.hands.left,tint);
            hands.draw(shock.hands.right,tint);
            BeginMode3D(view.camera);
            carried(frame,paddles[0],shock.left,nullptr);
            carried(frame,paddles[1],shock.right,nullptr);
            EndMode3D();
            hands.draw(shock.hands.left,tint,true);
            hands.draw(shock.hands.right,tint,true);
            if (shock.flash>0) {
                const Vector2 centre=screen*.5f;
                BeginBlendMode(BLEND_ADDITIVE);
                DrawCircleGradient({centre.x,centre.y+screen.y*.13f},screen.y*.37f,
                    Fade(rgb(0xaeedff),.84f*shock.flash),BLANK);
                EndBlendMode();
            }
            return;
        }
        if (frame.wrist<.58f) {
            Pose pose=frame.weapon;
            pose.pos.y-=frame.wrist*.88f;
            const auto arms=placeHands(screen,frame.tool,pose,frame.strike,frame.strikePhoto,frame.travel);
            hands.draw(arms.left,tint);
            hands.draw(arms.right,tint);
            if (frame.tool!=Tool::Hands && !frame.thrown) {
                BeginMode3D(view.camera);
                carried(frame,heldModel(frame),pose,frame.subject.empty() ? nullptr : state.find(frame.subject));
                if (sandboxWeapon(frame.tool))
                    carried(frame,slides[int(frame.tool)-int(Tool::Shotgun)],frame.slidePose(pose),nullptr);
                if (frame.tool==Tool::Coffee) {
                    const auto proj=MatrixPerspective(equipment::field*DEG2RAD,screen.x/screen.y,viewNearPlane,farPlane);
                    coffee(frame,settings,view,frame.eye*pose*equipment::viewFrame(Tool::Coffee),
                           MatrixMultiply(rlGetMatrixModelview(),proj),frame.surface,frame.wave);
                }
                EndMode3D();
                // Down the sights, the receiver hides the thumb on the forward grip.
                if (!sandboxWeapon(frame.tool) || rotate((pose*equipment::viewFrame(frame.tool)).rot,front).x<-.17f)
                    hands.draw(arms.left,tint,true);
                hands.draw(arms.right,tint,true);
            }
        }
        if (frame.wrist>.20f) {
            const float raised=(frame.wrist-.20f)*1.25f;
            hands.watch(checkWatch(screen,raised,float(frame.time)),tint,frame.local,fonts.mono);
        }
    }

    void liftDisplay(const lift::Car &car,const Level &level,const Snapshot &state,const View &view) {
        const auto deck=lift::deckAt(view.eye.pos);
        const Pose base{lift::sill(deck)};
        if (Vector3DistanceSqr(base.pos,view.eye.pos)>36) return;
        const Pose panel=base.at({-.62f,1.85f,2.173f},ry(PI));
        const Pose header=base.at({0,2.373f,.205f});
        const bool active=deck==car.deck && car.phase!=lift::Phase::Closed;
        const bool moving=active && car.phase==lift::Phase::Moving;
        const auto &stops=state.landings;
        const int chosen=lift::index(stops,active ? car.selected : LiftStop{level.projectID,level.floor});
        const auto floorCode=[](int floor) {
            return string(floor<9 ? "F0" : "F")+std::to_string(floor+1);
        };
        const bool departing=active && car.busy();
        const auto target=departing ? car.target : lift::Deck::Staff;
        const string number=target==lift::Deck::Research ? "-1" : target==lift::Deck::Executive ? "CEO" :
            chosen<0 ? floorCode(level.floor) : floorCode(stops[chosen].stop.number);
        const string_view destination=target==lift::Deck::Research ? "Research" :
            target==lift::Deck::Executive ? "Executive office" :
            chosen<0 ? string_view("Main office") : string_view(stops[chosen].department);
        string current=deck==lift::Deck::Executive ? "CEO" :
            deck==lift::Deck::Research ? "R&D" : floorCode(level.floor);
        if (active && car.phase==lift::Phase::Loading) current="PREPARING";
        if (moving) {
            const int i=car.start+int(std::round((car.end-car.start)*car.progress()));
            current=car.end>car.start ? "↑ " : "↓ ";
            current+=i<0 ? "R&D" : i>=int(stops.size()) ? "CEO" : floorCode(stops[i].stop.number);
        }
        constexpr Color lit=rgb(0xffcd6a);
        if (view.reads(header,{1.2f,.15f},5)) lettering(fonts.bold,header,{1.18f,.109f},current,lit);
        if (view.reads(panel,{.82f,.42f},5)) {
            lettering(fonts.bold,panel.at({-.235f,.111f,0}),{.27f,.054f},"NOW",lit);
            lettering(fonts.bold,panel.at({.132f,.111f,0}),{.44f,.083f},current,lit);
            lettering(fonts.bold,panel.at({-.235f,-.076f,0}),{.26f,.112f},number,rgb(0x87fbea));
            lettering(fonts.bold,panel.at({.137f,-.076f,0}),{.465f,.083f},destination,WHITE);
        }
        const Pose window=base.at({.46f,1.35f,2.221f},ry(PI));
        if (!view.reads(window,{1,1.56f},5)) return;
        rlSetTexture(rlGetTextureIdDefault());
        rlBegin(RL_QUADS);
        const float shift=std::remainder(moving ? car.travel() : 0.f,4.f);
        for (int i=-6;i<=6;++i) {
            const float y=i*.5f-shift;
            auto stripe=[&](float x,float w,float h,Color c) {
                const float lo=std::max(-.78f,y-h),hi=std::min(.78f,y+h);
                if (lo<hi) quad(window,x-w,x+w,lo,hi,0,1,1,0,c);
            };
            stripe(0,.5f,.053f,rgb(0x273945));
            stripe(0,.5f,.036f,rgb(0x536973));
            stripe(0,.5f,.025f,rgb(0x354956));
            for (float side:{-1.f,1.f}) {
                stripe(side*.363f,.026f,.049f,rgb(0x162028));
                stripe(side*.363f,.012f,.012f,rgb(0x99a7aa));
            }
            stripe(.28f,.041f,.017f,lit);
            if (i%4==0) {
                stripe(-.06f,.268f,.083f,rgb(0x71828b));
                stripe(-.06f,.256f,.068f,rgb(0x1d343b));
                for (int j=-3;j<=3;++j) stripe(-.06f+j*.07f,.031f,.048f,rgb(0xaffff4));
            }
        }
        rlEnd();
    }

    void signage(const Frame &frame,const Settings &settings,const Floor &floor,const Snapshot &state,
                 const View &view) {
        const auto &level=floor.level;
        rlDisableDepthMask();
        rlSetTexture(rlGetTextureIdDefault());
        rlBegin(RL_QUADS);
        auto hands=[&](Pose clock) {
            if (!view.reads(clock,{.48f,.48f},28.f)) return;
            auto hand=[&](int period,float width,float length,Color color) {
                auto dial=clock.at({},clockHand(frame.local.seconds,period));
                quad(dial,-width,width,-.03f,length,0,1,1,0,color);
            };
            hand(43200,.011f,.121f,rgb(0x1a232a));
            hand(3600,.006f,.169f,rgb(0x1a232a));
            hand(60,.002f,.185f,rgb(0xbd3d21));
        };
        floor.visibility.clocks.query([&](V p,float r) { return view.sees(p,r,28); },[&](int i) {
            hands(level.clocks[i]);
        });
        if (level.clockCase>=0 && floor.physics.present(level.clockCase))
            hands(clockDial(floor.physics.object(level.clockCase)));
        rlEnd();
        liftDisplay(frame.car,level,state,view);
        for (size_t i=0;i<opaque.size();++i) for (const auto &mark:opaque[i].model->marks) {
            const auto &d=opaque[i];
            if (mark.face==Imprint::Face::Halo && !floor.lights) continue;
            auto pose=d.pose*mark.pose;
            if (i>=playerOpaque && scan.y>0 && pose.pos.y>scan.x) continue;
            if (view.reads(pose,mark.size,mark.size.y*209.f)) imprint(mark,pose);
        }
        floor.visibility.signs.query([&](V p,float r) { return view.sees(p,r,36); },[&](int i) {
            const auto &sign=level.signs[i];
            if (!view.reads(sign.pose,sign.size,std::clamp(sign.size.y*153.f,4.2f,36.f))) return;
            auto color=sign.color;
            if (!sign.person.empty()) {
                auto p=state.find(sign.person);
                if (p) color=ink(p->duty);
            }
            lettering(sign.bold ? fonts.bold : fonts.regular,sign.pose,sign.size,sign.text,color,sign.align);
        });
        for (int i:floor.shortcuts) {
            const auto &entry=floor.objects[i];
            if (entry.target.empty() || !floor.physics.present(int(i))) continue;
            const Pose doorPose=entry.home;
            if (!view.reads(doorPose,{1.27f,2.38f},16)) continue;
            auto dest=shortcutDestination(state,entry.target);
            auto plate=doorPose.at({0,1.116f,.078f});
            lettering(fonts.bold,plate.at({0,.034f,0}),{.95f,.054f},
                      dest ? string_view(dest->title) : "Office closed",rgb(0xfff4dd));
            if (!dest) continue;
            lettering(fonts.mono,plate.at({-.218f,-.036f,0}),{.494f,.043f},dest->address,rgb(0x94f8d7));
            lettering(fonts.bold,plate.at({.258f,-.036f,0}),{.41f,.043f},status(dest->duty),rgb(0xffd791));
            if (entry.time>.14f) {
                auto monitor=preview(doorPose,view.eye.pos,ink(dest->duty),float(frame.time),dest->running);
                const float k=std::clamp(doorPose.local(view.eye.pos).z,.45f,3.f);
                const float scale=k/(k+.89f);
                lettering(fonts.bold,monitor,{.57f*scale,.088f*scale},dest->title,WHITE);
            }
        }
        rlSetTexture(0);
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
        rlDisableColorBlend();
        lcd.begin();
        lcd.set("clockTime",float(frame.time));
        lcd.set("gridEnabled",int(settings.lcd));
        lcd.set("renderScale",settings.resolution*.01f);
        lcd.set("aberration",settings.aberration.amount());
        const double t=frame.time;
        const float amplitude=settings.vibration.amount();
        lcd.set("vibration",Vector2{amplitude*float(.31*std::cos(34*t)+.13*std::sin(53*t)),
                                    amplitude*float(.18*std::cos(43*t))});
        lcd.set("lost",state.online ? 0.f : 1.f);
        if (!view.throughPortal()) painted.fill(-1);
        for (int n=0;n<slots.visible;++n) {
            const int i=slots.order[n];
            if (!monitors[i].valid) continue;
            const auto &panel=level.screens[slots.panels[i]];
            if (passes.size()>1 && !view.reads(panel.pose,panel.size,26)) continue;
            if (panel.content==Display::Command && !view.throughPortal()) painted[panel.slot]=monitors[i].assignment;
            auto tex=monitors[i].target.rt.texture;
            rlSetTexture(tex.id);
            rlBegin(RL_QUADS);
            quad(panel.pose,-panel.size.x*.5f,panel.size.x*.5f,-panel.size.y*.5f,panel.size.y*.5f,0,1,1,0,WHITE);
            rlEnd();
        }
        rlSetTexture(0);
        EndShaderMode();
        rlEnableColorBlend();
    }

    void scanRings(const Frame &frame,const View &view) const {
        V centre=frame.actor(view)->poses[avatar::Torso].pos;
        centre.y=scan.x;
        const V side=view.right;
        const auto vertex=[&](V p,Color c) {
            rlColor4ub(c.r,c.g,c.b,static_cast<unsigned char>(c.a*scan.y));
            rlVertex3f(p.x,p.y,p.z);
        };
        rlDisableDepthMask();
        rlDisableBackfaceCulling();
        rlBegin(RL_QUADS);
        for (int i=0;i<96;++i) {
            const float angle=i*PI/48+frame.teleport.phase*1.7f;
            const V a{std::cos(angle),0,std::sin(angle)};
            const V b{std::cos(angle+PI/48),0,std::sin(angle+PI/48)};
            const auto band=[&](float inner,float outer,Color from,Color to) {
                vertex(centre+a*inner,from);
                vertex(centre+b*inner,from);
                vertex(centre+b*outer,to);
                vertex(centre+a*outer,to);
            };
            band(.28f,.52f,rgb(0x356cff,0),rgb(0x12dfff,140));
            band(.52f,.54f,rgb(0x89ffff),rgb(0xedffff));
            band(.54f,.64f,rgb(0x24bdff,128),rgb(0x604aff,0));
            if (i%12<8) band(.67f,.683f,rgb(0x807aff),rgb(0x58eaff));
            const float seed=float((i*37)%97)/97;
            const V point=centre+a*(.36f+seed*.29f)+up*(float((i*61)%97)/97*.58f);
            const V tail=point+up*(.018f+.12f*seed);
            vertex(point-side*.006f,rgb(0x9fffff));
            vertex(point+side*.006f,rgb(0x9fffff));
            vertex(tail+side*.003f,rgb(0x516aff,0));
            vertex(tail-side*.003f,rgb(0x516aff,0));
        }
        rlEnd();
        rlDrawRenderBatchActive();
        rlEnableBackfaceCulling();
        rlEnableDepthMask();
    }

    void finish(const Frame &frame,const Settings &settings,const View &view) {
        constexpr Vector2 clip{1.f/viewNearPlane,1.f/farPlane};
        if (settings.occlusion) {
            const int w=(width+1)/2,h=(height+1)/2;
            ambient.make(w,h);
            ambient.begin();
            occlusion.begin();
            occlusion.set("clip",clip);
            occlusion.set("slopes",Vector2{view.tanH,view.tanV});
            occlusion.set("taps",settings.quality==2 ? 20 : settings.quality==1 ? 12 : 8);
            occlusion.sample("depthImage",scene.rt.depth);
            scene.show(w,h);
            EndShaderMode();
            EndTextureMode();
        }
        if (settings.effects) {
            int w=std::max(1,width/4),h=std::max(1,height/4);
            bloom.make(w,h); blur.make(w,h);
            for (int pass=0;pass<2;++pass) {
                (pass==0 ? blur : bloom).begin();
                glare.begin();
                glare.set("axis",pass==0 ? Vector2{1.f/w,0} : Vector2{0,1.f/h});
                glare.set("extractLight",pass==0 ? 1 : 0);
                (pass==0 ? scene : blur).show(w,h);
                EndShaderMode();
                EndTextureMode();
            }
        }
        lens.begin();
        lens.set("texel",Vector2{1.f/width,1.f/height});
        lens.set("effects",int(settings.effects));
        lens.set("ao",int(settings.occlusion));
        lens.set("flight",frame.teleport.flight());
        lens.set("gain",settings.brightness);
        if (settings.occlusion) {
            lens.set("clip",clip);
            lens.sample("depthImage",scene.rt.depth);
            lens.sample("ambient",ambient.rt.texture);
        }
        if (settings.effects) lens.sample("halo",bloom.rt.texture);
        scene.show(GetScreenWidth(),GetScreenHeight());
        EndShaderMode();
    }

    void planViews(const Frame &frame,const Floor &floor,const Settings &settings) {
        passes.clear();
        passes.push_back({{frame.eye,frame.fov,float(width)/height},&scene,{width,height}});
        if (!frame.gates.active()) return;
        // Breadth first: each visible entrance gets a view before any recursive views.
        for (size_t i=0;i<passes.size();++i) {
            auto &parent=passes[i];
            if (parent.level==portalDepth) break;
            const int limit=parent.level ? 960 : settings.quality==2 ? 2560 : settings.quality==1 ? 1920 : 1280;
            const float scale=std::min(1.f,float(limit)/std::max(width,height));
            const int w=std::max(1,int(width*scale)),h=std::max(1,int(height*scale));
            for (int side=0;side<research::PortalSet::count;++side) {
                if (!frame.gates.linked(side)) continue;
                if (passes.size()>destinations.size()) return;
                const auto link=frame.gates.link(side);
                const auto opening=research::aperture(parent.view,link.entry,floor.level,floor.visibility);
                if (!opening) continue;
                auto &target=destinations[passes.size()-1];
                const research::PortalWindow crop{opening->ndc,w,h,target.rt.texture};
                target.make(crop.width,crop.height,true);
                parent.images[side]={target.rt.texture,crop};
                passes.push_back({opening->destination(parent.view,link),&target,crop,parent.level+1});
            }
        }
    }

    void openings(const Frame &frame,const Pass &pass) {
        const auto &view=pass.view;
        const auto &gates=frame.gates;
        for (int side=0;side<research::PortalSet::count;++side) {
            const auto &gate=gates.ends[side];
            if (!gate.placed()) continue;
            const auto &image=pass.images[side];
            const Color ink=research::portalColour(side);
            portals.draw(pass.window,view,gate,ink,float(frame.time),image.texture.id ? &image : nullptr);
            if (side>=2) continue;
            const Pose plate=gate.pose.at({.17f-gate.halfWidth,gate.halfHeight+.066f,.007f});
            if (!view.reads(plate,{.28f,.22f},32)) continue;
            rlSetTexture(rlGetTextureIdDefault());
            rlBegin(RL_QUADS);
            quad(plate,-.14f,.14f,-.11f,.11f,0,0,1,1,rgb(0x161b1f));
            quad(plate.at({0,0,.002f}),-.12f,.12f,-.09f,.09f,0,0,1,1,ink);
            rlEnd();
            lettering(fonts.bold,plate.at({0,0,.006f}),{.19f,.15f},side ? "B" : "A",rgb(0x101419));
            rlSetTexture(0);
        }
        const auto &aim=frame.preview;
        if (!frame.portalMode || view.throughPortal() || !aim.opening.placed()) return;
        const Color ink=aim.allowed==3 ? rgb(0x8cfcbd) : aim.allowed ? research::portalColour(aim.fits(0) ? 0 : 1)
                                                                  : rgb(0xff8167);
        portals.draw(pass.window,view,aim.opening,ink,float(frame.time),nullptr,true);
    }

    void world(const Frame &frame,const Settings &settings,const Floor &floor,const Snapshot &state,
               const Effects &effects,const Pass &pass) {
        const auto &view=pass.view;
        const auto &actor=frame.actor(view);
        auto &gallery=*worlds.at(&floor);
        const bool shadows=settings.shadows && !view.throughPortal();
        gather(frame,floor,view,gallery,shadows);
        if (shadows) lighting(frame,settings,floor,view);
        else if (!settings.shadows) sunFloor=nullptr;

        pass.target->begin();
        if (view.throughPortal()) pass.window.restrictDrawing();
        ClearBackground(rgb(0xb8cdda));
        atmosphere(frame,pass);
        BeginMode3D(view.camera);
        if (view.throughPortal()) rlSetMatrixProjection(pass.window.projection(view));
        setup(frame,settings,floor,state,view,gallery);
        const auto arcs=paint(opaque,false);
        for (const auto &mug:mugs)
            coffee(frame,settings,view,mug.pose,projection(),mug.surface,0,(ceramic::held.radius-ceramic::desk.radius)*.001f);
        if (actor && frame.tool==Tool::Coffee && (scan.y==0 || actor->poses[actor->right].pos.y+.09f<scan.x))
            coffee(frame,settings,view,actor->tool*equipment::viewFrame(Tool::Coffee),projection(),frame.surface,frame.wave);
        openings(frame,pass);
        signage(frame,settings,floor,state,view);
        effects.project(view,pass.target->rt,decals.shader);
        paint(glass,true);
        if (scan.y>0) scanRings(frame,view);
        for (const auto &drop:frame.drops) {
            const V at=drop.centre({frame.eye,frame.fov});
            const V normal=Vector3Normalize(view.eye.pos-at);
            const V motion=drop.velocity-normal*Vector3DotProduct(drop.velocity,normal);
            const float speed=Vector3Length(motion);
            const V along=speed>.001f ? motion/speed : view.upAxis;
            const V across=Vector3CrossProduct(normal,along);
            const float r=drop.radius;
            // At release the tapered tail still touches the lip.
            const V tail=along*(r*std::min(1.6f,speed*.65f));
            const V centre=drop.launch ? at+along*r+tail : at;
            const V light=rotate(view.eye.rot,{-.36f,.42f,0});
            const auto emit=[](V p,Color c) {
                rlColor4ub(c.r,c.g,c.b,c.a);
                rlVertex3f(p.x,p.y,p.z);
            };
            const auto edge=[&](float a) {
                const float t=std::cos(a);
                return centre+(along*t+across*std::sin(a))*r+tail*std::min(0.f,t);
            };
            rlBegin(RL_TRIANGLES);
            for (int i=0;i<12;++i) {
                const V a=edge(i*PI/6),b=edge((i+1)*PI/6);
                emit(centre+light*r,rgb(0xbf6727,245));
                emit(a,rgb(0x421908,211));
                emit(b,rgb(0x421908,211));
                const V glint=centre+light*r+normal*(r*.04f);
                emit(glint,rgb(0xffedc9,245));
                emit(glint+(a-centre)*.26f,rgb(0xffcb89,80));
                emit(glint+(b-centre)*.26f,rgb(0xffcb89,80));
            }
            rlEnd();
        }
        for (const Employee *employee:arcs) {
            if (!employee) break;
            for (const auto &hole:employee->damage.openings())
                effects.discharge(view.eye,hole,employee->bones[hole.bone]);
        }
        const auto &bench=frame.bench;
        research::drawExperiments(view.eye,float(frame.time),bench.gravity,bench.pull,
                                  bench.progress,bench.size,settings.effects);
        drawMissiles(frame.missiles,view.eye,float(frame.time),settings.effects);
        effects.draw(view.eye,float(frame.time),settings.effects);
        if (settings.effects && frame.tool!=Tool::Cannon && frame.muzzle>.01f && (frame.avatar || frame.showWeapon)) {
            const V tip=toolTip(frame.tool);
            const V axis=rotate(equipment::viewFrame(frame.tool).rot,front);
            const V barrel=frame.heldPoint(tip);
            effects.flash(view.eye,barrel,frame.heldPoint(tip+axis*.1f)-barrel,frame.muzzle);
        }
        drawPressure(frame);
        rlDrawRenderBatchActive();
        EndMode3D();
        if (view.throughPortal()) rlDisableScissorTest();
        EndTextureMode();
    }

    void render(const Frame &frame,const Settings &settings,const Floor &floor,const Snapshot &state,const Effects &effects) {
        width=std::max(1,(GetScreenWidth()*settings.resolution+50)/100);
        height=std::max(1,(GetScreenHeight()*settings.resolution+50)/100);
        scene.make(width,height,true);
        planViews(frame,floor,settings);
        displays(frame,floor,state);
        // Draw children before parents. No pass can read its own attachment.
        for (size_t i=passes.size();i>0;--i) world(frame,settings,floor,state,effects,passes[i-1]);
        const auto &view=passes.front().view;
        finish(frame,settings,view);
        weapon(frame,state,settings,floor,view);
    }
};

Renderer::Renderer(const Signs &signs,Resources &resources) : impl(std::make_unique<Impl>(signs,resources)) {}
Renderer::~Renderer()=default;
const Type &Renderer::type() const { return impl->fonts; }
int Renderer::painted(const Floor &floor,int slot) const {
    return slot>=0 && slot<CommandWall::size && impl->screenFloor==&floor ? impl->painted[slot] : -1;
}
void Renderer::upload(Prepared &scene) {
    if (impl->screenFloor==scene.floor.get()) impl->screenFloor=nullptr;
    if (impl->sunFloor==scene.floor.get()) impl->sunFloor=nullptr;
    impl->worlds.insert_or_assign(scene.floor.get(),std::make_unique<Gallery>(scene));
}
void Renderer::forget(const Floor &floor) {
    if (impl->screenFloor==&floor) impl->screenFloor=nullptr;
    if (impl->sunFloor==&floor) impl->sunFloor=nullptr;
    impl->worlds.erase(&floor);
    if (impl->worlds.empty())
        for (auto &monitor:impl->monitors) monitor.target.reset();
}
void Renderer::draw(const Frame &frame,const Settings &settings,const Floor &floor,
                    const Snapshot &state,const Effects &effects) {
    impl->render(frame,settings,floor,state,effects);
}

} // namespace office
