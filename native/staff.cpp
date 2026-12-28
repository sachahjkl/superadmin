#include "staff_props.hpp"
#include "keyboard.hpp"
#include "staff_anatomy.hpp"

namespace office {
namespace {

constexpr float pelvisHalfHeight = .080f;
constexpr float floorToAnkle = .065f;
constexpr V soleSize{.105f, .021f, .233f};
constexpr float soleCentreZ = -.038f;
constexpr Color sole = rgb(0x28282a);
constexpr float upperArmLength = .289f;
constexpr float forearmLength = .247f;

enum Outfit { Oxford, Polo, Cardigan, Blazer, Sweater, Overshirt };
enum Hair { Crop, SidePart, Bob, Curls, Bun, Receding };

uint32_t mix(uint32_t value) {
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    return value ^ (value >> 16);
}

uint32_t trait(uint32_t seed, uint32_t index) {
    return mix(seed + index * 0x9e3779b9u);
}

float range(uint32_t seed, uint32_t index, float low, float high) {
    return Lerp(low, high, float(trait(seed,index) & 1023u) / 1023.0f);
}

Color tint(Color c, float factor) {
    auto channel = [factor](unsigned char value) {
        return static_cast<unsigned char>(std::min(255.0f, value * factor));
    };
    return {channel(c.r),channel(c.g),channel(c.b),c.a};
}

struct Build {
    uint32_t seed;
    float width, depth, height, faceWidth, faceHeight;

    explicit Build(const Person &p)
        : seed(mix(stableHash(p.id))),
          width(range(seed,1,.91f,1.10f)), depth(range(seed,2,.90f,1.13f)),
          height(range(seed,3,.94f,1.08f)), faceWidth(range(seed,4,.93f,1.08f)),
          faceHeight(range(seed,5,.95f,1.07f)) {}

