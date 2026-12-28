#include "scene.hpp"

namespace office {
namespace {

using F = Finish;
constexpr Color gold=rgb(0xe5a239), pale=rgb(0xffdb79), bronze=rgb(0x96511b);
constexpr Color wine=rgb(0x740b22), velvet=rgb(0xb41532);
constexpr Color walnut=rgb(0x62301d), burl=rgb(0x8c4928), ebony=rgb(0x311911);
constexpr Color green=rgb(0x114936), ink=rgb(0x132331);

// The same arch carries the cushion, the nailheads and the three mouldings.
float arch(float u) {
    return 2.03f+.22f*std::cos(u*PI*.84f);
}

void upholstery(Parts &p) {
    Surface s;
    s.finish=F::Cloth;
    constexpr int width=48,height=84,stride=width+1;
    auto triangle=[&](int a,int b,int c) {
        V normal=Vector3CrossProduct(s.vertices[b].point-s.vertices[a].point,
                                    s.vertices[c].point-s.vertices[a].point);
        for (int i:{a,b,c}) {
            s.indices.push_back((unsigned short)i);
            s.vertices[i].normal+=normal;
        }
    };
    for (int j=0;j<=height;++j) for (int i=0;i<=width;++i) {
        float u=2.f*i/width-1, v=float(j)/height;
        // Two diagonal seam families meet at each recessed button.
        float a=std::abs(std::sin((i+j)*PI/12));
        float b=std::abs(std::sin((i-j)*PI/12));
        float fill=std::sqrt(a*b);
        float y=.49f+v*(arch(u)-.49f);
        float z=.348f-.054f*fill-.012f*(a+b);
        Color fabric{(unsigned char)(122+75*fill),(unsigned char)(8+16*fill),
                     (unsigned char)(27+29*fill),255};
        s.vertices.push_back({{u*.45f,y,z},{},fabric});
        if (i && j) {
            int k=j*stride+i;
            triangle(k-stride-1,k-1,k);
            triangle(k-stride-1,k,k-stride);
        }
        if (i>0 && i<width && j>0 && j<height && (i+j)%12==0 && (i-j)%12==0) {
            p.ball({u*.45f,y,.318f},{.043f,.043f,.053f},wine,F::Cloth,identity,8);
            p.ball({u*.45f,y,.293f},{.019f,.019f,.013f},pale,F::Metal,identity,8);
        }
    }
    // Return the upholstery around the perimeter and close it under the rear panel.
    vector<int> edge;
    for (int i=0;i<width;++i) edge.push_back(i);
    for (int j=0;j<height;++j) edge.push_back(j*stride+width);
    for (int i=width;i>0;--i) edge.push_back(height*stride+i);
    for (int j=height;j>0;--j) edge.push_back(j*stride);
    int centre=int(s.vertices.size());
    s.vertices.push_back({{0,1.3f,.436f},{},wine});
    for (int index:edge) {
        V point=s.vertices[index].point;
        point.z=.428f;
        s.vertices.push_back({point,{},wine});
    }
    for (int k=0;k<int(edge.size());++k) {
        int next=(k+1)%int(edge.size()),a=centre+1+k,b=centre+1+next;
        triangle(edge[k],edge[next],a);
        triangle(a,edge[next],b);
        triangle(centre,a,b);
    }
    for (auto &vertex:s.vertices) vertex.normal=Vector3Normalize(vertex.normal);
    p.surfaces.push_back(std::move(s));
}

void crown(Parts &p) {
    p.loft({{0,2.24f,.356f}},{{0,.154f,.077f},{.048f,.195f,.096f},{.105f,.205f,.098f},
        {.165f,.175f,.091f},{.205f,.078f,.056f}},wine,F::Cloth,24,1);
    for (float y:{2.267f,2.321f})
        p.ball({0,y,.35f},{.444f,.056f,.246f},gold,F::Metal,identity,20);
    for (int i=-2;i<=2;++i) {
        float x=.091f*i,h=.19f-.023f*std::abs(i);
        Pose spike{{x,2.315f,.244f+.014f*i*i},rz(-.23f*i)};
        p.loft(spike,{{0,.037f,.023f},{.057f,.014f,.012f},{h*.68f,.046f,.024f},
            {h,.006f,.006f}},pale,F::Metal,10);
        p.ball(spike.point({0,h,0}),{.041f,.041f,.041f},gold,F::Metal);
        p.ball(spike.point({0,h*.68f,-.021f}),{.031f,.049f,.019f},
               i%2 ? wine : green,F::Enamel,spike.rot);
    }
}

void back(Parts &p) {
    upholstery(p);
    for (int layer=0;layer<3;++layer) {
        float r=layer==0 ? .086f : layer==1 ? .048f : .016f;
        float z=.365f-layer*.051f;
        Color c=layer==0 ? bronze : layer==1 ? gold : pale;
        vector<Ring> arc;
        for (int i=-24;i<=24;++i) {
            float u=i/24.f;
            arc.push_back({.45f*u,r,r,-arch(u)});
            if (layer==2 && i%2==0)
                p.rod({u*.412f,arch(u*.916f)-.061f,.36f},{u*.412f,arch(u*.916f)-.061f,.257f},.012f,pale,F::Metal);
        }
        p.loft({{0,0,z},rz(-PI/2)},std::move(arc),c,F::Metal,12,1);
        for (float side:{-1.f,1.f}) {
            float x=.45f*side;
            p.rod({x,.37f,z},{x,arch(1),z},r,c,F::Metal,12);
            p.ball({x,arch(1),z},{2*r,2*r,2*r},c,F::Metal);
        }
    }
    for (float side:{-1.f,1.f}) {
        for (int i=0;i<22;++i)
            p.rod({side*.399f,.612f+.054f*i,.36f},{side*.399f,.612f+.054f*i,.257f},.011f,gold,F::Metal);
        for (float y:{1.02f,1.80f}) {
            p.ball({side*.497f,y,.345f},{.184f,.168f,.23f},gold,F::Metal);
            for (int i=0;i<7;++i) {
                float t=2*PI*i/7;
                p.ball({side*.497f+.05f*std::sin(t),y+.05f*std::cos(t),.262f},
                       {.037f,.081f,.044f},pale,F::Metal,rz(-t),8);
            }
            p.ball({side*.497f,y,.244f},{.068f,.068f,.044f},wine,F::Enamel);
        }
        for (int i=0;i<5;++i) {
            float x=side*(.463f-.044f*i);
            p.ball({x,arch(x/.45f)+.101f,.36f},{.069f,.271f,.073f},
                   i%2 ? pale : gold,F::Metal,rz(-side*.65f),10);
        }
    }
    crown(p);
    // The approach from behind reveals a gilt lyre on the wine-coloured back.
    p.ball({0,1.416f,.435f},{.619f,.927f,.036f},gold,F::Metal,identity,32);
    p.ball({0,1.416f,.439f},{.587f,.887f,.038f},wine,F::Leather,identity,32);
    for (float side:{-1.f,1.f}) {
        p.loft({{0,1.12f,.462f}},{{0,.052f,.024f},{.066f,.053f,.021f,side*.116f},
            {.126f,.029f,.018f,side*.168f},{.218f,.017f,.015f,side*.174f},
            {.365f,.022f,.016f,side*.121f},{.479f,.036f,.023f,side*.142f},
            {.57f,.008f,.009f,side*.193f}},gold,F::Metal,12);
        p.ball({side*.143f,1.599f,.482f},{.05f,.05f,.027f},pale,F::Metal);
    }
    p.rod({-.145f,1.574f,.466f},{.145f,1.574f,.466f},.011f,pale,F::Metal);
    for (int i=-3;i<=3;++i)
        p.rod({.029f*i,1.144f,.467f},{.029f*i,1.578f,.467f},.003f,pale,F::Metal);
}

void cabriole(Parts &p,V foot,float side,float end,float scale,Color color) {
    vector<Ring> profile{{0,.066f,.078f},{.041f,.077f,.083f},{.084f,.051f,.057f,.019f,.022f},
        {.143f,.034f,.037f,.067f,.065f},{.204f,.037f,.041f,.077f,.069f},
        {.288f,.059f,.062f,.033f,.027f},{.332f,.079f,.084f},{.38f,.072f,.071f}};
    for (Ring &r:profile) {
        r.y*=scale;
        r.x*=-side;
        r.z*=-end;
    }
    p.loft({foot},profile,color,F::Wood,16);
    for (int i=-1;i<=1;++i)
        p.ball(foot+V{i*.042f,.033f,end*(.074f-.014f*i*i)},{.054f,.065f,.082f},gold,F::Metal,identity,10);
    p.ball(foot+V{0,.052f,0},{.165f,.087f,.183f},gold,F::Metal);
    p.ball(foot+V{0,.324f*scale,end*.062f},{.118f,.148f,.061f},gold,F::Metal);
    for (int i=-1;i<=1;++i)
        p.ball(foot+V{.028f*i,.32f*scale,end*.09f},{.019f,.098f,.021f},pale,F::Metal,rz(-.23f*i),8);
}

void chair(Parts &p) {
    back(p);
    p.box({0,.395f,0},{1.08f,.118f,.9f},bronze,F::Wood,.038f);
    for (float y:{.35f,.444f})
        p.box({0,y,0},{1.095f,.028f,.916f},gold,F::Metal,.012f);
    p.loft({},{{.45f,.46f,.392f},{.468f,.501f,.426f},{.509f,.513f,.435f},
        {.546f,.488f,.416f},{.57f,.409f,.353f}},velvet,F::Cloth,32,.37f);
    for (int i=-11;i<=11;++i)
        p.ball({.043f*i,.396f,-.451f},{.022f,.022f,.014f},pale,F::Metal,identity,8);
    for (float side:{-1.f,1.f}) {
        float x=.489f*side;
        p.loft({{x,0,-.303f}},{{.43f,.079f,.071f},{.497f,.062f,.052f},
            {.607f,.036f,.039f,0,.053f},{.73f,.049f,.048f,0,.04f},
            {.812f,.079f,.081f}},gold,F::Metal,16);
        p.box({x,.812f,0},{.191f,.082f,.766f},gold,F::Metal,.037f);
        p.ball({x,.812f,-.365f},{.198f,.171f,.182f},gold,F::Metal);
        p.ball({x,.812f,-.443f},{.125f,.116f,.05f},bronze,F::Metal);
        p.ball({x,.812f,-.461f},{.078f,.076f,.04f},pale,F::Metal);
        p.loft({{x,0,-.039f}},{{.846f,.089f,.318f},{.874f,.105f,.337f},
            {.919f,.101f,.33f},{.948f,.069f,.286f}},velvet,F::Cloth,24,.4f);
        for (int i=0;i<10;++i)
            p.ball({x+side*.102f,.876f,-.29f+i*.054f},{.017f,.017f,.017f},pale,F::Metal,identity,8);
    }
}

void bureau(Level &level) {
    Parts &p=level.fixed;
    p.box({0,.765f,35.55f},{4.96f,.11f,1.34f},walnut,F::Wood,.038f);
    p.box({0,.76f,35.55f},{5,.033f,1.366f},gold,F::Metal,.015f);
    p.box({0,.711f,35.55f},{4.86f,.026f,1.29f},bronze,F::Metal,.01f);
    level.solids.push_back({{{0,.759f,35.55f}},{5,.122f,1.366f}});
    // The scalloped apron faces visitors. Leave the opposite edge open for knees.
    vector<Ring> apron,trim;
    for (int i=-36;i<=36;++i) {
        float u=i/36.f,x=1.154f*u;
        float depth=.139f+.061f*std::cos(2*PI*u)+.033f*std::cos(4*PI*u);
        float z=.05f*std::cos(PI*u);
        apron.push_back({x,depth/2,.044f,depth/2,z});
        trim.push_back({x,.012f,.018f,depth,z-.031f});
    }
    Pose rail{{0,.713f,35.021f},rz(-PI/2)};
    p.loft(rail,std::move(apron),walnut,F::Wood,16,.3f);
    p.loft(rail,std::move(trim),gold,F::Metal,12,1);
    level.solids.push_back({{{0,.635f,35.021f}},{2.26f,.13f,.106f}});
    p.ball({0,.606f,35.016f},{.173f,.189f,.054f},gold,F::Metal,identity,20);
    p.ball({0,.606f,34.998f},{.124f,.144f,.042f},green,F::Enamel,identity,20);
    for (float side:{-1.f,1.f}) for (int i=0;i<7;++i) {
        float x=side*(.09f+.036f*i);
        p.ball({x,.586f+.012f*i,35.009f-.002f*i},{.034f,.121f-.009f*i,.036f},
               i%2 ? pale : gold,F::Metal,rz(-side*.65f),10);
    }
    p.box({0,.823f,35.55f},{2.54f,.006f,1.084f},pale,F::Metal,.002f);
    p.box({0,.828f,35.55f},{2.514f,.006f,1.058f},green,F::Leather,.002f);
    for (float side:{-1.f,1.f}) {
        p.box({1.232f*side,.832f,35.55f},{.003f,.002f,1.01f},gold,F::Metal);
        p.box({0,.832f,35.55f+.504f*side},{2.464f,.002f,.003f},gold,F::Metal);
        float x=1.75f*side;
        p.box({x,.57f,35.55f},{1.256f,.282f,1.15f},ebony,F::Wood,.037f);
        level.solids.push_back({{{x,.57f,35.55f}},{1.256f,.282f,1.15f}});
        for (float end:{-1.f,1.f}) {
            float z=35.55f+.484f*end;
            cabriole(p,{2.243f*side,.024f,z},side,end,1.23f,walnut);
            level.solids.push_back({{{2.22f*side,.23f,z}},{.17f,.412f,.19f}});
            for (float y:{.506f,.637f}) {
                p.box({x,y,35.55f+.575f*end},{1.132f,.124f,.043f},walnut,F::Wood,.014f);
                p.box({x,y,35.55f+.596f*end},{1.092f,.098f,.012f},gold,F::Metal,.005f);
                p.box({x,y,35.55f+.603f*end},{1.073f,.084f,.012f},burl,F::Wood,.005f);
                for (float dx:{-.26f,.26f}) {
                    for (float offset:{-.061f,.061f})
                        p.ball({x+dx+offset,y,35.55f+.621f*end},{.045f,.055f,.051f},gold,F::Metal);
                    p.rod({x+dx-.063f,y,35.55f+.642f*end},{x+dx+.063f,y,35.55f+.642f*end},
                          .011f,pale,F::Metal);
                }
                p.ball({x,y,35.55f+.611f*end},{.059f,.068f,.011f},gold,F::Metal);
                p.ball({x,y,35.55f+.617f*end},{.012f,.026f,.004f},ebony,F::Metal);
            }
        }
    }
}

void lamp(Parts &p) {
    p.loft({},{{0,.147f,.105f},{.013f,.147f,.105f},{.024f,.119f,.084f},
        {.033f,.11f,.078f},{.059f,.044f,.044f},{.094f,.026f,.026f},
        {.102f,.035f,.035f},{.12f,.018f,.018f},{.286f,.018f,.018f},
        {.292f,.029f,.029f},{.31f,.021f,.021f}},gold,F::Metal,24,1);
    for (float side:{-1.f,1.f}) {
        p.rod({0,.295f,0},{.175f*side,.32f,0},.009f,gold,F::Metal);
        p.rod({.175f*side,.32f,0},{.175f*side,.395f,0},.009f,gold,F::Metal);
        p.rod({.148f*side,.395f,0},{.19f*side,.395f,0},.019f,gold,F::Metal);
    }
    p.loft({},{{.349f,.161f,.107f},{.363f,.164f,.105f},{.423f,.148f,.078f},
        {.449f,.12f,.042f},{.455f,.103f,.021f}},rgb(0x08704a),F::Enamel,32,.43f);
    p.box({0,.348f,0},{.31f,.012f,.193f},pale,F::Metal,.006f);
    p.ball({0,.342f,0},{.255f,.039f,.122f},rgb(0xffdf98),F::Light);
    p.rod({.12f,.352f,.064f},{.12f,.204f,.064f},.002f,pale,F::Metal);
    p.ball({.12f,.204f,.064f},{.016f,.021f,.016f},gold,F::Metal);
}

void ledger(Parts &p) {
    p.box({0,.008f,0},{.49f,.016f,.33f},wine,F::Leather,.006f);
    for (float side:{-1.f,1.f}) {
        float x=.116f*side;
        p.box({x,.029f,0},{.227f,.027f,.314f},rgb(0xf6e6c1),F::Paper,.005f);
        for (int i=0;i<13;++i)
            p.box({x,.043f,i*.021f-.126f},{.201f,.001f,.001f},rgb(0x789590),F::Ink);
        for (float dx:{-.065f,.052f})
            p.box({x+dx,.043f,0},{.001f,.001f,.268f},wine,F::Ink);
    }
    p.box({-.094f,.044f,.022f},{.014f,.002f,.352f},wine,F::Cloth);
    Pose pen{{.135f,.051f,.013f},compose(ry(.55f),rx(PI/2))};
    p.loft(pen,{{-.094f,.001f,.001f},{-.073f,.007f,.007f},{.045f,.008f,.008f},
        {.077f,.006f,.006f},{.084f,.002f,.002f}},ink,F::Enamel,16,1);
    p.loft(pen,{{-.102f,.0008f,.0008f},{-.089f,.005f,.002f},{-.077f,.006f,.005f}},pale,F::Metal,10);
    for (float y:{-.074f,.017f,.068f})
        p.cylinder(pen.point({0,y,0}),.0084f,.004f,gold,F::Metal,pen.rot);
}

// The executive rubber duck sits on its own marble plinth.
void trophy(Parts &p) {
    p.box({0,.026f,0},{.307f,.052f,.233f},ink,F::Stone,.011f);
    p.box({0,.054f,0},{.296f,.009f,.221f},gold,F::Metal,.004f);
    p.ball({0,.139f,0},{.276f,.185f,.179f},gold,F::Metal,identity,24);
    p.ball({.084f,.238f,0},{.153f,.154f,.145f},gold,F::Metal,identity,24);
    p.ball({.164f,.219f,0},{.098f,.034f,.096f},bronze,F::Metal,identity,16);
    p.ball({-.11f,.177f,0},{.135f,.061f,.084f},gold,F::Metal,rz(-.78f));
    for (float side:{-1.f,1.f}) {
        p.ball({.114f,.251f,.064f*side},{.022f,.022f,.016f},ink,F::Enamel);
        p.ball({-.016f,.153f,.081f*side},{.178f,.087f,.054f},pale,F::Metal,rz(-.31f));
    }
}

void control(Level &level,int step) {
    float x=step*.185f;
    level.fixed.box({x,.889f,35.922f},{.321f,.116f,.169f},ebony,F::Wood,.02f);
    Entity key;
    key.key=step<0 ? "executive.previous" : "executive.next";
    key.label=step<0 ? "Previous" : "Next";
    key.use=Use::Page;
    key.value=step;
    key.bounds={{{x,.95f,35.989f},rx(-.405f)},{.326f,.177f,.077f}};
    Parts &p=key.parts;
    p.box({0,0,-.013f},{.326f,.177f,.054f},gold,F::Metal,.018f);
    p.box({0,0,.011f},{.308f,.159f,.022f},ink,F::Metal,.01f);
    p.box({0,0,.022f},{.293f,.144f,.032f},step<0 ? wine : green,F::Enamel,.014f);
    float tip=step*.117f;
    for (float y:{-.028f,.028f})
        p.rod({tip,0,.04f},{tip-step*.024f,y,.04f},.005f,pale,F::Metal);
    p.mark({{-.021f*step,0,.04f}},{.176f,.046f},key.label,rgb(0xfff1cc));
    level.add(std::move(key));
}

} // namespace

void addThrone(Level &level) {
    Entity throne;
    throne.key="executive.throne";
    throne.label="Sit on the throne";
    throne.use=Use::Throne;
    throne.bounds={{{0,.6f,37}},{1.16f,.92f,.9f}};
    Parts seat;
    chair(seat);
    throne.parts.add(seat,{{0,-.6f,0}});
    level.throne=level.add(std::move(throne));
    level.fixed.cylinder({0,.057f,37},.46f,.066f,ink,F::Gunmetal,identity,32,.92f);
    level.fixed.cylinder({0,.096f,37},.422f,.018f,gold,F::Metal,identity,32);
    level.fixed.cylinder({0,.142f,37},.31f,.078f,bronze,F::Metal,identity,32,.69f);
    level.fixed.cylinder({0,.187f,37},.224f,.024f,pale,F::Metal,identity,32);
    level.solids.push_back({{{0,.082f,37}},{1.05f,.116f,.83f}});
    bureau(level);
    Parts light,book,duck;
    lamp(light);
    ledger(book);
    trophy(duck);
    const Pose lampPose{{-1.95f,.82f,35.91f},ry(.36f)};
    const Pose ledgerPose{{-.754f,.831f,35.774f},ry(-.15f)};
    const Pose trophyPose{{1.72f,.82f,35.89f},ry(-.44f)};
    level.fixed.add(light,lampPose);
    level.fixed.add(book,ledgerPose);
    level.fixed.add(duck,trophyPose);
    // Keep the space beside the lamp stem open for sight lines under the shade.
    level.solids.push_back({lampPose.at({0,.025f,0}),{.27f,.05f,.19f}});
    level.solids.push_back({lampPose.at({0,.19f,0}),{.036f,.28f,.036f}});
    level.solids.push_back({lampPose.at({0,.395f,0}),{.32f,.12f,.18f}});
    level.solids.push_back({ledgerPose.at({0,.022f,0}),{.49f,.044f,.33f}});
    level.solids.push_back({trophyPose.at({0,.026f,0}),{.307f,.052f,.233f}});
    level.solids.push_back({trophyPose.at({0,.139f,0}),{.276f,.185f,.179f}});
    level.solids.push_back({trophyPose.at({.084f,.238f,0}),{.153f,.154f,.145f}});
    Parts letter;
    letter.box({0,.002f,0},{.231f,.004f,.123f},rgb(0xffedc4),F::Paper,.002f);
    for (float side:{-1.f,1.f})
        letter.rod({side*.114f,.004f,-.059f},{0,.004f,.012f},.001f,bronze,F::Ink);
    letter.cylinder({0,.007f,.012f},.023f,.006f,wine,F::Enamel,identity,16);
    letter.cylinder({0,.011f,.012f},.016f,.003f,velvet,F::Enamel,identity,16);
    level.fixed.add(letter,{{.623f,.831f,35.927f},ry(.24f)});
    for (int step:{-1,1}) control(level,step);
}

} // namespace office
