#include "effects.hpp"
#include "coffee.hpp"
#include "audio.hpp"
#include "renderer.hpp"
#include "shot.hpp"
#include "decals.hpp"
#include "visibility.hpp"
#include "building.hpp"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <rlgl.h>

using namespace office;

namespace {

void check(bool condition, const char *description) {
    if (condition) return;
    std::cerr << description << '\n';
    std::exit(EXIT_FAILURE);
}

constexpr V wallNormal{0,0,1};
constexpr V point{0,1,-2};
constexpr Beam beam{{-.4f,1,-2},{.4f,1,-2},WHITE,.01f};

void lifecycle() {
    Effects effects;
    check(effects.count() == 0,"New effects contain live entries.");
    constexpr std::array kinds{
        Effect::Impact,Effect::Spark,Effect::Dust,Effect::Glass,Effect::Smoke,Effect::Steam,
        Effect::Splash,Effect::Paper,Effect::GripContact,Effect::PushContact,Effect::DoorFit,
        Effect::Shot,Effect::Casing,
        Effect::Arrival,Effect::Coffee,Effect::Confetti,Effect::Alarm,Effect::Firefly
    };
    for (Effect kind : kinds) {
        effects.emit(kind,point,wallNormal);
        check(effects.count() > 0,"An effect creates no entries.");
        effects.draw({},0);
        effects.update(4);
        check(effects.count() == 0,"A transient effect outlives its expected duration.");
    }

    effects.trace(beam,.125f);
    effects.update(.0625f);
    check(effects.count() == 1,"A trace expired before its lifetime.");
    effects.update(.0625f);
    check(effects.count() == 0,"A trace survived its lifetime.");

    V attachment = beam.to;
    for (int i = 0; i < 120; ++i) {
        attachment.x += .02f;
        effects.cable(beam.from,attachment);
        effects.update(.015625f);
    }
    effects.update(1);
    check(effects.count() == 1,"The held cable did not stay live as one entry.");
    effects.clearCable();
    check(effects.count() == 0,"The cable remained after release.");
    effects.cable(beam.from,beam.to);
    effects.reset();
    check(effects.count() == 0,"Reset retained the cable.");

    effects.emit(Effect::GripContact,point);
    effects.emit(Effect::PushContact,point);
    effects.emit(Effect::DoorFit,point,wallNormal);
    check(effects.count() <= 6,"Mechanical feedback used too many entries.");
    effects.update(.5f);
    check(effects.count() == 0,"Mechanical feedback did not settle.");
}

void capacity() {
    Floor floor;
    Effects effects;
    const auto flood = [&] {
        for (int i = 0; i < 2000; ++i) {
            effects.impact({HitKind::Wall,-1,Chest,point+V{float(i)*.01f,0,0},wallNormal},floor);
            effects.trace(beam,.5f);
        }
    };
    flood();
    const size_t saturated = effects.count();
    check(saturated == 640+96+32,"The effect pools did not reach their limits.");
    flood();
    check(effects.count() == saturated,"Live entries grew beyond the pool limits.");
    effects.update(4);
    check(effects.count() == 96,"The mark pool did not retain its bounded set.");
    effects.reset();
    check(effects.count() == 0,"Reset retained entries.");
    flood();
    check(effects.count() == saturated,"Reset did not permit full pool reuse.");
    effects.update(60);
    check(effects.count() == 0,"Saturated pools did not expire.");

    const auto smokeCounts = [&] {
        std::array<size_t,24> counts{};
        effects.emit(Effect::Smoke,point);
        for (size_t &count : counts) {
            count = effects.count();
            effects.update(.125f);
        }
        return counts;
    };
    effects.reset();
    const auto before = smokeCounts();
    effects.reset();
    check(smokeCounts() == before,"Reset did not restore the deterministic sequence.");
}

void invalidInputs() {
    Effects effects;
    constexpr float nan = std::numeric_limits<float>::quiet_NaN();
    constexpr float inf = std::numeric_limits<float>::infinity();
    effects.emit(Effect::Dust,{nan,0,0});
    effects.emit(Effect::Dust,{0,inf,0});
    for (float scale : {nan,inf,0.0f,-1.0f}) effects.emit(Effect::Dust,point,up,scale);
    effects.emit(Effect::Dust,point,up,1,BLANK);
    effects.emit(static_cast<Effect>(99),point);
    for (float lifetime : {nan,inf,0.0f,-1.0f}) effects.trace(beam,lifetime);
    for (float width : {nan,inf,0.0f,-1.0f}) effects.trace({beam.from,beam.to,WHITE,width},1);
    effects.trace({beam.from,{nan,0,0},WHITE,.01f},1);
    effects.trace({beam.from,beam.from,WHITE,.01f},1);
    effects.trace({beam.from,beam.to,BLANK,.01f},1);
    effects.cable(beam.from,{nan,0,0});
    effects.cable({0,inf,0},beam.to);
    effects.cable(beam.from,beam.from);
    check(effects.count() == 0,"Invalid input created live entries.");

    effects.cable(beam.from,beam.to);
    effects.cable(beam.from,{nan,0,0});
    check(effects.count() == 0,"An invalid cable update retained a stale cable.");
    effects.trace(beam,.125f);
    effects.emit(Effect::Casing,point,{nan,0,0});
    effects.emit(Effect::Casing,point,{});
    check(effects.count() == 3,"Invalid normals must fall back to up.");
    for (float dt : {nan,inf,0.0f,-1.0f}) effects.update(dt);
    check(effects.count() == 3,"Invalid time changed live entries.");
    effects.update(std::numeric_limits<float>::max());
    check(effects.count() == 0,"A large finite time did not expire the effects.");
}

void trajectories() {
    const Pose eye{{0,1.4f,0}};
    const V tip=eye.point({.3f,-.2f,-.54f});
    Physics physics;
    Level level;
    level.solids.push_back({{{0,1,-4}},{8,2,.1f}});
    physics.reset(level);
    const auto sight=physics.pick({eye.pos,front},70.f);
    const auto first=shotPath(physics,eye,tip,sight);
    check(first.clear && first.contact.kind==HitKind::Wall && Vector3Distance(sight.point,first.end)<.001f,
          "The barrel missed the sight line on an open shot.");
    Entity shield;
    shield.bounds={{{.251f,1.24f,-1.1f}},{.184f,.38f,.06f}};
    const int index=physics.addObject(shield);
    check(physics.pick({eye.pos,front},70.f).kind==HitKind::Wall,"The side obstacle covered the crosshair.");
    const auto stopped=shotPath(physics,eye,tip,sight);
    check(stopped.clear && stopped.contact.kind==HitKind::Object && stopped.contact.index==index &&
          stopped.end.z>-1.13f && stopped.contact.normal.z>.99f,"A shot passed through the side obstacle.");
    physics.moveObject(index,{{.15f,1.3f,-.27f}});
    const auto blocked=shotPath(physics,eye,tip,sight);
    check(!blocked.clear && blocked.contact.index==index && blocked.contact.kind==HitKind::Object,
          "A buried muzzle fired past a close obstacle.");
    physics.moveObject(index,{{0,1.4f,-.23f}});
    const auto close=shotPath(physics,eye,tip,physics.pick({eye.pos,front},70));
    check(!close.clear && Vector3Distance(close.origin,close.end)<.001f,"A close hit made a backwards streak.");
    const Hit target{HitKind::Person,2,Chest};
    ShotPath deflected{{},{},{HitKind::Person,3,Head},true};
    check(!deflected.selected(target),"A local obstruction inherited the interruption.");
    deflected.contact.index=2;
    check(deflected.selected(target) && !deflected.selected(sight),"Selection lost its target.");

    Frame frame;
    frame.eye={{3,1,7},compose(ry(.82f),rx(-.34f))};
    frame.weapon={{.04f,-.03f,0},rx(.08f)};
    const auto point=toolTip(Tool::Pistol);
    const auto local=frame.weapon.point(point);
    for (float fov:{42.f,65.f,94.f,118.f}) {
        frame.fov=fov;
        const V v=frame.eye.local(frame.heldPoint(point));
        const float carry=std::tan(equipment::field*.5f*DEG2RAD);
        const float scene=std::tan(fov*.5f*DEG2RAD);
        check(std::abs(v.z-local.z)<1e-5f && std::abs(v.x/scene-local.x/carry)<1e-5f &&
              std::abs(v.y/scene-local.y/carry)<1e-5f,"Zoom moved the flash off the barrel.");
    }
    frame.avatar.emplace();
    frame.avatar->tool={{.27f,1.43f,.38f},ry(.36f)};
    check(Vector3Distance(frame.heldPoint(point),frame.avatar->tool.point(point))<1e-5f,
          "A chase shot originated from the camera.");
}

void casings() {
    Level level;
    level.wall({},{0,-.05f,0},{9,.1f,9},GRAY);
    level.wall({},{0,.71f,0},{9,.08f,9},GRAY);
    Physics physics;
    physics.reset(level);
    Effects effects;
    effects.emit(Effect::Casing,{0,1.42f,0},{.9f,.4f,0});
    int impacts=0;
    for (int i=0; i<200; ++i) {
        if (auto contact=effects.update(1.f/120,&physics)) {
            ++impacts;
            check(std::abs(contact->y-.75f)<.002f,"The case rang under the desk.");
        }
    }
    check(impacts==1 && effects.count()==0,"A case must ring once at the first contact.");
}

void impacts() {
    Floor floor;
    Effects effects;
    Entity chair;
    chair.use=Use::Seat;
    chair.mass=12;
    chair.bounds={{point},{.4f,.55f,.34f}};
    const auto index=floor.level.add(chair);
    check(index==floor.physics.addObject(chair),"The fixture lost its object index.");
    effects.impact({},floor);
    effects.impact({HitKind::Person,0,Head,point,up},floor);
    effects.collision(chair,point,up,1.f);
    check(!effects.count(),"A miss, employee or resting chair left an impact.");
    effects.collision(chair,point,up,9.f);
    check(effects.count()>3 && effects.count()<=8,"The hard contact lost its bounded spark burst.");
    effects.update(2);
    check(!effects.count(),"A collision left a bullet hole.");
    effects.impact({HitKind::Object,index,Chest,point+wallNormal*.17f,wallNormal},floor);
    effects.update(2);
    floor.physics.moveObject(index,{{.5f,.5f,-3},ry(1.37f)});
    effects.follow(floor);
    check(effects.count()==1,"A moving chair lost its dent.");
    floor.physics.removeObject(index);
    effects.follow(floor);
    check(!effects.count(),"A dent remained in the air.");
}

void surfaces() {
    Floor floor;
    Effects effects;
    Entity desk;
    desk.bounds = {{point},{1,.1f,1}};
    const int index = floor.physics.addObject(desk);
    floor.staff.resize(1);
    constexpr V right{1,0,0};
    const Hit top{HitKind::Object,index,Chest,point+up*.05f,up};
    const Hit arm{HitKind::Person,0,LForearm,point,wallNormal};
    const Hit wall{HitKind::Wall,-1,Chest,point,wallNormal};
    effects.stamp(top,floor,true,right);
    effects.stain(top,floor,.08f);
    effects.stamp(arm,floor,false,right);
    effects.stamp(wall,floor,true,right);
    floor.physics.moveObject(index,{{1,2,3},ry(1)});
    floor.staff[0].bones[LForearm] = {{2,1,-1},rx(.9f)};
    effects.follow(floor);
    check(effects.count() == 4,"Moving a surface lost a mark.");
    floor.physics.removeObject(index);
    effects.follow(floor);
    check(effects.count() == 2,"Removing a prop left ink or coffee behind.");
    floor.staff.clear();
    effects.follow(floor);
    effects.stamp(arm,floor,true,right);
    effects.stain(top,floor,.08f);
    effects.stamp({},floor,false,right);
    effects.stain(wall,floor,0);
    effects.stain(wall,floor,std::numeric_limits<float>::quiet_NaN());
    check(effects.count() == 1,"An invalid target or size retained a mark.");
    for (int i = 0; i < 256; ++i) {
        effects.stamp(wall,floor,i%2,right);
        effects.stain(wall,floor,.06f);
    }
    effects.update(14);
    check(effects.count() == 32+64,"Ink and coffee must have separate bounded pools.");
    effects.update(8);
    check(effects.count() > 32 && effects.count() < 96,"The stains all dried at the same time.");
    effects.update(8);
    check(effects.count() == 32,"Only permanent impressions must survive drying.");
    effects.stain(wall,floor,.06f);
    effects.reset();
    check(effects.count() == 0,"Changing floors retained ink or coffee.");
}

void graphics() {
    constexpr int width = 320, height = 220;
    const Pose eye{{0,1,0}};
    const View sceneView{eye,65,float(width)/height};
    auto effects = std::make_unique<Effects>();
    effects->emit(Effect::DoorFit,{-.64f,1,-2},wallNormal,1.35f);
    effects->emit(Effect::DoorFit,{.64f,1,-2},wallNormal,1.35f);
    effects->cable({-.44f,.60f,-1.15f},{.44f,.60f,-1.15f});
    effects->update(.12f);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(width*2,height*2,"Effects graphics test");
    check(IsWindowReady(),"The headless window did not open.");
    {
        Shader shader = LoadShaderFromMemory(glsl::decalVertex,glsl::decalFragment);
        check(shader.id && shader.id != rlGetShaderIdDefault(),"The projection shader failed.");
        RenderTexture scene{};
        scene.id = rlLoadFramebuffer();
        constexpr int format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
        scene.texture = {rlLoadTexture(nullptr,width,height,format,1),width,height,1,format};
        scene.depth = {rlLoadTextureDepth(width,height,false),width,height,1,19};
        rlFramebufferAttach(scene.id,scene.texture.id,RL_ATTACHMENT_COLOR_CHANNEL0,RL_ATTACHMENT_TEXTURE2D,0);
        rlFramebufferAttach(scene.id,scene.depth.id,RL_ATTACHMENT_DEPTH,RL_ATTACHMENT_TEXTURE2D,0);
        check(rlFramebufferComplete(scene.id),"The depth test target is incomplete.");
        rlDisableFramebuffer();
        Effects liveWindow;
        Floor floor;
        floor.staff.resize(1);
        floor.staff[0].bones[Chest] = {point};
        liveWindow.stamp({HitKind::Person,0,Chest,point,wallNormal},floor,false,{1,0,0});
        floor.staff[0].bones[Chest] = {{-.38f,1.52f,-1.4f},rz(.4f)};
        liveWindow.follow(floor);
        liveWindow.stamp({HitKind::Wall,-1,Chest,{.38f,1.52f,-1.4f},wallNormal},floor,true,{1,0,0});
        liveWindow.stamp({HitKind::Wall,-1,Chest,{0,1.52f,-1.4f},wallNormal},floor,true,{1,0,0});
        Entity prop;
        prop.bounds = {{point},{.4f,.24f,.1f}};
        const int index = floor.physics.addObject(prop);
        liveWindow.stain({HitKind::Object,index,Chest,point+wallNormal*.05f,wallNormal},floor,.12f);
        floor.physics.moveObject(index,{{0,1.21f,-1.45f}});
        liveWindow.follow(floor);
        liveWindow.update(.32f);
        BeginDrawing();
        BeginTextureMode(scene);
        ClearBackground(BLACK);
        BeginMode3D(sceneView.camera);
        // The chest recedes, the wall protrudes, and the centre stamp spans air and an occluder.
        DrawCube({-.38f,1.52f,-1.45f},.39f,.32f,.04f,GRAY);
        DrawCube({.38f,1.52f,-1.3755f},.39f,.32f,.04f,GRAY);
        DrawCube({0,1.37f,-1},.08f,.18f,.04f,GRAY);
        DrawCube({0,1.21f,-1.45f},.4f,.24f,.12f,GRAY);
        DrawCube({.57f,1,-1.75f},.84f,1.16f,.12f,rgb(0x414141));
        const auto view = MatrixToFloatV(rlGetMatrixModelview());
        const auto projection = MatrixToFloatV(rlGetMatrixProjection());
        liveWindow.project(sceneView,scene,shader);
        effects->draw(eye,.12f);
        liveWindow.draw(eye,.32f,false);
        check(std::equal(std::begin(view.v),std::end(view.v),MatrixToFloatV(rlGetMatrixModelview()).v) &&
              std::equal(std::begin(projection.v),std::end(projection.v),MatrixToFloatV(rlGetMatrixProjection()).v),
              "Drawing effects changed the camera matrices.");
        EndMode3D();
        EndTextureMode();
        EndDrawing();
        ::Image image = LoadImageFromTexture(scene.texture);
        ImageFlipVertical(&image);
        // Measure the opaque coffee colour after projection at standing eye height.
        floor.level.solids.push_back({{{0,-.1f,0}},{30,.2f,30}});
        floor.physics.reset(floor.level);
        const View lookingDown{{{0,1.62f,1},rx(-1.05f)},65,float(width)/height};
        Audio audio(false);
        for (bool desk:{false,true}) {
            Coffee cup;
            Effects stains;
            const Pose mug{{0,1,0}};
            if (desk) {
                Entity vessel;
                vessel.use=Use::Coffee;
                vessel.mass=.34f;
                vessel.bounds={mug,{.124f,.104f,.092f}};
                const int index=floor.level.add(vessel);
                floor.objects.emplace_back();
                check(floor.physics.addObject(vessel)==index,"Mug has the wrong index.");
                cup.pour(floor,index,audio,4);
            } else {
                cup.jolt(1);
                cup.move(mug,0,0,false,1.f/60,audio);
            }
            for (int i=0;i<120;++i) cup.step(floor,stains,audio,1.f/120);
            const auto footprint=[&](float surface) {
                BeginDrawing();
                BeginTextureMode(scene);
                ClearBackground(BLACK);
                BeginMode3D(lookingDown.camera);
                DrawCube({0,surface-.1f,0},10,.2f,10,GRAY);
                stains.project(lookingDown,scene,shader);
                EndMode3D();
                EndTextureMode();
                EndDrawing();
                ::Image wet=LoadImageFromTexture(scene.texture);
                int pixels=0;
                for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
                    const Color c=GetImageColor(wet,x,y);
                    if (c.r>c.g+35) ++pixels;
                }
                UnloadImage(wet);
                return pixels;
            };
            const int pixels=footprint(0);
            std::cout << (desk ? "Desk" : "Held") << " spill: " << pixels << " wet pixels\n";
            check(pixels>(desk ? 550 : 70),"The spill disappeared at standing height.");
            check(footprint(.03f)==0,"Coffee crossed onto a raised object.");
            stains.update(14);
            check(footprint(0)<pixels,"The wet area did not shrink while drying.");
        }
        UnloadRenderTexture(scene);
        UnloadShader(shader);
        int coffee = 0;
        int labelLeft = 0, labelRight = 0, steel = 0, redInk = 0, greenInk = 0;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const Color color = GetImageColor(image,x,y);
                if (y >= 33 && y < 58 && x >= 141 && x < 179)
                    check(color.r == color.g && color.g == color.b,"Ink crossed a gap or an occluder.");
                if (y >= 70 && y < 95 && x >= 145 && x < 175 && color.r > color.g+35) ++coffee;
                if (y > 90 && color.r > 155 && color.g > 150 && color.b > 130) {
                    if (x < width/2) ++labelLeft;
                    else ++labelRight;
                }
                if (y > 164 && color.r > 80 && color.r < 155 &&
                    std::abs(int(color.r)-int(color.b)) < 18) ++steel;
                if (y < 75 && x < 140 && color.r > 140 && color.g < 95 && color.b < 80) ++redInk;
                if (y < 75 && x > 180 && color.r < 65 && color.g > 80 && color.b < 105) ++greenInk;
            }
        }
        UnloadImage(image);
        check(labelLeft > 8,"The unobstructed label did not draw.");
        check(labelRight < labelLeft/4,"The label drew through the wall.");
        check(steel > 8,"The cable did not draw.");
        check(redInk > 8,"The red stamp did not follow the chest.");
        check(greenInk > 8,"The green stamp disappeared with effects off.");
        check(coffee > 8,"The coffee stain did not follow the prop.");
    }
    effects.reset();
    CloseWindow();
}

} // namespace

int main(int argc, char **argv) {
    lifecycle();
    capacity();
    invalidInputs();
    trajectories();
    casings();
    impacts();
    surfaces();
    if (argc == 2 && string_view(argv[1]) == "--graphics") graphics();
    std::cout << "Effects checks passed.\n";
}