    V pelvis() const { return {.306f*width,2*pelvisHalfHeight,.220f*depth}; }
    V chest() const { return {.368f*width,.322f*height,.229f*depth}; }
    V head() const { return {.162f*faceWidth,.224f*faceHeight,.172f*depth}; }
    V upperArm() const { return {.106f*width,upperArmLength*height,.107f*depth}; }
    V forearm() const { return {.083f*width,forearmLength*height,.085f*depth}; }
    V thigh() const { return {.148f*width,.421f*height,.158f*depth}; }
    V shin() const { return {.112f*width,.409f*height,.119f*depth}; }
};

struct Wardrobe {
    Outfit outfit;
    Hair hair;
    Color skin, hairColor, eyes, shirt, lining, accent, pants, shoes;
    bool glasses, watch, lanyard, stubble, earrings;
    bool jeans, trainers, rolledSleeves, tie;
};

Wardrobe clothes(uint32_t seed) {
    constexpr Color skin[] = {
        rgb(0xe7bdab),rgb(0xcfaa8c),rgb(0xb58264),rgb(0x976651),
        rgb(0x795044),rgb(0x624237),rgb(0xdab49c),rgb(0xa67261)
    };
    constexpr Color hair[] = {
        rgb(0x372b27),rgb(0x252326),rgb(0x50342b),rgb(0x804837),
        rgb(0xab8255),rgb(0x665144),rgb(0x8c8580),rgb(0x3c2c2d)
    };
    constexpr Color eyes[] = {rgb(0x634936),rgb(0x857347),rgb(0x54716a),rgb(0x587584),rgb(0x46362f)};
    constexpr Color shirts[][3] = {
        {rgb(0xa6c0cd),rgb(0xe0e2d9),rgb(0xc8bcc2)},
        {rgb(0x48576c),rgb(0x80515f),rgb(0x46716d)},
        {rgb(0x55495e),rgb(0x355553),rgb(0xa08c74)},
        {rgb(0x444854),rgb(0x30435d),rgb(0x6a5d56)},
        {rgb(0x265455),rgb(0x975044),rgb(0x967144)},
        {rgb(0x617787),rgb(0x718279),rgb(0xa78f74)}
    };
    constexpr Color lining[] = {rgb(0xdfddd1),rgb(0xede8dc),rgb(0xbecac8),rgb(0xc4bec3)};
    constexpr Color accents[] = {rgb(0xa48253),rgb(0x4f7474),rgb(0x8d5968),rgb(0x646d89),rgb(0x896453)};
    constexpr Color chinos[] = {rgb(0x4d5059),rgb(0x4b5665),rgb(0x777360),rgb(0x9a8b73),rgb(0x63636c)};
    constexpr Color denim[] = {rgb(0x3d4c60),rgb(0x485762),rgb(0x364656),rgb(0x535f70)};
    constexpr Color leather[] = {rgb(0x493932),rgb(0x474449),rgb(0x664a3e),rgb(0x424746)};
    constexpr Color sneakers[] = {rgb(0xaeada5),rgb(0x6f7780),rgb(0x555d70),rgb(0xc6beb0)};
    const Outfit outfit = Outfit(trait(seed,6) % 6);
    const bool jeans = trait(seed,50)%5 < (outfit == Oxford || outfit == Blazer ? 1u : 3u);
    const bool trainers = trait(seed,51)%5 < (outfit == Blazer ? 2u : 4u);
    const bool rolled = (outfit == Oxford || outfit == Overshirt) && trait(seed,52)%2 == 0;
    return {
        outfit, Hair(trait(seed,7) % 6),
        skin[trait(seed,8) % 8], hair[trait(seed,9) % 8], eyes[trait(seed,10) % 5],
        shirts[outfit][trait(seed,11) % 3], lining[trait(seed,12) % 4],
        accents[trait(seed,13) % 5],
        jeans ? denim[trait(seed,14) % 4] : chinos[trait(seed,14) % 5],
        trainers ? sneakers[trait(seed,15) % 4] : leather[trait(seed,15) % 4],
        trait(seed,16) % 4 < 2, trait(seed,17) % 3 == 0,
        trait(seed,18) % 3 == 0, trait(seed,19) % 5 == 0, trait(seed,20) % 4 == 0,
        jeans, trainers, rolled, outfit == Blazer && trait(seed,53) % 6 == 0
    };
}

constexpr float clothExponent = .76f;

Color blend(Color from, Color to, float weight) {
    auto channel = [weight](unsigned char a, unsigned char b) {
        return static_cast<unsigned char>(Lerp(float(a),float(b),weight));
    };
    return {channel(from.r,to.r),channel(from.g,to.g),channel(from.b,to.b),255};
}

void seam(Parts &parts, std::initializer_list<V> points, float width, Color color,
          Finish finish = Finish::Cloth) {
    for (auto point = points.begin()+1; point != points.end(); ++point)
        parts.rod(*(point-1),*point,width*.5f,color,finish,6);
}

// Locate details on the profile instead of floating them in front of the silhouette.
float surface(const vector<Ring> &rings, float exponent, float x, float y, float side = -1) {
    auto height = [y](const Ring &ring) { return ring.y < y; };
    const auto after = std::partition_point(rings.begin(),rings.end(),height);
    const Ring &upper = after == rings.end() ? rings.back() : *after;
    const Ring &lower = after == rings.begin() ? upper : *(after-1);
    const float weight = upper.y == lower.y ? 0 : (y-lower.y)/(upper.y-lower.y);
    const float width = Lerp(lower.radiusX,upper.radiusX,weight);
    const float u = std::min(1.0f,std::abs(x-Lerp(lower.x,upper.x,weight))/width);
    const float contour = std::pow(1-std::pow(u,2/exponent),exponent*.5f);
    return Lerp(lower.z,upper.z,weight)+side*Lerp(lower.radiusZ,upper.radiusZ,weight)*contour;
}

Finish trouserFabric(const Wardrobe &w) {
    return w.jeans ? Finish::Denim : Finish::Cloth;
}

void pelvis(Parts &parts, const Build &b, const Wardrobe &w) {
    const V size = b.pelvis();
    const float x = size.x*.5f, z = size.z*.5f;
    const Finish cloth = trouserFabric(w);
    const vector<Ring> seat{
        {-.079f,x*.58f,z*.66f,0,.005f},{-.059f,x*.86f,z*.91f,0,.009f},
        {-.030f,x,z,0,.008f},{.012f,x*.999f,z*.96f,0,.003f},
        {.040f,x*.935f,z*.91f},{.067f,x*.868f,z*.85f},{.076f,x*.843f,z*.81f}
    };
    parts.loft({},seat,w.pants,cloth,24,.81f);
    const Color leather = w.trainers ? rgb(0x49413b) : blend(w.shoes,rgb(0x342c28),.38f);
    parts.loft({},{{.039f,x*.944f,z*.925f},{.043f,x*.944f,z*.925f},
                   {.064f,x*.887f,z*.88f},{.068f,x*.875f,z*.86f}},
               leather,Finish::Leather,24,.81f);
    const float buckle = surface(seat,.81f,0,.054f)-.005f;
    parts.box({0,.055f,buckle},{.035f,.023f,.008f},rgb(0x7d7770),Finish::Gunmetal,.0025f);
    parts.box({0,.055f,buckle-.0045f},{.022f,.013f,.003f},leather,Finish::Leather,.0015f);
    for (float side : {-1.0f,1.0f}) {
        for (float face : {-1.0f,1.0f}) {
            float loop = side*x*.56f;
            float edge = surface(seat,.81f,loop,.047f,face)+face*.005f;
            parts.box({loop,.053f,edge},{.011f,.034f,.006f},w.pants,cloth,.0015f,ry(side*face*.24f));
        }
        auto back = [&](float u, float y) {
            return V{side*x*u,y,surface(seat,.81f,side*x*u,y,1)+.0018f};
        };
        seam(parts,{back(.23f,.025f),back(.47f,.021f),back(.69f,.026f)},
             .0027f,tint(w.pants,.75f),cloth);
        seam(parts,{back(.30f,.019f),back(.34f,-.010f),back(.54f,-.023f),back(.67f,.020f)},
             .0016f,tint(w.pants,1.18f),cloth);
    }
}

void badge(Parts &parts, const Build &b, Pose frame) {
    const Color holder = rgb(0x343d3a);
    parts.box(frame.pos,{.050f,.063f,.005f},holder,Finish::Bakelite,.002f,frame.rot);
    parts.box(frame.point({0,0,.0029f}),{.044f,.054f,.0016f},rgb(0xbcbeb0),Finish::Paper,.001f,frame.rot);
    parts.box(frame.point({0,.019f,.0040f}),{.043f,.014f,.0009f},rgb(0xf3f3ec),Finish::Paper,0,frame.rot);
    parts.box(frame.point({-.010f,-.0005f,.0040f}),{.015f,.018f,.001f},rgb(0x777e70),Finish::Ink,0,frame.rot);
    parts.froment(frame.at({0,.019f,.0050f}),.038f);
    parts.mark(frame.at({.009f,.001f,.0050f}),{.018f,.0045f},std::to_string(100+trait(b.seed,81)%900),holder,true);
    parts.mark(frame.at({0,-.015f,.0050f}),{.038f,.0052f},"STAFF",rgb(0x353b38),true);
    parts.box(frame.point({0,.032f,0}),{.010f,.013f,.006f},rgb(0x827a69),Finish::Chrome,.0015f,frame.rot);
}

void triangle(Surface &mesh, int a, int b, int c, bool flip = false);
void smooth(Surface &mesh);

void shirt(Parts &parts, const Build &b, const Wardrobe &w) {
    const V size = b.chest();
    const float h = size.y, x = size.x*.5f, z = size.z*.5f;
    const bool jacket = w.outfit == Blazer;
    const bool cardigan = w.outfit == Cardigan;
    const bool layered = jacket || cardigan || w.outfit == Overshirt;
    const bool collared = !(cardigan || w.outfit == Sweater);
    constexpr Finish fabric = Finish::Cloth;
    const Color shadow = tint(w.shirt,.77f), thread = tint(w.shirt,1.16f);
    const float waist = (jacket ? .86f : .78f)+range(b.seed,57,-.055f,.065f);
    const vector<Ring> torso{
        {-.520f*h,x*waist*.95f,z*.82f,0,.001f},{-.482f*h,x*waist,z*.875f,0,.002f},
        {-.414f*h,x*(waist+.03f),z*.89f,0,-.002f},{-.296f*h,x*(waist+.017f),z*.884f,0,.001f},
        {-.113f*h,x*.88f,z*.956f,0,.005f},{.109f*h,x*.958f,z*1.025f,0,.001f},
        {.296f*h,x*1.010f,z,0,.004f},{.401f*h,x*1.006f,z*.911f,0,.009f},
        {.469f*h,x*.84f,z*.747f,0,.009f},{.516f*h,x*.514f,z*.536f,0,.009f},
        {.532f*h,x*.306f,z*.431f,0,.009f}
    };
    parts.loft({},torso,w.shirt,fabric,28,clothExponent);
    if (w.outfit == Sweater || cardigan) {
        const float band = x*std::max(.85f,waist+.02f);
        parts.loft({},{{-.59f*h,band*.96f,z*.948f},{-.579f*h,band,z*.965f},
                       {-.495f*h,band,z*.954f},{-.482f*h,band*.99f,z*.921f},
                       {-.457f*h,band*1.022f,z*.949f},{-.382f*h,band*.95f,z*.849f}},
                   tint(w.shirt,.90f),fabric,24,clothExponent);
    }
    const auto front = [&](float u, float y, float lift = .002f) {
        return V{u,y,surface(torso,clothExponent,u,y)-lift};
    };
    const auto back = [&](float u, float y) {
        return V{u,y,surface(torso,clothExponent,u,y,1)+.0015f};
    };

    const Color collar = jacket ? tint(w.lining,.88f) : tint(w.shirt,1.17f);
    parts.loft({},{{h*.46f,.072f,.053f,0,.008f},{h*.50f,.066f,.052f,0,.008f},
                   {h*.548f,.056f,.048f,0,.008f},{h*.563f,.053f,.045f,0,.008f}},
               collared ? collar : tint(w.shirt,.88f),fabric,20,.85f);
    // Fit folded edges to every change in the chest slope.
    const auto panel = [&](float side, Color cloth, float lift, std::initializer_list<V> cuts) {
        Surface mesh;
        mesh.finish = fabric;
        for (auto [height,left,right] : cuts) {
            const int start = int(mesh.vertices.size());
            for (int i = 0; i <= 4; ++i) {
                const float u = side*Lerp(left,right,i*.25f);
                const float fold = i == 0 ? -.0015f : i == 1 ? .001f : 0;
                V v = front(u,h*height,lift+fold);
                if (height > .516f) v.z = -.039f-lift;
                mesh.vertices.push_back({v,{},tint(cloth,i == 0 ? .68f : i == 1 ? 1.08f : .98f)});
                if (start && i) {
                    const int k = start+i;
                    triangle(mesh,k-6,k-1,k,side < 0);
                    triangle(mesh,k,k-5,k-6,side < 0);
                }
            }
        }
        smooth(mesh);
        parts.surfaces.push_back(std::move(mesh));
    };
    const float opening = w.outfit == Overshirt ? .109f : -.113f;
    if (layered) {
        panel(1,w.lining,.004f,{{opening,-.007f,.007f},{.135f,-.030f,.030f},
              {.296f,-.048f,.048f},{.401f,-.056f,.056f},{.469f,-.059f,.059f},{.516f,-.047f,.047f}});
    }
    for (float side : {-1.f,1.f}) {
        if (layered) {
            if (jacket) {
                panel(side,tint(w.shirt,1.19f),.006f,{{opening,.004f,.007f},{.109f,.023f,.057f},
                      {.296f,.042f,.096f},{.353f,.047f,.080f},{.369f,.050f,.094f},
                      {.401f,.051f,.088f},{.469f,.050f,.070f},{.516f,.039f,.051f}});
            } else {
                panel(side,tint(w.shirt,.83f),.005f,{{opening,.002f,.021f},{.16f,.027f,.045f},
                      {.296f,.044f,.061f},{.401f,.050f,.067f},{.469f,.054f,.071f},{.516f,.042f,.056f}});
            }
        }
        if (collared) {
            panel(side,collar,.009f,{{.293f,.045f,.046f},{.401f,.014f,.064f},
                  {.469f,.007f,.060f},{.516f,.012f,.046f},{.552f,.021f,.043f}});
        }
    }
    if (collared && !w.tie)
        panel(1,tint(w.skin,.78f),.0045f,{{.372f,-.002f,.002f},{.401f,-.011f,.011f},
              {.469f,-.016f,.016f},{.516f,-.020f,.020f},{.566f,-.021f,.021f}});
    if (w.outfit != Sweater) {
        const float buttonStart = w.outfit == Polo ? .070f : -.452f;
        const float buttonEnd = layered ? opening : .365f;
        vector<Ring> placket;
        for (const auto &ring : torso) {
            if (ring.y <= buttonStart*h || ring.y >= buttonEnd*h) continue;
            const V p = front(.003f,ring.y);
            placket.push_back({p.y,.011f,.002f,p.x,p.z});
        }
        const V bottom = front(.003f,buttonStart*h), top = front(.003f,buttonEnd*h);
        placket.insert(placket.begin(),{bottom.y,.011f,.002f,bottom.x,bottom.z});
        placket.push_back({top.y,.011f,.002f,top.x,top.z});
        if (!jacket) parts.loft({},std::move(placket),tint(w.shirt,.83f),fabric,8,.47f);
        for (float y = buttonStart*h+.012f; y < buttonEnd*h; y += jacket ? .082f : .049f) {
            const V p = front(.004f,y,.005f);
            parts.cylinder(p,jacket || cardigan ? .0058f : .0039f,.0026f,
                           jacket ? tint(shadow,.59f) : blend(w.lining,shadow,.19f),
                           Finish::Bakelite,rx(PI*.5f),10);
        }
    }

    if (w.tie) {
        const Color silk = blend(w.accent,rgb(0x483e38),.25f);
        vector<Ring> tie;
        for (auto [f,width] : {Vector2{-.427f,.002f},{-.347f,.019f},{-.260f,.017f},
                               {-.076f,.015f},{.104f,.013f},{.296f,.0095f},{.401f,.0095f}}) {
            const V p = front(.005f*(.32f-f),f*h,.009f);
            tie.push_back({p.y,width,.0049f,p.x,p.z, f*.20f});
        }
        parts.loft({},std::move(tie),silk,Finish::Cloth,16,.54f);
        const V knot = front(0,.428f*h,.011f);
        parts.loft({knot,rx(.63f)},{{-.013f,.009f,.0055f},{.002f,.013f,.008f},{.014f,.009f,.005f}},
                   tint(silk,1.15f),Finish::Cloth,12,.62f);
        for (float f : {-.27f,-.12f,.03f}) {
            const V left = front(-.011f,f*h-.004f,.014f), right = front(.014f,f*h+.004f,.0135f);
            seam(parts,{left,right},.0015f,tint(silk,1.21f));
        }
    }

    const float pocketX = -x*.49f;
    if (w.outfit == Overshirt || w.outfit == Blazer || w.outfit == Oxford) {
        vector<Ring> pocket;
        for (auto [f,width] : {Vector2{-.040f,.011f},{-.011f,.026f},{.166f,.034f},{.18f,.034f}}) {
            const V p = front(pocketX,f*h,.002f);
            pocket.push_back({p.y,width,.0046f,p.x,p.z,-.24f});
        }
        parts.loft({},std::move(pocket),tint(w.shirt,.91f),fabric,12,.49f);
        seam(parts,{front(pocketX-.029f,h*.183f,.004f),front(pocketX,h*.18f,.006f),
                    front(pocketX+.031f,h*.176f,.004f)},.0026f,shadow,fabric);
        if (w.outfit == Overshirt && trait(b.seed,54)%3 == 0) {
            const V pen = front(pocketX+.009f,h*.238f,.010f);
            parts.cylinder(pen,.0032f,.038f,rgb(0x323d49),Finish::Bakelite,rz(-.115f),10);
            seam(parts,{pen+V{-.002f,.013f,-.003f},pen+V{.001f,-.006f,-.005f}},
                 .0016f,rgb(0x8c877a),Finish::Chrome);
        }
    }
    if (w.outfit == Polo && trait(b.seed,55)%3 == 0) {
        const Pose embroidery{front(-x*.49f,h*.18f,.002f),ry(PI+x*.94f)};
        parts.mark(embroidery,{.050f,.006f},"IT WORKS",tint(w.lining,.82f),true);
    }

    const float cardX = w.lanyard ? .019f : x*.56f;
    const V card = front(cardX,w.lanyard ? -.215f*h : .145f*h,w.lanyard ? .014f : .008f);
    if (w.lanyard) {
        const Color cord = blend(w.accent,rgb(0x2d3536),.61f);
        const V clip = card+V{0,.032f,-.003f};
        for (float side : {-1.0f,1.0f}) {
            const V neck{side*.056f,h*.555f,.006f};
            seam(parts,{neck,front(side*.059f,h*.516f,.009f),front(side*.070f,h*.469f,.009f),
                        front(side*.073f,h*.401f,.009f),front(side*.065f,h*.296f,.009f),
                        front(side*.049f,h*.109f,.009f),clip},.0044f,cord,fabric);
            seam(parts,{neck,back(side*.054f,h*.516f),back(side*.047f,h*.49f),back(0,h*.46f)},
                 .0044f,cord,fabric);
        }
    }
    const Q faceOut = compose(ry(PI-cardX*1.9f),rz(w.lanyard ? .075f : -.046f));
    badge(parts,b,{card,faceOut});

    // Back yoke, centre pleat and tuck creases remain legible from the aisle.
    for (float side : {-1.0f,1.0f}) {
        seam(parts,{back(0,.316f*h),back(side*x*.48f,.321f*h),back(side*x*.82f,.351f*h)},
             .0021f,shadow,fabric);
        seam(parts,{back(side*x*.44f,-.442f*h),back(side*x*.63f,-.354f*h),back(side*x*.75f,-.322f*h)},
             .0015f,thread,fabric);
        seam(parts,{front(side*x*.46f,-.431f*h),front(side*x*.60f,-.353f*h),front(side*x*.71f,-.303f*h)},
             .0017f,thread,fabric);
    }
    seam(parts,{back(.008f,h*.312f),back(.010f,h*.11f),back(.015f,-h*.21f)},
         .0022f,shadow,fabric);
}

using Profile = vector<Ring>;

float ramp(float value, float start, float end) {
    return std::clamp((value-start)/(end-start),0.f,1.f);
}

float falloff(float distance, float radius) {
    const float t = std::min(1.f,std::abs(distance)/radius);
    return 1-t*t*(3-2*t);
}

// Fit every feature in the same frame, in millimetres. Positive Z faces the viewer.
struct HeadFit {
    float width, height, depth, jaw, nose, bridge, chin, smile, spacing, mouth, cheek, lid, asymmetry;
    float neckWidth, neckBase, collar;

