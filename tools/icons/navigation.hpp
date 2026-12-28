#pragma once
#include "../previews.hpp"
#include "../../native/icons.hpp"

namespace office::navigation {
namespace detail {

using F = Finish;
constexpr auto steel=rgb(0xd0dfed), charcoal=rgb(0x232531), brass=rgb(0xffbe35);

inline void button(Parts &p,V centre,float radius,float depth,Color color,F finish=F::Chrome) {
    p.cylinder(centre,radius,depth,color,finish,rx(PI/2),40);
}

inline void quad(Surface &mesh,V a,V b,V c,V d,Color color) {
    const auto n=Vector3Normalize(Vector3CrossProduct(b-a,c-a));
    auto index=mesh.vertices.size();
    for (V v:{a,b,c,d}) mesh.vertices.push_back({v,n,color});
    for (int i:{0,1,2,0,2,3}) mesh.indices.push_back(static_cast<unsigned short>(index+i));
}

inline Parts dispatch() {
    Parts p;
    // Keep the roads continuous across the alternating mountain and valley folds.
    for (int i=0;i<4;i++) {
        const float slope=i%2 ? .34f : -.34f;
        Pose page{{(i-1.5f)*.60f,0,0},rz(slope)};
        auto strip=[&](float x,float z,float w,float d,float h,Color c) {
            p.box(page.point({x,h,z}),{w,.009f,d},c,F::Paper,0,page.rot);
        };
        p.box(page.pos,{.64f,.052f,1.92f},rgb(0xc69b60),F::Paper,.014f,page.rot);
        strip(0,0,.64f,1.92f,.028f,rgb(0xfff4cd));
        for (int j=0;j<5;j++) for (int k:{-1,1}) {
            const bool park=(i*7+j*3+k)%5==0;
            strip(k*.143f,j*.34f-.68f,.222f,.263f,.037f,rgb(park?0x96c864:0xe9ca96));
        }
        strip(-.11f,0,.105f,1.82f,.043f,rgb(0xf6953d));
        strip(-.11f,0,.052f,1.82f,.046f,rgb(0xffdf74));
        auto &river=p.surfaces.emplace_back();
        river.finish=F::Paper;
        auto channel=[&](float z,float h,float width,Color c) {
            float bend=i%2?.19f:-.19f;
            quad(river,page.point({-.32f,h,z+bend}),page.point({-.32f,h,z+bend+width}),
                 page.point({.32f,h,z-bend+width}),page.point({.32f,h,z-bend}),c);
        };
        channel(.054f,.053f,.22f,rgb(0x2a97e8));
        channel(.172f,.055f,.042f,rgb(0x8fedff));
        strip(0,-.34f,.64f,.077f,.058f,WHITE);
    }
    const Color red=rgb(0xf51b18);
    p.cylinder({.29f,.19f,.32f},.18f,.035f,rgb(0xa32a18),F::Enamel,identity,32);
    p.loft({{.29f,.18f,.32f}},{{0,.018f,.018f},{.34f,.185f,.105f},{.83f,.465f,.21f},
           {1.02f,.53f,.24f},{1.19f,.514f,.23f},{1.38f,.425f,.19f},{1.52f,.255f,.122f},
           {1.58f,.085f,.05f}},red,F::Enamel,48,1);
    Pose face{{.31f,1.275f,.562f},compose(ry(.11f),rx(-.19f))};
    p.cylinder(face.pos,.274f,.088f,rgb(0xa5120c),F::Enamel,compose(face.rot,rx(PI/2)),40);
    p.cylinder(face.point({0,0,.052f}),.218f,.03f,rgb(0xfff8da),F::Ceramic,compose(face.rot,rx(PI/2)),40);
    return p;
}

inline Parts toolbox() {
    Parts p;
    const auto paint=rgb(0xf13715), seam=rgb(0x801512);
    p.box({0,.42f,0},{2.24f,.84f,1.2f},paint,F::Enamel,.096f);
    p.box({0,.82f,0},{2.27f,.09f,1.23f},seam,F::Gunmetal,.032f);
    p.box({0,.91f,0},{2.31f,.11f,1.26f},paint,F::Enamel,.042f);
    p.loft({},{{.94f,1.135f,.606f},{1,1.127f,.605f},{1.23f,.987f,.472f},{1.26f,.935f,.42f}},
           rgb(0xff451a),F::Enamel,40,.14f);
    for (int s:{-1,1}) {
        p.box({s*.43f,1.28f,0},{.26f,.08f,.32f},steel,F::Chrome,.03f);
        p.box({s*.43f,1.45f,0},{.142f,.37f,.18f},charcoal,F::Rubber,.05f);
        p.box({s*.65f,.802f,.635f},{.325f,.52f,.074f},charcoal,F::Gunmetal,.026f);
        p.box({s*.65f,.81f,.684f},{.278f,.452f,.06f},steel,F::Chrome,.026f);
        p.box({s*.65f,.725f,.733f},{.206f,.206f,.06f},rgb(0x8397a8),F::Metal,.02f);
        for (float y:{.65f,.893f})
            p.cylinder({s*.65f,y,.751f},.045f,.32f,steel,F::Chrome,rz(PI/2),24);
        for (int z:{-1,1})
            p.box({s*.933f,.035f,z*.46f},{.29f,.104f,.218f},charcoal,F::Rubber,.034f);
        for (float y:{.24f,.46f,.65f})
            p.box({s*1.12f,y,0},{.055f,.08f,.855f},paint,F::Enamel,.026f);
    }
    p.box({0,1.63f,0},{1.005f,.207f,.233f},charcoal,F::Rubber,.079f);
    for (int i=-3;i<=3;i++)
        p.cylinder({i*.092f,1.63f,0},.123f,.045f,rgb(0x363844),F::Plastic,rz(PI/2),24);
    p.box({0,.19f,.602f},{1.94f,.066f,.045f},paint,F::Enamel,.021f);
    return p;
}

inline void gear(Parts &p,V centre,float r,int teeth,bool gold) {
    auto metal=gold?brass:steel;
    auto edge=rgb(gold?0xffe682:0xf5ffff);
    auto dark=rgb(gold?0x97500e:0x495767);
    auto &mesh=p.surfaces.emplace_back();
    mesh.finish=F::Chrome;
    auto section=[&](int i) {
        const float angle=2*PI*i/(teeth*6);
        V spoke{std::cos(angle),std::sin(angle),0};
        auto v=[&](float radius,float z){return centre+(spoke*radius+V{0,0,z})*r;};
        float tip=i%6==2 || i%6==3 ? 1.f : .817f;
        return std::array{v(tip,-.15f),v(tip,.09f),v(tip-.041f,.14f),v(.714f,.14f),
                          v(.672f,.09f),v(.41f,.09f),v(.378f,.178f),v(.266f,.178f),
                          v(.23f,.14f),v(.23f,-.15f)};
    };
    Color colors[]{dark,edge,metal,dark,metal,edge,metal,dark,dark,metal};
    for (int i=0;i<teeth*6;i++) {
        auto a=section(i),b=section(i+1);
        for (int j=0;j<10;j++) {
            int k=(j+1)%10;
            quad(mesh,a[j],b[j],b[k],a[k],colors[j]);
        }
    }
    for (int i=0;i<6;i++) {
        float a=i*PI/3;
        V pos=centre+V{.535f*std::cos(a),.535f*std::sin(a),.09f}*r;
        button(p,pos,.096f*r,.016f*r,dark);
        button(p,pos+V{0,0,.01f*r},.076f*r,.015f*r,charcoal,F::Rubber);
    }
}

inline Parts gears() {
    Parts p;
    gear(p,{0,0,0},1,12,false);
    gear(p,{.95f,-.66f,.38f},.685f,9,true);
    return p;
}

inline void arrow(Parts &p,Pose frame,float scale,Color color,Color rim,bool curved=false) {
    auto &mesh=p.surfaces.emplace_back();
    mesh.finish=F::Enamel;
    using Section=std::array<V,8>;
    auto section=[&](float x,float y,float angle,float width,float depth) {
        const float bevel=std::min(.058f,width*.8f);
        Section loop{};
        int i=0;
        for (auto v:{V{width-bevel,0,depth},V{width,0,depth-bevel},V{width,0,-depth+bevel},
                     V{width-bevel,0,-depth},V{-width+bevel,0,-depth},V{-width,0,-depth+bevel},
                     V{-width,0,depth-bevel},V{-width+bevel,0,depth}})
            loop[i++]=frame.point((V{x,y,0}+rotate(rz(angle),v))*scale);
        return loop;
    };
    auto join=[&](const Section &a,const Section &b) {
        for (int j=0;j<8;j++) {
            int k=(j+1)%8;
            quad(mesh,a[j],a[k],b[k],b[j],j%2?color:rim);
        }
    };
    auto cap=[&](const Section &ring) {
        for (int j=1;j<=3;j++) quad(mesh,ring[8-j],ring[7-j],ring[j],ring[j-1],color);
    };
    auto last=section(0,-1.16f,0,.225f,.142f);
    if (curved) {
        for (int i=0;i<=32;i++) {
            float t=PI*.54f*(1-i/32.f);
            auto ring=section(.79f*(std::cos(t)-1),-.79f*std::sin(t),-t,.064f+.211f*i/32,.142f);
            if (i) join(last,ring);
            else cap(ring);
            last=ring;
        }
    } else {
        cap(last);
        join(last,section(0,0,0,.225f,.142f));
    }
    auto base=section(0,0,0,.592f,.142f);
    join(section(0,0,0,curved?.275f:.225f,.142f),base);
    auto lip=section(0,.046f,0,.606f,.155f);
    auto tip=section(0,.762f,0,.028f,.14f);
    join(base,lip);
    join(lip,tip);
    std::reverse(tip.begin(),tip.end());
    cap(tip);
}

inline Parts back() {
    Parts p;
    arrow(p,{{},rz(PI/2)},1,rgb(0xffb200),rgb(0xffeb82),true);
    return p;
}

inline Parts door() {
    Parts p;
    auto oak=rgb(0xc87833),trim=rgb(0xf4bf71);
    for (int s:{-1,1}) {
        p.box({s*.69f,1.08f,0},{.173f,2.16f,.31f},oak,F::Wood,.028f);
        p.box({s*.69f,1.08f,.16f},{.118f,2.16f,.045f},trim,F::Wood,.012f);
    }
    p.box({0,2.18f,0},{1.63f,.19f,.36f},trim,F::Wood,.027f);
    p.box({0,.028f,0},{1.71f,.108f,.63f},steel,F::Metal,.03f);
    Pose leaf{{-.61f,1.085f,.115f},ry(-.92f)};
    auto panel=[&](V v,V size,Color c) {p.box(leaf.point(v),size,c,F::Wood,.014f,leaf.rot);};
    panel({.594f,0,0},{1.188f,1.995f,.112f},oak);
    for (float y:{-.498f,.498f}) for (float x:{.33f,.858f}) {
        panel({x,y,.062f},{.432f,.801f,.041f},rgb(0x85401b));
        panel({x,y,.084f},{.37f,.733f,.046f},trim);
        panel({x,y,.113f},{.29f,.646f,.029f},oak);
    }
    p.ball(leaf.point({1.09f,-.175f,.184f}),{.18f,.18f,.18f},brass,F::Chrome,identity,24);
    arrow(p,{{.84f,1.192f,.458f},compose(ry(-.43f),rz(-PI/2))},.94f,rgb(0x04e8cf),rgb(0xbafff7));
    return p;
}

inline Parts watch() {
    Parts p;
    const auto black=rgb(0x191c25), resin=rgb(0x394251);
    for (int s:{-1,1}) {
        p.box({0,s*.97f,-.147f},{1.23f,.799f,.214f},black,F::Rubber,.071f);
        for (int n=0;n<5;n++)
            p.box({0,s*(.812f+n*.113f),-.022f},{1.166f,.065f,.069f},resin,F::Plastic,.028f);
        p.box({0,s*.746f,-.019f},{1.502f,.246f,.376f},charcoal,F::Rubber,.078f);
        for (int t:{-1,1})
            p.cylinder({s*1.013f,t*.385f,-.02f},.123f,.174f,steel,F::Brushed,rz(PI/2),24);
    }
    p.box({},{2.035f,1.594f,.504f},resin,F::Plastic,.162f);
    p.box({0,0,.206f},{1.923f,1.487f,.245f},black,F::Rubber,.117f);
    p.box({0,0,.321f},{1.717f,1.263f,.072f},rgb(0x49b6ff),F::Metal,.035f);
    p.box({0,0,.337f},{1.65f,1.204f,.071f},black,F::Enamel,.031f);
    p.box({0,0,.376f},{1.528f,.831f,.044f},steel,F::Metal,.02f);
    p.box({0,0,.403f},{1.452f,.754f,.036f},rgb(0xc8d7bf),F::Matte,.016f);
    for (int s:{-1,1}) {
        p.box({s*.455f,.503f,.375f},{.49f,.035f,.022f},rgb(0xff5322),F::Enamel);
        button(p,{0,s*.118f,.432f},.038f,.012f,black,F::Ink);
        for (int t:{-1,1}) button(p,{s*.853f,t*.577f,.35f},.047f,.025f,steel);
    }
    auto digit=[&](float x,int mask) {
        for (int i=0;i<7;i++) {
            bool vertical=i>=3;
            float y=vertical?(i<5?.114f:-.114f):(.228f-i*.228f);
            float dx=vertical?(i%2?-.106f:.106f):0;
            p.box({x+dx,y,.43f},vertical?V{.054f,.198f,.015f}:V{.193f,.054f,.015f},
                  mask&(1<<i)?black:rgb(0xbacaac),F::Ink,.006f);
        }
    };
    digit(-.548f,0x50); digit(-.231f,0x37); digit(.231f,0x57); digit(.548f,0x7d);
    p.box({0,0,.452f},{1.455f,.758f,.014f},rgb(0xc4e4ff,24),F::Glass,.006f);
    return p;
}

inline Parts boot(bool jump) {
    Parts p;
    const auto leather=rgb(0xc36826),sole=rgb(0x302324),stitch=rgb(0xffcd79);
    p.loft({},{{.09f,.89f,.379f},{.119f,.953f,.419f},{.232f,.953f,.419f},{.26f,.925f,.401f}},
           sole,F::Rubber,40,.54f);
    for (int i=-4;i<=4;i++) if (i!=1)
        p.box({i*.195f,.076f,0},{.153f,.142f,std::abs(i)==4?.505f:.72f},sole,F::Rubber,.029f);
    p.loft({},{{.232f,.931f,.41f},{.267f,.953f,.429f},{.318f,.931f,.41f}},
           rgb(0xeea451),F::Leather,40,.54f);
    p.loft({},{{.304f,.899f,.397f},{.486f,.89f,.388f},{.586f,.805f,.373f,.075f},
           {.655f,.594f,.339f,.271f},{.876f,.429f,.325f,.437f},{1.25f,.412f,.347f,.451f},
           {1.36f,.42f,.36f,.45f}},leather,F::Leather,40,.57f);
    p.loft({{.45f,0,0}},{{1.226f,.413f,.353f},{1.273f,.459f,.39f},{1.461f,.46f,.385f},
           {1.505f,.414f,.358f}},rgb(0x512d1d),F::Leather,40,.53f);
    p.loft({{.45f,0,0}},{{1.502f,.334f,.271f},{1.509f,.333f,.27f}},rgb(0x21181a),F::Cloth,32,.65f);
    p.box({.035f,1.105f,0},{.112f,.811f,.472f},rgb(0x8e421e),F::Leather,.054f,rz(.145f));
    for (int s:{-1,1}) {
        p.rod({.68f,.327f,s*.374f},{.64f,1.267f,s*.335f},.027f,rgb(0x813916),F::Leather);
        for (int i=0;i<15;i++) {
            float x=i*.095f-.67f;
            p.box({x,.28f,s*.424f},{.055f,.017f,.012f},stitch,F::Cloth);
        }
        for (int i=0;i<4;i++) {
            float x=i==0?-.134f:.044f+i*.014f,y=.682f+i*.18f;
            button(p,{x,y,s*.304f},.068f,.048f,brass);
            V start{x,y,s*.337f},bend{x-.127f,y+.014f,s*.236f};
            p.rod(start,bend,.033f,stitch,F::Cloth);
            p.rod(bend,{i==0?-.122f:x-.145f,y+.105f,-s*.238f},.033f,stitch,F::Cloth);
        }
    }
    arrow(p,{{-.699f,jump?1.515f:1.04f,.534f},rz(jump?0:PI)},.814f,
          rgb(jump?0x4bdd21:0xff6606),rgb(jump?0xc1ff7f:0xffce52));
    return p;
}

inline Parts bell() {
    Parts p;
    auto band=[&](float y,float radius,float height,Color c,F f) {
        p.cylinder({0,y,0},radius,height,c,f,identity,72);
    };
    p.loft({},{{0,.97f,.97f},{.053f,1.055f,1.055f},{.164f,1.055f,1.055f},
           {.232f,.987f,.987f},{.295f,.837f,.837f}},charcoal,F::Bakelite,72,1);
    band(.134f,1.061f,.037f,brass,F::Chrome);
    band(.298f,.714f,.099f,rgb(0x201813),F::Gunmetal);
    p.loft({},{{.343f,.857f,.857f},{.375f,.916f,.916f},{.447f,.912f,.912f},
           {.497f,.858f,.858f},{.625f,.843f,.843f},{.786f,.804f,.804f},{.972f,.711f,.711f},
           {1.108f,.586f,.586f},{1.215f,.425f,.425f},{1.28f,.248f,.248f},{1.304f,.128f,.128f}},
           brass,F::Chrome,72,1);
    band(.412f,.922f,.026f,rgb(0xffea8c),F::Chrome);
    band(.489f,.87f,.019f,rgb(0x964400),F::Metal);
    band(1.307f,.181f,.064f,rgb(0x96500e),F::Metal);
    band(1.406f,.092f,.19f,steel,F::Chrome);
    p.loft({},{{1.476f,.121f,.121f},{1.501f,.242f,.242f},{1.577f,.257f,.257f},
           {1.619f,.206f,.206f},{1.645f,.069f,.069f}},brass,F::Chrome,48,1);
    return p;
}

} // namespace detail

inline void render(Image &out) {
    renderPreview(out,int(Icon::Dispatch),detail::dispatch(),{-17,37,-6});
    renderPreview(out,int(Icon::Tools),detail::toolbox(),{-28,23,-4});
    renderPreview(out,int(Icon::Settings),detail::gears(),{-16,17,-4});
    renderPreview(out,int(Icon::Back),detail::back(),{18,22,6});
    renderPreview(out,int(Icon::Noclip),detail::door(),{-8,12,0});
    renderPreview(out,int(Icon::Watch),detail::watch(),{14,13,9});
    renderPreview(out,int(Icon::Jump),detail::boot(true),{23,15,-9});
    renderPreview(out,int(Icon::Crouch),detail::boot(false),{23,15,0});
    renderPreview(out,int(Icon::Attention),detail::bell(),{0,16,0});
}

} // namespace office::navigation