    explicit HeadFit(const Build &b)
        : width(b.faceWidth), height(.946f*b.faceHeight), depth(range(b.seed,22,.95f,1.02f)),
          jaw(range(b.seed,23,-.12f,.18f)), nose(range(b.seed,24,-5.f,6.f)),
          bridge(range(b.seed,26,-.16f,.24f)), chin(range(b.seed,27,-5.f,6.f)),
          smile(range(b.seed,28,.8f,5.5f)), spacing(range(b.seed,29,-1.7f,2.1f)),
          mouth(range(b.seed,30,-.13f,.19f)), cheek(range(b.seed,31,-3.f,5.f)),
          lid(range(b.seed,32,.45f,1.75f)), asymmetry(range(b.seed,33,-1.3f,1.3f)),
          neckWidth(.042f*b.width), neckBase((.505f-.641f)*b.chest().y-.090f*b.faceHeight),
          collar((.563f-.641f)*b.chest().y-.090f*b.faceHeight) {}

    float neckWeight(V p) const {
        const float t = ramp(p.y,-.056f*height,collar);
        return t*t*(3-2*t);
    }

    V scale(float x, float y, float z) const {
        return {x*.001f*width,(y-2)*.001f*height,-z*.001f*depth};
    }

    V point(float x, float y, float z) const {
        const float u = std::abs(x);
        const float lower = ramp(-y,19,82)*ramp(z,-12,28);
        const float lips = falloff(y+68,23)*falloff(u,39)*ramp(z,66,85);
        const float tip = falloff(y+40,30)*falloff(u,24)*ramp(z,74,96);
        x *= 1+jaw*lower+bridge*tip+mouth*lips;
        x += std::copysign(1.f,x)*spacing*falloff(u-31,29)*falloff(y,32)*ramp(z,40,65);
        z += nose*tip+chin*falloff(y+96,25)*ramp(z,49,82);
        const float fullness = cheek*falloff(u-44,32)*falloff(y+32,28)*ramp(z,19,64);
        z += fullness;
        x += std::copysign(1.f,x)*fullness*.8f;
        const float grin = smile+(x < 0 ? -asymmetry : asymmetry);
        y += grin*falloff(u-23,23)*falloff(y+67,23)*ramp(z,56,85);
        y += .32f*smile*falloff(u-41,25)*falloff(y+28,28)*ramp(z,28,68);
        const float nape = ramp(-y,58,87)*ramp(-z,8,48);
        x *= 1-.13f*nape;
        z += 8*nape;
        y -= lid*falloff(u-31,15)*falloff(y-5,6)*ramp(z,68,80);
        y += .17f*smile*falloff(u-33,16)*falloff(y+5,6)*ramp(z,68,80);
        return scale(x,y,z);
    }
};

void triangle(Surface &mesh, int a, int b, int c, bool flip) {
    if (flip) std::swap(b,c);
    for (int i : {a,b,c}) mesh.indices.push_back(static_cast<unsigned short>(i));
}

void smooth(Surface &mesh) {
    auto &v = mesh.vertices;
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        auto &a = v[mesh.indices[i]], &b = v[mesh.indices[i+1]], &c = v[mesh.indices[i+2]];
        const V normal = Vector3Normalize(Vector3CrossProduct(b.point-a.point,c.point-a.point));
        for (auto *p : {&a,&b,&c}) p->normal = p->normal+normal;
    }
    for (auto &vertex : v) vertex.normal = Vector3Normalize(vertex.normal);
}

Color complexion(const Wardrobe &w, float x, float y, float z) {
    const Color base = blend(w.skin,rgb(0xffdac0),.075f);
    const Color rose = blend(base,rgb(0xb64943),.48f);
    const float cheek = falloff(x-43,27)*falloff(y+26,24)*ramp(z,30,68);
    Color color = blend(base,rose,.48f*cheek);
    if (x > 69 && y < 16) return blend(color,rose,.42f);
    if (z < 24) return color;

    const float socket = falloff(x-31,25)*falloff(y-3,17);
    const float lowerLid = falloff(x-31,18)*falloff(y+8,5);
    const float ridge = falloff(x-32,26)*falloff(y-18,8);
    const float temple = ramp(x,47,72)*falloff(y-6,43);
    color = blend(color,rgb(0x643a39),.25f*socket+.12f*lowerLid);
    color = tint(color,1-.16f*socket+.075f*ridge-.10f*temple+.055f*cheek);
    const float arch = y-4.1f+.018f*(x-32)*(x-32);
    const float lash = falloff(arch,1.8f)*falloff(x-31,19);
    const float fold = falloff(arch-4,2.4f)*falloff(x-32,19);
    color = blend(color,rgb(0x382222),.83f*lash+.23f*fold);
    const float nose = falloff(x,17)*falloff(y+37,16);
    const float bridge = falloff(x,8)*falloff(y+17,28);
    color = blend(color,rose,.34f*nose);
    color = tint(color,1+.08f*bridge-.14f*falloff(x-13,6)*falloff(y+36,17));

    if (w.stubble) {
        const float beard = ramp(-y,49-x*.44f,68-x*.44f)*ramp(x,12,30);
        const float upper = falloff(y+59,8)*falloff(x,27);
        const float density = std::max({beard,upper,ramp(-y,78,88)})*ramp(z,24,55);
        color = blend(color,tint(w.hairColor,.68f),.34f*density);
    }
    if (x < 32 && y < -49 && y > -88 && z > 74) {
        const float line = y+68-.055f*std::max(0.f,x-8);
        const float lip = ramp(x,26,18)*ramp(std::abs(line),10-.19f*x,4-.1f*x);
        color = blend(color,tint(rose,line > 0 ? .74f : .98f),lip);
        const float corners = falloff(x-23,7)*falloff(y+67,4);
        const float gloss = falloff(line+4,3)*falloff(x,15);
        color = tint(color,1-.64f*falloff(line,1.65f)*ramp(x,25,18)-.22f*corners+.13f*gloss);
    }
    const float nostril = falloff(x-9,6)*falloff(y+45,4)*ramp(z,103,94);
    return tint(color,1-.76f*nostril-.12f*falloff(y+49,6)*falloff(x,18));
}

void skin(Parts &parts, const HeadFit &fit, const Wardrobe &w) {
    Surface mesh;
    mesh.finish = Finish::Skin;
    // The last point is the centre of the cut cap. Its fan gives the ordered edge of each strip.
    constexpr int cap = std::size(anatomy::points)-1;
    constexpr int rows = 6;
    constexpr auto rim = [] {
        std::array<bool,cap> cut{};
        for (auto [a,b,c] : anatomy::triangles)
            if (c == cap) cut[a] = cut[b] = true;
        return cut;
    }();
    mesh.vertices.reserve(2*cap+26*rows);
    mesh.indices.reserve(6*std::size(anatomy::triangles)+26*rows*6);
    std::array<int,cap> mirrored{};
    for (int side : {1,-1}) {
        for (int i = 0; i < cap; ++i) {
            const auto &[a,b,c] = anatomy::points[i];
            if (side < 0 && !a) continue;
            const float x = a*.1f, y = b*.1f, z = c*.1f;
            V p = fit.point(side*x,y,z);
            const Color color = complexion(w,x,y,z);
            mirrored[i] = int(mesh.vertices.size());
            if (!rim[i]) {
                const float weight = fit.neckWeight(p)*ramp(z,20,-16);
                mesh.vertices.push_back({p,{},color,weight});
                continue;
            }

            // Preserve the chin overhang. Start the throat below it and round the occipital slope.
            const float u = side*x/37.f, v = (z+12.4f)/34.6f;
            const float throat = std::max(0.f,v);
            p = fit.scale(39*u,-100-12*throat,36*v-13+8*throat*throat);
            mesh.vertices.push_back({p,{},color,fit.neckWeight(p)});
            const V base{fit.neckWidth*u,fit.neckBase,.014f-.038f*v};
            const V control{.034f*fit.width*u,Lerp(p.y,base.y,.5f-.38f*throat),.013f-.030f*v};
            for (int row = 1; row <= rows; ++row) {
                const float t = float(row)/rows;
                const V q = Vector3Lerp(Vector3Lerp(p,control,t),Vector3Lerp(control,base,t),t);
                mesh.vertices.push_back({q,{},tint(color,1-.08f*t),fit.neckWeight(q)});
            }
        }
        for (auto [a,b,c] : anatomy::triangles) {
            if (c != cap) {
                triangle(mesh,mirrored[a],mirrored[b],mirrored[c],side > 0);
                continue;
            }
            for (int row = 0; row < rows; ++row) {
                const int left = mirrored[a]+row, right = mirrored[b]+row;
                triangle(mesh,left,right,right+1,side > 0);
                triangle(mesh,right+1,left+1,left,side > 0);
            }
        }
    }
    smooth(mesh);
    parts.surfaces.push_back(std::move(mesh));
}

void eye(Parts &parts, const HeadFit &fit, const Wardrobe &w, float side) {
    Surface mesh;
    mesh.finish = Finish::Enamel;
    constexpr int steps = 24;
    constexpr Color pupil = rgb(0x171516);
    const auto cornea = [&](float x, float y) {
        return fit.point(side*(31+x)+.48f*fit.asymmetry,y-.35f,85.4f-.18f*x-.026f*(x*x+y*y));
    };
    mesh.vertices.push_back({cornea(0,0),{},pupil});
    for (float radius : {2.65f,3.05f,4.35f,5.35f,5.95f,6.45f,10.f,17.f}) {
        const int start = int(mesh.vertices.size());
        for (int i = 0; i < steps; ++i) {
            const float a = 2*PI*i/steps, y = std::sin(a);
            const float fiber = std::sin(i*4.3f+fit.nose)*.12f;
            const float shade = 1-.34f*ramp(radius*y,0,4)-.12f*ramp(-radius*y,2,6);
            Color color = radius < 3 ? pupil : radius < 5.5f ? tint(w.eyes,(1.17f+fiber-.16f*y)*shade) :
                          radius < 6 ? tint(w.eyes,.45f) : tint(rgb(0xd6c9bf),shade*(1-.017f*radius));
            mesh.vertices.push_back({cornea(radius*std::cos(a),radius*y),{},color});
            const int j = start+i, k = start+(i+1)%steps;
            if (start == 1) triangle(mesh,0,j,k,side > 0);
            else {
                triangle(mesh,j-steps,j,k,side > 0);
                triangle(mesh,k,k-steps,j-steps,side > 0);
            }
        }
    }
    smooth(mesh);
    parts.surfaces.push_back(std::move(mesh));
    parts.ball(cornea(-side*2,1.6f),{.0017f,.0017f,.0016f},rgb(0xfffaf0),Finish::Enamel,identity,6);
    // The upper lid margin follows the original mesh from the tear duct to the outer corner.
    constexpr int rim[] = {48,45,43,39,2,3,6,9,10,13,14,16};
    Surface lashes;
    lashes.finish = Finish::Matte;
    for (int i = 0; i < int(std::size(rim)); ++i) {
        const auto &[x,y,z] = anatomy::points[rim[i]];
        const float span = falloff(i-6,6);
        const V p = fit.point(side*x*.1f,y*.1f,z*.1f);
        const V lower = p+V{0,-.00015f,-.00038f};
        const V upper = p+V{side*.00038f,.00012f+.00083f*span,-.00055f};
        lashes.vertices.push_back({lower,{},blend(w.skin,rgb(0x301e1a),.35f+.62f*span)});
        lashes.vertices.push_back({upper,{},blend(w.skin,rgb(0x382723),.20f+.42f*span)});
        if (i) {
            triangle(lashes,2*i-2,2*i,2*i+1,side > 0);
            triangle(lashes,2*i+1,2*i-1,2*i-2,side > 0);
        }
    }
    smooth(lashes);
    parts.surfaces.push_back(std::move(lashes));
    if (w.earrings)
        parts.ball(fit.point(side*74,-42,3),{.005f,.005f,.005f},rgb(0xbfa075),Finish::Chrome,identity,8);
}

void brow(Parts &parts, const HeadFit &fit, const Wardrobe &w, const Build &b, float side) {
    const float thickness = range(b.seed,34,1.9f,3.55f);
    const float lift = range(b.seed,35,-1.7f,1.8f)+side*fit.asymmetry*.45f;
    const float arch = range(b.seed,36,2.4f,5.f);
    const Color root = blend(tint(w.hairColor,.70f),rgb(0x382723),.38f);
    Surface mesh;
    mesh.finish = Finish::Matte;
    constexpr int steps = 22;
    for (int i = 0; i <= steps; ++i) {
        const float t = float(i)/steps, x = 12.5f+43*t;
        const float y = 14.5f+lift+arch*std::sin(t*PI)-3.4f*t*t+.9f*t;
        const float width = thickness*std::min({.44f+6*t,1.f,1.88f-1.82f*t});
        for (int j : {-2,-1,0,1,2}) {
            const V point = fit.point(side*(x+.36f*j),y+j*width*.5f,88);
            const float edge = .10f*j*j;
            mesh.vertices.push_back({point,{},blend(root,w.skin,edge+.22f*falloff(t,.16f))});
        }
        if (!i) continue;
        for (int j : {0,1,2,3}) {
            const int k = i*5+j;
            triangle(mesh,k-5,k,k+1,side > 0);
            triangle(mesh,k+1,k-4,k-5,side > 0);
        }
    }

    // Conform the tapered strip to the actual forehead, including the temple's steep slope.
    const auto &skin = parts.surfaces.front();
    for (size_t i = 0; i < skin.indices.size(); i += 3) {
        const V a = skin.vertices[skin.indices[i]].point;
        if (a.z > -.047f || a.x*side < -.002f || a.y < -.021f || a.y > .048f) continue;
        const V u = skin.vertices[skin.indices[i+1]].point-a;
        const V v = skin.vertices[skin.indices[i+2]].point-a;
        const float area = u.x*v.y-u.y*v.x;
        if (area >= -1e-10f) continue;
        for (auto &vertex : mesh.vertices) {
            const V d = vertex.point-a;
            const float s = (d.x*v.y-d.y*v.x)/area;
            const float t = (u.x*d.y-u.y*d.x)/area;
            if (s >= 0 && t >= 0 && s+t <= 1)
                vertex.point.z = a.z+u.z*s+v.z*t-.00085f;
        }
    }
    smooth(mesh);
    parts.surfaces.push_back(std::move(mesh));
}
float scalpRadius(float angle, float elevation) {
    const float u = std::min(18.f,std::abs(angle)/10), v = std::clamp(elevation/10+4,0.f,13.f);
    const int i = std::min(17,int(u)), j = std::min(12,int(v));
    const auto row = [&](int k) {
        return Lerp(anatomy::scalp[k][i],anatomy::scalp[k][i+1],u-i);
    };
    return .1f*Lerp(row(j),row(j+1),v-j);
}

void hair(Parts &parts, const HeadFit &fit, const Build &b, const Wardrobe &w) {
    // Azimuth starts between the brows. The narrow dip in front of each ear forms a sideburn.
    constexpr float line[] = {33,34,35,34,30,24,20,12,-9,9,10,7,-9,-22,-29,-33,-35,-36,-37};
    const bool bob = w.hair == Bob, curls = w.hair == Curls, swept = w.hair == SidePart;
    const bool tied = w.hair == Bun, thin = w.hair == Receding;
    const float direction = trait(b.seed,41)%2 ? 1.f : -1.f;
    const float wave = range(b.seed,42,0,2*PI);
    const float lift = range(b.seed,43,-3.f,4.f);
    const float ends = range(b.seed,44,-102.f,-76.f);
    const float volume = curls ? 15.f : bob || swept ? 11.f : thin ? 4.5f : 7.f;
    const float part = direction*(bob ? 9 : 27);
    const float sweep = direction*(swept ? 48 : bob ? 24 : curls ? 14 : tied ? 4 : 19);
    const Color warmth = blend(w.hairColor,rgb(0xe9ba8d),.065f);
    constexpr int steps = 108, rows = 17;
    Surface mesh;
    mesh.finish = Finish::Matte;
    mesh.vertices.reserve(steps*rows+1);
    mesh.indices.reserve(steps*(rows*6-3));
    for (int i = 0; i < steps; ++i) {
        const float angle = 360.f*i/steps-180, u = std::abs(angle), a = angle*DEG2RAD;
        const int n = std::min(17,int(u/10));
        const float front = falloff(u,91), temple = falloff(u-73,15);
        const float back = ramp(u,110,170);
        const float parting = falloff(angle-part,10);
        const float fringe = falloff(angle+23*direction,57);
        const float tuft = std::sin(a*17+wave+1.3f*std::sin(a*5));
        const float strand = std::sin(a*41+wave+.6f*std::cos(a*13));
        const float lock = .69f*tuft+.31f*strand;
        float edge = Lerp(line[n],line[n+1],u/10-n)+lift*front;
        edge += (thin ? 9*front+13*falloff(u-41,34) : 0);
        if (swept || bob) edge += 4*parting-(swept ? 14 : 9)*fringe;
        if (curls) edge -= 7*front;
        if (tied) edge += 3*front;
        edge += (curls ? 3.2f : swept || bob ? 2.4f : 1.2f)*lock+.48f*strand;
        edge += 12*falloff(u-80,6)-13*temple;
        for (int j = 0; j < rows; ++j) {
            const float t = j <= 1 ? 0 : (j-1)/float(rows-1);
            const float crown = ramp(t,.68f,1);
            const float flow = std::sin(t*PI*.86f);
            const float kink = std::sin(12*a+wave+12*t);
            const float turn = sweep*(.26f+.74f*front)*flow + (tied ? 26*std::sin(a)*t : 0);
            const float azimuth = angle+turn+(curls ? 4 : 1.2f)*kink*flow;
            const float longitude = azimuth*DEG2RAD;
            const float elevation = Lerp(edge,90,t)-(j ? 0 : 4+2*strand);
            const float p = elevation*DEG2RAD;
            const float ridge = lock+.26f*std::sin(a*24+wave+6*t);
            const float curl = std::sin(14*a+wave+9*t)*std::cos(24*t+2*std::sin(9*a));
            const float quiff = (swept ? 14 : bob ? 8 : 3)*fringe*falloff(t-.24f,.39f);
            float bulk = volume+(thin ? .8f : 1.65f)*ridge+quiff;
            if (curls) bulk += 5.7f*curl+2.4f*kink;
            if (swept || bob) bulk -= parting*7*falloff(t,.81f);
            if (tied) {
                const float distance = std::hypot((180-u)*.85f,elevation-31);
                const float knot = falloff(std::max(0.f,distance-9),15);
                bulk += knot*(38-.025f*distance*distance+2*std::sin(18*a+18*t));
            }
            const float fade = ramp(t,0,.26f);
            bulk *= 1-(.52f*temple+.24f*back)*(1-fade);
            bulk = Lerp(bulk,volume,crown);
            bulk = Lerp(1.1f+.48f*strand,bulk,ramp(t,0,swept || curls ? .14f : .23f));
            if (!j) bulk = -3;
            const float radius = scalpRadius(std::remainder(azimuth,360.f),elevation)+bulk;
            float x = radius*std::cos(p)*std::sin(longitude);
            float y = radius*std::sin(p);
            float z = radius*std::cos(p)*std::cos(longitude);
            if (bob && j < 9) {
                const float skirt = ramp(u,45,73)*ramp(j,9,1);
                const float reach = 90+3*lock+3*std::sin(a*8+9*t)+13*falloff(j-4,3);
                x = Lerp(x,reach*std::sin(a),skirt);
                z = Lerp(z,(reach+15)*std::cos(a),skirt);
                y = Lerp(y,ends+4*lock+8*std::cos(3*a+wave)+10*std::cos(a),skirt);
                // Keep the drape outside the helix, then turn the ends in under the jaw.
                const float ear = falloff(std::max(0.f,std::abs(z+10)-17),35)*falloff(std::max(0.f,std::abs(y+6)-21),37);
                x += std::copysign(std::max(0.f,92+lock-std::abs(x))*ear,x);
                if (!j) {
                    y += 32*skirt;
                    x *= 1-.37f*skirt;
                    z *= 1-.44f*skirt;
                }
            }
            const float streak = .13f*ridge+.09f*strand+.07f*std::sin(7*a+4*t)+.16f*curl*curls;
            const float shade = Lerp(.60f,1.f,ramp(t,0,.17f))+
                                (streak-.38f*parting*(swept || bob))*(1-crown);
            Color color = tint(warmth,std::max(.29f,shade));
            if (j < 2 && !bob) color = blend(color,w.skin,(j ? .09f : .76f)*(1-back));
            mesh.vertices.push_back({fit.scale(x,y,z),{},color});
            const int k = i*rows+j, next = (i+1)%steps*rows+j;
            if (j) {
                triangle(mesh,k-1,k,next);
                triangle(mesh,next,next-1,k-1);
            }
            if (j == rows-1) triangle(mesh,k,steps*rows,next);
        }
    }
    mesh.vertices.push_back({fit.scale(0,119.6f+volume,0),{},warmth});
    smooth(mesh);

    // Follow the same comb lines as the cut. Lift only the middle of a lock from its roots.
    Surface strands;
    strands.finish = Finish::Matte;
    for (int i = 0; i < steps; ++i) {
        const int start = int(strands.vertices.size());
        const int first = i%3 ? 1 : 3+int(trait(b.seed,100+i)%5);
        const int length = 6+int(trait(b.seed,300+i)%4);
        const bool loose = i%7 == 1;
        const float height = loose ? .0034f : .00145f;
        const float width = loose ? .087f : range(b.seed,500+i,.105f,.25f);
        const float shade = range(b.seed,700+i,.8f,1.23f);
        const float offset = range(b.seed,900+i,.27f,.73f);
        for (int j = 0; j <= length; ++j) {
            const float t = float(j)/length;
            const float shape = std::sin(PI*t);
            const int row = std::min(rows-1,first+j);
            const auto &left = mesh.vertices[i*rows+row];
            const auto &right = mesh.vertices[(i+1)%steps*rows+row];
            for (float side : {-1.f,1.f}) {
                const float u = offset+width*side*(.04f+.96f*shape)+.09f*std::sin(6*t+i);
                const V normal = Vector3Normalize(Vector3Lerp(left.normal,right.normal,u));
                V point = Vector3Lerp(left.point,right.point,u)+normal*(height*shape+.00026f);
                if (!j && first == 1 && (!bob || std::abs(i-steps/2) < 13)) {
                    point.y -= range(b.seed,1100+i,.002f,.008f);
                    point.x -= direction*range(b.seed,1300+i,.001f,.004f);
                }
                const Color color = blend(left.color,tint(warmth,shade*(.69f+.38f*shape+.085f*side)),.68f);
                strands.vertices.push_back({point,normal,color});
            }
            if (j) {
                const int k = start+2*j;
                triangle(strands,k-2,k,k+1);
                triangle(strands,k+1,k-1,k-2);
            }
        }
    }
    // Short, overlapping locks break the front contour. Sink each root into its own comb line.
    for (int i = 36; i <= 72; i += 2) {
        const int start = int(strands.vertices.size());
        const float angle = 360.f*i/steps-180;
        if (bob && std::abs(angle) >= 44) continue;
        const float fringe = falloff(angle+23*direction,57);
        const float length = range(b.seed,1500+i,1,6)+(swept || bob ? 5*fringe : 0);
        const float slant = (swept ? 1.2f : bob ? .72f : .35f)*direction;
        const float width = range(b.seed,1700+i,.0007f,.0024f);
        const auto &base = mesh.vertices[i*rows+1];
        const auto &root = mesh.vertices[i*rows+3];
        const V outward = Vector3Normalize(base.point);
        const V across = Vector3Normalize(Vector3CrossProduct(outward,up));
        const float end = angle-.65f*length*slant;
        const float elevation = std::atan2(base.point.y/fit.height+.002f,
            std::hypot(base.point.x/fit.width,base.point.z/fit.depth))*RAD2DEG-.58f*length;
        const float radius = scalpRadius(end,elevation)+1.2f;
        const float r = radius*std::cos(elevation*DEG2RAD);
        const V tip = fit.scale(r*std::sin(end*DEG2RAD),radius*std::sin(elevation*DEG2RAD),r*std::cos(end*DEG2RAD));
        const V mid = base.point+outward*(swept ? .006f : .003f)-up*.003f;
        for (int j = 0; j <= 7; ++j) {
            const float t = float(j)/7;
            const V point = Vector3Lerp(Vector3Lerp(tip,mid,t),Vector3Lerp(mid,root.point,t),t);
            const float arch = std::sin(PI*t);
            for (float side : {-1.f,1.f}) {
                const V p = point+across*(width*side*(.04f+arch));
                const V normal = Vector3Normalize(outward+across*(side*.32f));
                strands.vertices.push_back({p,normal,tint(warmth,.61f+.23f*arch+.07f*side)});
            }
            if (j) {
                const int k = start+2*j;
                triangle(strands,k-2,k,k+1);
                triangle(strands,k+1,k-1,k-2);
            }
        }
    }
    parts.surfaces.push_back(std::move(mesh));
    parts.surfaces.push_back(std::move(strands));
}

void glasses(Parts &parts, const HeadFit &fit, const Build &b) {
    const bool wire = trait(b.seed,25)%2 == 0;
    const Color ink = wire ? rgb(0x786d5e) : rgb(0x332d2c);
    const Finish finish = wire ? Finish::Gunmetal : Finish::Bakelite;
    const float width = wire ? .0017f : .0029f;
    for (float side : {-1.f,1.f}) {
        const auto glass = [&](float x, float y) {
            return fit.point(side*x,y,104-.17f*x);
        };
        const float top = wire ? 15 : 12;
        const V a = glass(11,7), hinge = glass(60,8);
        seam(parts,{a,glass(17,top),glass(36,top+1),glass(54,top),hinge,glass(56,-8),
                    glass(47,-15),glass(27,-16),glass(16,-12),glass(11,-4),a},width,ink,finish);
        seam(parts,{hinge,fit.point(side*73,6,63),fit.point(side*76,4,6),
                    fit.point(side*69,-11,-17)},width,ink,finish);
    }
    seam(parts,{fit.point(-11,7,102),fit.point(0,9,103),fit.point(11,7,102)},width,ink,finish);
}

void face(Parts &parts, const Build &b, const Wardrobe &w) {
    const HeadFit fit(b);
    skin(parts,fit,w);
    // Close the inside of the lips along the same smile, behind the vermilion border.
    Surface mouth;
    mouth.finish = Finish::Matte;
    for (int i = 0; i <= 16; ++i) {
        const float x = 3.f*(i-8);
        for (float y : {-72.f,-63.f})
            mouth.vertices.push_back({fit.point(x,y,94-.017f*x*x),{},rgb(0x371b1b)});
        if (i) {
            triangle(mouth,2*i-2,2*i+1,2*i);
            triangle(mouth,2*i+1,2*i-2,2*i-1);
        }
    }
    smooth(mouth);
    parts.surfaces.push_back(std::move(mouth));
    for (float side : {-1.f,1.f}) {
        eye(parts,fit,w,side);
        brow(parts,fit,w,b,side);
    }
    hair(parts,fit,b,w);
    if (w.glasses) glasses(parts,fit,b);
}

#include "staff_hand.hpp"

void hand(Parts &parts, const Build &b, const Wardrobe &w, float wrist, float side) {
    parts.surfaces.push_back(staffHand(wrist,side,b.width,w.skin));
}

void arms(Parts &upper, Parts &lower, const Build &b, const Wardrobe &w, float side) {
    const V a = b.upperArm(), f = b.forearm();
    const float ax = .5f*a.x, az = .5f*a.z, fx = .5f*f.x, fz = .5f*f.z;
    const bool shortSleeves = w.outfit == Polo;
    constexpr Finish cloth = Finish::Cloth;
    const float hem = -.18f*a.y;
    const float elbow = -.5f*a.y;
    Profile sleeve;
    if (shortSleeves) {
        sleeve = {{hem-.009f,ax*.829f,az*.845f,0,-.004f},
                  {hem-.005f,ax*.874f,az*.885f,0,-.004f},
                  {hem+.009f,ax*.898f,az*.909f,0,-.005f}};
    } else {
        sleeve = {{elbow+.026f,ax*.767f,az*.786f,0,-.004f},
                  {elbow+.040f,ax*.81f,az*.82f,0,-.006f},
                  {elbow+.067f,ax*.85f,az*.88f,0,-.006f}};
    }
    sleeve.insert(sleeve.end(),{{a.y*.062f,ax*.90f,az*.94f,0,-.006f},
                                {a.y*.268f,ax*.979f,az,0,-.004f},
                                {a.y*.430f,ax*.976f,az*.98f,-side*.005f},
                                {a.y*.549f,ax*.80f,az*.84f,-side*.015f,.001f},
                                {a.y*.594f,ax*.53f,az*.56f,-side*.019f,.002f},
                                {a.y*.616f,ax*.23f,az*.26f,-side*.022f,.002f},
                                {a.y*.621f,ax*.07f,az*.08f,-side*.023f,.002f}});
    upper.loft({},std::move(sleeve),w.shirt,cloth,22,.84f);
    if (shortSleeves) {
        upper.loft({},{{hem-.010f,ax*.868f,az*.88f,0,-.004f},
                       {hem-.005f,ax*.89f,az*.899f,0,-.004f},
                       {hem+.006f,ax*.909f,az*.921f,0,-.005f}},
                   tint(w.shirt,.76f),cloth,20,.84f);
        upper.loft({},{{-.42f*a.y,ax*.70f,az*.73f,0,-.004f},
                       {-.25f*a.y,ax*.75f,az*.79f,0,-.006f},{-.12f*a.y,ax*.81f,az*.83f,0,-.005f}},
                   w.skin,Finish::Skin,20,.9f);
    } else {
        seam(upper,{{side*ax*.74f,-a.y*.16f,az*.43f},{side*ax*.80f,a.y*.06f,az*.48f},
                    {side*ax*.85f,a.y*.26f,az*.49f}},.00125f,tint(w.shirt,.87f),cloth);
    }

    const float wrist = -f.y*.5f;
    Profile forearm{{wrist+.023f,fx*.64f,fz*.67f,0,-.001f},
                   {wrist+.027f,fx*.706f,fz*.74f,0,-.002f},
                   {wrist+.043f,fx*.735f,fz*.78f,0,-.004f},
                   {wrist+.052f,fx*.713f,fz*.753f,0,-.004f},
                   {-.092f*f.y,fx*.81f,fz*.87f,0,-.005f},
                   {f.y*.13f,fx*.99f,fz,0,-.003f},
                   {f.y*.278f,fx,fz*1.02f,side*.002f,.002f},
                   {f.y*.342f,fx*.94f,fz*.967f,side*.001f,.004f},
                   {f.y*.404f,fx*.964f,fz,0,.003f}};
    if (w.rolledSleeves) {
        const auto cuff = forearm.begin()+5;
        lower.loft({},Profile(forearm.begin(),cuff+1),w.skin,Finish::Skin,22,.85f);
        Profile rolled(cuff,forearm.end());
        rolled.front().radiusX *= 1.032f;
        rolled.front().radiusZ *= 1.025f;
        rolled.insert(rolled.begin()+1,{cuff->y+.007f,fx*1.065f,fz*1.068f,0,-.002f});
        lower.loft({},std::move(rolled),w.shirt,cloth,22,.85f);
    } else {
        lower.loft({},std::move(forearm),shortSleeves ? w.skin : w.shirt,
                   shortSleeves ? Finish::Skin : cloth,22,.85f);
    }
    joinContours(shortSleeves ? upper.lofts.back() : upper.lofts.front(),a.y,lower.lofts.back(),f.y);
    if (!shortSleeves && !w.rolledSleeves) {
        lower.loft({},{{wrist+.022f,fx*.66f,fz*.69f,0,-.001f},
                       {wrist+.025f,fx*.73f,fz*.757f,0,-.002f},
                       {wrist+.047f,fx*.76f,fz*.794f,0,-.004f},
                       {wrist+.052f,fx*.723f,fz*.77f,0,-.004f}},
                   tint(w.shirt,.85f),cloth,16,.85f);
    }
    if (!shortSleeves && !w.rolledSleeves && w.outfit != Sweater && w.outfit != Cardigan) {
        lower.ball({side*fx*.62f,wrist+.040f,fz*.54f},{.0055f,.0060f,.0035f},
                   tint(w.lining,.70f),Finish::Bakelite,ry(side*.62f),8);
    }
    hand(lower,b,w,wrist,side);
    if (w.watch && side < 0) {
        lower.loft({},{{wrist+.003f,fx*.525f,fz*.46f},{wrist+.008f,fx*.557f,fz*.507f},
                       {wrist+.018f,fx*.553f,fz*.51f}},rgb(0x3b342b),Finish::Leather,16,.73f);
        lower.box({0,wrist+.011f,fz*.49f},{.024f,.017f,.006f},rgb(0x827e73),Finish::Gunmetal,.0025f);
        lower.box({0,wrist+.011f,fz*.58f},{.017f,.012f,.003f},rgb(0x57615b),Finish::Bakelite,.0018f);
    }
}

void shoe(Parts &parts, const Wardrobe &w, float ankle, float side) {
    const float floor = ankle-floorToAnkle;
    const float x = soleSize.x*.5f, z = soleSize.z*.5f;
    const Color midsole = w.trainers ? rgb(0xbdb9ac) : sole;
    parts.loft({},{{floor,x*.91f,z*.95f,side*.001f,soleCentreZ},
                   {floor+.004f,x,z,side*.001f,soleCentreZ},
                   {floor+.0065f,x,z,side*.001f,soleCentreZ}},
               sole,Finish::Rubber,24,.56f);
    parts.loft({},{{floor+.006f,x*.995f,z,side*.001f,soleCentreZ},
                   {floor+.013f,x*.993f,z*.995f,side*.001f,soleCentreZ},
                   {floor+.021f,x*.91f,z*.97f,side*.001f,soleCentreZ}},
               midsole,Finish::Rubber,24,.56f);
    const Color upper = w.shoes;
    const Finish finish = w.trainers ? Finish::Canvas : Finish::Leather;
    parts.loft({},{{floor+.012f,x*.90f,z*.944f,side*.001f,-.039f},
                   {floor+.019f,x*.955f,z*.945f,side*.001f,-.039f},
                   {floor+.031f,x*.925f,z*.91f,side*.001f,-.036f},
                   {floor+.041f,x*.84f,z*.868f,side*.002f,-.028f},
                   {floor+.052f,x*.72f,z*.68f,side*.003f,-.010f},
                   {floor+.063f,x*.63f,z*.49f,side*.003f,.006f},
                   {floor+.074f,x*.62f,z*.43f,side*.003f,.008f}},
               upper,finish,26,.67f);
    const Color welt = tint(upper,w.trainers ? .81f : 1.17f);
    seam(parts,{{-.040f,floor+.022f,-.088f},{-.031f,floor+.022f,-.130f},
                {-.013f,floor+.022f,-.145f},{.014f,floor+.022f,-.145f},
                {.034f,floor+.022f,-.126f},{.043f,floor+.022f,-.078f}},.0019f,welt,finish);
    const V tip{side*.003f,floor+.054f,-.053f};
    if (!w.trainers && (w.outfit == Blazer || w.outfit == Cardigan)) {
        parts.box(tip,{.066f,.006f,.023f},tint(upper,1.11f),finish,.0025f,rx(-.24f));
    } else {
        for (int i = 0; i < 3; ++i) {
            const V step = tip+V{0,.009f-float(i)*.0046f,.011f-float(i)*.012f};
            seam(parts,{step+V{-.023f,0,0},step+V{-.005f,.0028f,-.004f},step+V{.022f,0,-.003f}},
                 .0022f,w.trainers ? rgb(0xc9c7bc) : tint(upper,1.45f),Finish::Cloth);
        }
    }
    seam(parts,{{-.024f,floor+.032f,.061f},{0,floor+.034f,.071f},{.025f,floor+.031f,.062f}},
         .00145f,welt,finish);
}

void legs(Parts &upper, Parts &lower, const Build &b, const Wardrobe &w, float side) {
    const V t = b.thigh(), s = b.shin();
    const float tx = t.x*.5f, tz = t.z*.5f, sx = s.x*.5f, sz = s.z*.5f;
    const Finish cloth = trouserFabric(w);
    const Profile thigh{
        {-.422f*t.y,tx*.704f,tz*.726f,0,-.004f},
        {-.333f*t.y,tx*.726f,tz*.76f,0,-.002f},{-.164f*t.y,tx*.778f,tz*.81f,0,.001f},
        {.091f*t.y,tx*.905f,tz*.933f,side*.004f,.002f},{.302f*t.y,tx*.986f,tz,side*.003f,.003f},
        {.459f*t.y,tx*.983f,tz*.99f,0,.001f},{.571f*t.y,tx*.799f,tz*.84f,-side*.005f,-.003f}
    };
    upper.loft({},thigh,w.pants,cloth,24,.79f);
    auto pleat = [&](float u, float y) { return V{u,y,surface(thigh,.79f,u,y)-.0013f}; };
    seam(upper,{pleat(side*tx*.68f,t.y*.42f),pleat(side*tx*.73f,t.y*.20f),
                pleat(side*tx*.64f,-t.y*.05f),pleat(side*tx*.53f,-t.y*.42f)},
         .0018f,tint(w.pants,.80f),cloth);
    seam(upper,{pleat(side*tx*.21f,t.y*.37f),pleat(side*tx*.36f,t.y*.26f),
                pleat(side*tx*.48f,t.y*.19f)},.0024f,tint(w.pants,1.16f),cloth);

    const float ankle = -s.y*.5f;
    const Profile shin{
        {ankle+.003f,sx*.72f,sz*.76f,0,.004f},{ankle+.019f,sx*.79f,sz*.82f,0,-.001f},
        {ankle+.040f,sx*.781f,sz*.79f,0,.002f},{-.294f*s.y,sx*.756f,sz*.788f,side*.001f,.004f},
        {-.125f*s.y,sx*.83f,sz*.874f,side*.001f,.006f},{.101f*s.y,sx*.924f,sz*.995f,side*.002f,.008f},
        {.27f*s.y,sx*.971f,sz*.944f,0,.005f},{.363f*s.y,sx*.91f,sz*.91f,0,.001f},
        {.428f*s.y,sx*.974f,sz*.971f,0,-.002f}
    };
    lower.loft({},shin,w.pants,cloth,24,.78f);
    joinContours(upper.lofts.front(),t.y,lower.lofts.back(),s.y);
    auto fold = [&](float u, float y) { return V{u,y,surface(shin,.78f,u,y)-.0014f}; };
    seam(lower,{fold(-side*sx*.52f,.362f*s.y),fold(0,.349f*s.y),fold(side*sx*.63f,.394f*s.y)},
         .0028f,tint(w.pants,.82f),cloth);
    seam(lower,{fold(side*sx*.59f,.315f*s.y),fold(side*sx*.20f,.30f*s.y),
                fold(-side*sx*.25f,.323f*s.y)},.0019f,tint(w.pants,1.17f),cloth);
    seam(lower,{fold(side*sx*.55f,ankle+.017f),fold(0,ankle+.022f),fold(-side*sx*.48f,ankle+.020f)},
         .0019f,tint(w.pants,.78f),cloth);
    lower.loft({},{{ankle-.007f,.033f,.038f},{ankle+.010f,.0335f,.039f},{ankle+.034f,.035f,.04f}},
               rgb(0x323138),Finish::Cloth,16,.82f);
}

Q rotationFromAxes(V x, V y, V z) {
    const Matrix frame{
        x.x,y.x,z.x,0,
        x.y,y.y,z.y,0,
        x.z,y.z,z.z,0,
        0,0,0,1
    };
    return QuaternionNormalize(QuaternionFromMatrix(frame));
}

// Keep local +Y at the proximal joint and preserve the roll of the shoe and palm.
Pose limb(V proximal, V distal, V across = {1,0,0}) {
    const V y = Vector3Normalize(proximal-distal);
    const V z = Vector3Normalize(Vector3CrossProduct(across,y));
    const V x = Vector3CrossProduct(y,z);
    return {(proximal+distal)*.5f,rotationFromAxes(x,y,z)};
}

V handGrip(Pose upper, Pose lower) {
    // Both arms share one scale. Recover the wrist from the two bone centres.
    const V chord = rotate(upper.rot,up)*(upperArmLength/forearmLength)+rotate(lower.rot,up);
    const float halfLength = -Vector3DotProduct(chord,lower.pos-upper.pos)/Vector3LengthSqr(chord);
    return lower.point({0,-std::clamp(halfLength,.11f,.15f)-.040f,-.009f});
}

struct Joints {
    V middle, end;
};

Joints bend(V start, V goal, V pole, float upper, float lower) {
    const V delta = goal-start;
    const V axis = Vector3Normalize(delta);
    const V bendAxis = Vector3Normalize(pole-axis*Vector3DotProduct(pole,axis));
    const float distance = std::clamp(Vector3Length(delta),std::abs(upper-lower)+.002f,upper+lower-.002f);
    const float along = (upper*upper-lower*lower+distance*distance)/(2*distance);
    const float arc = std::sqrt(std::max(0.0f,upper*upper-along*along));
    return {start+axis*along+bendAxis*arc,start+axis*distance};
}

float ease(float start, float end, float phase) {
    const float t = std::clamp((phase-start)/(end-start),0.f,1.f);
    return t*t*(3-2*t);
}

struct Action {
    V left, right;
    float spine, headPitch, headYaw;
};

Action work(Duty duty, float t, float phase) {
    switch (duty) {
        case Duty::Working: {
            const float read = std::clamp(4*std::sin(t*.91f+phase)-2.9f,0.f,1.f);
            const float beat = std::sin(t*16.f+phase);
            const float row = .017f*std::sin(t*3.6f+phase);
            const float lift = .029f*(1-read);
            const float contact = keyTop-.010f;
            return {{-.067f+.022f*std::sin(t*3.1f+phase),contact+lift*std::max(0.f,beat),-.469f+row},
                    {.065f+.022f*std::sin(t*2.7f+phase),contact+lift*std::max(0.f,-beat),-.47f-row},
                    .114f-.108f*read,-.175f+.225f*read+.06f*std::sin(t*1.7f+phase),
                    .082f*std::sin(t*1.1f+phase)-.32f*read};
        }
        case Duty::Retrying:
            return {{-.117f,.779f+.006f*std::sin(t*8.6f),-.395f},
                    {.306f+.016f*std::sin(t*3.4f),.789f+.005f*std::sin(t*8.8f+phase),-.426f+.017f*std::sin(t*2.1f)},
                    .116f,-.049f,.103f+.038f*std::sin(t*1.6f+phase)};
        case Duty::Testing:
            return {{-.150f,.760f,-.328f},{.245f,.846f,-.277f},
                    -.072f,.064f+.032f*std::sin(t*1.15f+phase),-.09f};
        case Duty::Permission:
            return {{},{},-.044f,-.017f+.024f*std::sin(t*1.7f+phase),-.022f};
        case Duty::Question:
            return {{-.119f,.764f,-.304f},{},.034f,.062f+.035f*std::sin(t*2.1f+phase),-.071f};
        case Duty::Failed:
            return {{-.131f,.734f,-.273f},{.131f,.746f,-.279f},
                    .226f,-.364f+.027f*std::sin(t*1.1f+phase),.122f};
        case Duty::Interrupted:
            return {{-.173f,.651f,-.185f},{.166f,.660f,-.180f},
                    -.081f,-.172f,.240f+.072f*std::sin(t*.72f+phase)};
        case Duty::Standby:
            return {{},{},-.043f,-.384f+.040f*std::sin(t*.9f+phase),
                    .091f*std::sin(t*.58f+phase)};
    }
    return {};
}

} // namespace

Parts makeStaffProp(StaffProp prop) {
    Parts parts;
    constexpr Color ink = rgb(0x39464d);
    constexpr Color paper = rgb(0xeeeae0);
    if (prop == StaffProp::RequestClipboard) {
        constexpr Color shell = rgb(0x536166);
        parts.box({0,0,0},{.270f,.308f,.007f},shell,Finish::Bakelite,.003f);
        parts.box({0,-.006f,.0050f},{.239f,.278f,.0036f},rgb(0xd0cec1),Finish::Paper,.001f,rz(.023f));
        parts.box({0,-.007f,.0070f},{.237f,.275f,.0026f},paper,Finish::Paper,.0009f);
        parts.box({0,.135f,.0080f},{.094f,.026f,.009f},rgb(0x777e81),Finish::Brushed,.0035f);
        parts.rod({-.041f,.124f,.015f},{.041f,.124f,.015f},.0018f,rgb(0xb9c0bf),Finish::Chrome,8);
        for (float x : {-.032f,.032f})
            parts.cylinder({x,.139f,.013f},.0036f,.0019f,rgb(0xbac0be),Finish::Chrome,rx(PI*.5f),8);
        parts.mark({{0,.095f,.009f}},{.210f,.016f},"AUTORISATION",ink);
        parts.mark({{0,.071f,.009f}},{.207f,.008f},"DEMANDE EN ATTENTE",rgb(0x6a5237),true);
        for (float y : {.037f,.014f,-.009f,-.033f}) {
            parts.box({-.091f,y,.0090f},{.010f,.010f,.001f},ink,Finish::Ink);
            parts.box({-.091f,y,.0097f},{.007f,.007f,.0009f},paper,Finish::Paper);
            parts.box({.005f,y,.0090f},{.154f,.0019f,.001f},rgb(0x7d8480),Finish::Ink);
        }
        parts.mark({{0,-.110f,.009f}},{.201f,.008f},"VISA REQUIS",ink,true);
        parts.mark({{0,.010f,-.004f},ry(PI)},{.190f,.013f},"DEMANDES",rgb(0xe4e3d7),true);
    } else {
        for (float side : {-1.0f,1.0f}) {
            const Pose leaf{{side*.0665f,0,-.003f},ry(side*.069f)};
            parts.box(leaf.pos,{.134f,.188f,.004f},rgb(0xcecabf),Finish::Paper,.001f,leaf.rot);
            parts.box(leaf.point({0,.002f,.002f}),{.132f,.184f,.0018f},paper,Finish::Paper,.0006f,leaf.rot);
            parts.mark(leaf.at({0,.066f,.0037f}),{.120f,.015f},side < 0 ? "LA PAUSE" : "TECH",ink);
            parts.mark(leaf.at({0,.041f,.0037f}),{.119f,.008f},
                       side < 0 ? "BULLETIN DU BUREAU" : "LE BUILD EST VERT",ink,true);
            for (int line = 0; line < 6; ++line) {
                const float y = .015f-.014f*line;
                for (float column : {-.028f,.030f}) {
                    const float width = .041f+.005f*float((line+int(column > 0))%3);
                    parts.box(leaf.point({column,y,.0033f}),{width,.0016f,.0009f},
                              rgb(0x88918e),Finish::Ink,0,leaf.rot);
                }
            }
        }
        parts.rod({0,-.090f,-.001f},{0,.091f,-.001f},.0012f,rgb(0xb8b8ac),Finish::Paper,6);
    }
    return parts;
}

std::optional<StaffPropPlacement> staffPropPose(const Skeleton &bones, Duty duty, bool fallen) {
    if (fallen || (duty != Duty::Permission && duty != Duty::Standby)) return std::nullopt;
    const bool request = duty == Duty::Permission;
    const V left = handGrip(bones[LArm],bones[LForearm]);
    const V right = handGrip(bones[RArm],bones[RForearm]);
    const V across = request ? left-right : right-left;
    const float width = Vector3LengthSqr(across);
    if (!(width > .065f*.065f && width < .54f*.54f)) return std::nullopt;
    const V x = Vector3Normalize(across);
    const V tilt = rotate(bones[Chest].rot,request ? V{0,.96f,.27f} : V{0,.80f,-.60f});
    const V z = Vector3Normalize(Vector3CrossProduct(x,tilt));
    if (!(Vector3LengthSqr(z) > .9f)) return std::nullopt;
    const V y = Vector3CrossProduct(z,x);
    const V centre = (left+right)*.5f+y*(request ? .087f : .048f)+z*.005f;
    return StaffPropPlacement{request ? StaffProp::RequestClipboard : StaffProp::Report,
                              {centre,rotationFromAxes(x,y,z)}};
}

Staff makeStaff(const Person &p) {
    const Build b(p);
    const Wardrobe w = clothes(b.seed);
    Staff staff;
    staff.sizes = {b.pelvis(),b.chest(),b.head(),b.upperArm(),b.forearm(),b.upperArm(),b.forearm(),
                   b.thigh(),b.shin(),b.thigh(),b.shin()};
    const float h=b.chest().y;
    staff.bind({0,.075f+h*.468f,.001f},{0,h*.641f+.090f*b.faceHeight,-.006f},
               {b.chest().x*.467f,h*.351f,0},{b.pelvis().x*.278f,0,-.002f});
    pelvis(staff.body[Hips],b,w);
    shirt(staff.body[Chest],b,w);
    face(staff.body[Head],b,w);
    arms(staff.body[LArm],staff.body[LForearm],b,w,-1);
    arms(staff.body[RArm],staff.body[RForearm],b,w,1);
    legs(staff.body[LThigh],staff.body[LShin],b,w,-1);
    legs(staff.body[RThigh],staff.body[RShin],b,w,1);
    shoe(staff.body[LeftShoe],w,0,-1);
    shoe(staff.body[RightShoe],w,0,1);
    return staff;
}

float chairTravel(float stand) {
    return .35f*ease(.15f,.72f,stand);
}

static Skeleton poseFor(const Build &b, Duty duty, Pose seat, double time, float stand, float look,
                        float flinch, float walk, float motion) {
    const float t = float(time);
    const float phase = range(b.seed,29,0,2*PI);
    const float rise = std::clamp(stand,0.0f,1.0f);
    const float recoil = std::clamp(flinch,0.0f,1.0f);
    const float yaw = std::clamp(look,-1.23f,1.23f);
    const float transfer = ease(.09f,.43f,rise);
    const float push = ease(.32f,.94f,rise);
    const float upright = ease(.48f,1,rise);
    const float transition = transfer*(1-upright);
    const float release = ease(0,.35f,rise);
    const bool question = duty == Duty::Question;
    const bool request = duty == Duty::Permission;
    const bool reading = duty == Duty::Standby;
    const bool carry = request || reading;
    const float stride = .174f*motion*rise*rise;
    const float gait = walk*PI/.41f;
    const float step = std::sin(gait)*motion;
    const float breath = std::sin(t*2.1f+phase);
    const float thigh = b.thigh().y;
    const float shin = b.shin().y;
    const float riseHeight = thigh+shin+floorToAnkle-.020f;
    const Action action = work(duty,t,phase);
    Skeleton pose;

    pose[Hips] = {{-.014f*step, Lerp(.490f+pelvisHalfHeight+.005f,riseHeight,push)
                                  + .006f*step*step,
                   -.106f*transfer-(standingReach-.106f)*push+.027f*recoil},ry(.043f*step)};
    const float lean = Lerp(action.spine,.018f,transfer)+.385f*transition-.18f*recoil;
    const float turn = yaw*.17f+action.headYaw*.24f+.069f*step*rise;
    const Q chestRotation = compose(ry(turn),compose(rx(-lean+.010f*breath),rz(-.024f*step*rise+.080f*recoil)));
    const float height = b.chest().y;
    const V waist = pose[Hips].point({0,.075f,.001f});
    pose[Chest] = {waist+rotate(chestRotation,{0,height*.468f,0}),chestRotation};
    const Pose neck = pose[Chest].at({0,height*.641f,.002f});
    const float pitch = Lerp(action.headPitch,reading ? -.24f : -.035f,transfer)*(1-motion);
    const Q headRotation = compose(ry(yaw*.83f+action.headYaw),
                                   compose(rx(pitch+lean*.75f+.15f*recoil),
                                           rz(.029f*std::sin(t*.8f+phase)-.095f*recoil)));
    pose[Head] = neck.at({0,.090f*b.faceHeight,-.008f},headRotation);

    for (bool right : {false,true}) {
        const float side = right ? 1.0f : -1.0f;
        const V hip = pose[Hips].point({side*b.pelvis().x*.278f,0,-.002f});
        const float swing = std::max(0.0f,side*std::cos(gait));
        const float plant = right ? ease(.07f,.32f,rise) : ease(0,.25f,rise);
        const float lift = .030f*4*plant*(1-plant)+stride*.32f*swing*swing;
        const V ankle{side*b.pelvis().x*.310f,floorToAnkle+lift,
                      Lerp(-.365f,-.235f,plant)-side*stride*step};
        const Joints leg = bend(hip,ankle,front,thigh,shin);
        pose[right ? RThigh : LThigh] = limb(hip,leg.middle);
        pose[right ? RShin : LShin] = limb(leg.middle,leg.end);

        const V shoulder = pose[Chest].point({side*b.chest().x*.467f,height*.351f,0});
        const V sittingWrist = right ? action.right : action.left;
        const V standingWrist = shoulder+V{side*.055f,-.484f*b.height,-.074f+side*stride*step};
        const V brace{side*.226f,.752f+.033f*transition,-.355f};
        V wrist = Vector3Lerp(Vector3Lerp(sittingWrist,brace,release),standingWrist,push);
        wrist.y += .089f*4*release*(1-release);
        if (question && right) {
            const float wave = std::sin(t*2.1f+phase);
            wrist = shoulder+rotate(chestRotation,{.235f+.019f*wave,.264f+.019f*wave,
                                                  -.066f+.023f*std::cos(t*2.2f+phase)});
        }
        if (carry) {
            const float hold = request ? .151f : .138f;
            const float gripHeight = (request ? -.006f : -.111f)+.007f*breath;
            const float gripDepth = (request ? -.192f-.054f*upright : -.177f)-.110f*transition;
            V centre = pose[Chest].point({0,gripHeight,gripDepth});
            // Hold the sheet above the desk as the shoulders pass over the knees.
            centre.y = std::max(centre.y,.879f+.025f*transition);
            const V spread = rotate(chestRotation,{hold,0,0});
            wrist = centre+spread*side;
        }
        const float reach = (duty == Duty::Working || duty == Duty::Retrying) ? 1-release : 0;
        const float typing = duty == Duty::Working ? reach : 0;
        const float support = carry || (question && right) ? 0 : release*(1-push);
        wrist += (carry ? V{0,.052f,.055f} : V{side*.095f,.127f,.060f}*(1-support))*recoil;
        const V elbowPole{side*(right && question ? .86f : Lerp(.41f,.68f,reach)),
                          Lerp(-.81f,-.46f,reach)+.58f*typing+.85f*support,carry ? .37f : .23f+.72f*support};
        // Aim the rigid fingers at the key tops, then recover the wrist along the same axis.
        Joints arm = bend(shoulder,wrist,elbowPole,b.upperArm().y,b.forearm().y+.082f*typing);
        if (typing > 0) arm.end = arm.middle+Vector3Normalize(arm.end-arm.middle)*b.forearm().y;
        // The signalling upper arm approaches the lateral axis, so use a different roll reference.
        const V across = question && right ? rotate(chestRotation,{.34f,0,.94f}) : V{1,0,0};
        pose[right ? RArm : LArm] = limb(shoulder,arm.middle,across);
        // A tucked clipboard can bring the forearm parallel to the shoulder line.
        pose[right ? RForearm : LForearm] = limb(arm.middle,arm.end,{1,0,carry ? -side : 0.f});
    }
    for (auto &bone : pose) bone = seat*bone;
    return pose;
}

Skeleton standingPose(const Person &p,Pose anchor,double time) {
    return poseFor(Build(p),Duty::Working,anchor,time,1,0,0,0,0);
}

Skeleton animate(const Person &p, Pose seat, double time, float stand, float look, float flinch,
                 float walk, float motion) {
    return poseFor(Build(p),p.duty,seat,time,stand,look,flinch,walk,motion);
}

} // namespace office
