#include "scene.hpp"
#include "cart.hpp"
#include "mug.hpp"

#include <iterator>

namespace office {
namespace {

constexpr Color ivory = rgb(0xe4ddca);
constexpr Color gray = rgb(0x929794);
constexpr Color charcoal = rgb(0x353b3b);
constexpr Color rubber = rgb(0x272b2c);
constexpr Color silver = rgb(0xb9c2c3);
constexpr Color orange = rgb(0xe96b26);
constexpr Color teal = rgb(0x398b85);
constexpr Color paper = rgb(0xf4eee0);

using F = Finish;

// Leave openings in the mesh so a cup, cage or seat reads from above.
void ring(Parts &p, V centre, float x, float z, float thickness, Color color,
          Finish finish, int sides = 16, Q tilt = identity) {
    const Pose frame{centre,tilt};
    const auto point = [&](int i) {
        const float angle = 2*PI*i/sides;
        return frame.point({x*std::cos(angle),0,z*std::sin(angle)});
    };
    for (int i = 0; i < sides; ++i) {
        p.rod(point(i),point(i+1),thickness,color,finish,6);
    }
}

void chair(Parts &p) {
    constexpr Color fabric = rgb(0x424e53);
    p.cylinder({0,-.339f,0},.025f,.197f,charcoal,F::Gunmetal);
    p.cylinder({0,-.202f,0},.014f,.093f,silver,F::Chrome);
    p.cylinder({0,-.414f,0},.042f,.052f,charcoal,F::Plastic);
    for (int i = 0; i < 5; ++i) {
        const Q turn = ry(2*PI*i/5);
        const Pose leg{{},turn};
        p.box(leg.point({0,-.428f,.159f}),{.031f,.019f,.273f},charcoal,F::Plastic,.005f,
              compose(turn,rx(.123f)));
        p.loft(leg.at({},rx(PI/2)),{
            {.025f,.026f,.017f,0,.411f},{.090f,.022f,.016f,0,.418f},
            {.265f,.015f,.012f,0,.441f},{.302f,.014f,.011f,0,.446f},
            {.309f,.009f,.009f,0,.447f}},charcoal,F::Plastic,16,.47f);
        p.cylinder(leg.point({0,-.458f,.295f}),.011f,.032f,charcoal,F::Metal);
        p.box(leg.point({0,-.478f,.288f}),{.018f,.029f,.032f},rubber,F::Plastic,.005f,turn);
        for (float side : {-1.f,1.f}) {
            const Q axle = compose(turn,rz(PI/2));
            p.cylinder(leg.point({side*.015f,-.488f,.283f}),.027f,.013f,rubber,F::Rubber,axle,24);
            p.cylinder(leg.point({side*.022f,-.488f,.283f}),.019f,.002f,charcoal,F::Plastic,axle,24);
            p.cylinder(leg.point({side*.023f,-.488f,.283f}),.005f,.002f,gray,F::Brushed,axle);
        }
    }
    // Jolt builds the seat collider from the pan and the core of each upholstered panel.
    p.box({0,-.145f,.018f},{.18f,.051f,.23f},rubber,F::Metal,.009f);
    p.box({0,-.112f,-.009f},{.447f,.017f,.405f},charcoal,F::Plastic,.008f);
    p.box({0,-.081f,-.009f},{.423f,.052f,.378f},fabric,F::Cloth,.021f);
    p.loft({},{{-.108f,.223f,.205f,0,-.009f},{-.099f,.239f,.221f,0,-.009f},
               {-.067f,.238f,.222f,0,-.009f},{-.053f,.228f,.21f,0,-.007f},
               {-.048f,.198f,.184f}},fabric,F::Cloth,40,.43f);
    p.box({0,-.134f,.157f},{.063f,.022f,.197f},charcoal,F::Metal,.006f);
    p.box({0,-.006f,.241f},{.06f,.274f,.021f},charcoal,F::Metal,.007f,rx(-.07f));
    p.box({0,.245f,.224f},{.366f,.484f,.021f},rubber,F::Plastic,.009f,rx(.14f));
    p.loft({},{{-.01f,.152f,.012f,0,.199f},{.009f,.199f,.021f,0,.192f},
               {.104f,.218f,.026f,0,.194f},{.263f,.222f,.021f,0,.227f},
               {.47f,.211f,.019f,0,.257f},{.499f,.192f,.016f,0,.262f},
               {.511f,.138f,.012f,0,.264f}},fabric,F::Cloth,40,.48f);
    for (float side : {-1.f,1.f}) {
        const float x = side*.267f;
        p.box({side*.199f,-.128f,.042f},{.155f,.016f,.042f},charcoal,F::Metal,.005f);
        p.box({x,-.052f,.042f},{.019f,.161f,.041f},charcoal,F::Plastic,.005f);
        p.box({x,.054f,.042f},{.013f,.083f,.029f},gray,F::Brushed,.003f);
        p.box({x,.101f,-.01f},{.054f,.018f,.236f},rubber,F::Rubber,.008f);
        p.box({x,.087f,.039f},{.035f,.011f,.095f},charcoal,F::Plastic,.004f);
        p.rod({side*.167f,.096f,.216f},{0,.09f,.237f},.009f,charcoal,F::Plastic);
    }
    p.rod({.079f,-.15f,-.017f},{.245f,-.161f,-.052f},.004f,silver,F::Brushed);
    p.box({.245f,-.162f,-.058f},{.029f,.011f,.055f},charcoal,F::Plastic,.005f);
}

void cardboard(Parts &p) {
    p.box({0,0,0},{0.48f,0.34f,0.36f},rgb(0xb18a57),F::Paper,0.004f);
    p.box({0,0.170f,0},{0.065f,0.004f,0.362f},rgb(0xd0a76e),F::Paper);
    for (float z : {-0.181f,0.181f}) {
        p.box({0,0.103f,z},{0.065f,0.134f,0.003f},rgb(0xd0a76e),F::Paper);
    }
    p.box({0.109f,0.051f,0.182f},{0.146f,0.095f,0.003f},paper,F::Paper);
    for (int i = 0; i < 11; ++i) {
        p.box({0.059f+i*0.008f,0.036f,0.184f},{i%3 == 0 ? 0.004f : 0.002f,0.032f,0.001f},
              charcoal,F::Paper);
    }
    for (float x : {-0.181f,-0.123f}) {
        p.box({x,-0.078f,0.181f},{0.010f,0.056f,0.002f},charcoal,F::Paper);
        p.box({x-0.010f,-0.055f,0.181f},{0.009f,0.027f,0.002f},charcoal,F::Paper,0,rz(-PI/4));
        p.box({x+0.010f,-0.055f,0.181f},{0.009f,0.027f,0.002f},charcoal,F::Paper,0,rz(PI/4));
    }
}

void cone(Parts &p) {
    p.box({0,-0.276f,0},{0.36f,0.048f,0.36f},rubber,F::Rubber,0.016f);
    p.cylinder({0,-0.238f,0},0.147f,0.029f,orange,F::Plastic,identity,20,0.91f);
    struct Band { float bottom, top, radius, upper; Color color; };
    const Band bands[] = {
        {-0.225f,-0.018f,0.134f,0.091f,orange},
        {-0.018f,0.049f,0.091f,0.077f,ivory},
        {0.049f,0.105f,0.077f,0.066f,orange},
        {0.105f,0.171f,0.066f,0.052f,ivory},
        {0.171f,0.294f,0.052f,0.026f,orange}
    };
    for (const Band &band : bands) {
        p.cylinder({0,(band.bottom+band.top)*0.5f,0},band.radius,band.top-band.bottom,
                   band.color,F::Plastic,identity,20,band.upper/band.radius);
    }
    p.cylinder({0,0.294f,0},0.020f,0.002f,rgb(0x8c3d25),F::Rubber);
}

void soda(Parts &p) {
    const Color red = rgb(0xa83238);
    p.cylinder({0,-0.056f,0},0.028f,0.008f,silver,F::Brushed,identity,20,1.14f);
    p.cylinder({0,-0.006f,0},0.032f,0.094f,red,F::Metal,identity,20);
    p.cylinder({0,0.046f,0},0.032f,0.010f,red,F::Metal,identity,20,0.86f);
    p.cylinder({0,0.052f,0},0.028f,0.005f,silver,F::Brushed,identity,20);
    ring(p,{0,0.054f,0},0.026f,0.026f,0.002f,silver,F::Metal,16);
    p.ball({0,0.054f,0.015f},{0.016f,0.0015f,0.012f},charcoal,F::Metal);
    ring(p,{0,0.057f,-0.005f},0.0055f,0.011f,0.0016f,silver,F::Brushed,8);
    for (int i = 0; i < 5; ++i) {
        const float angle = (i-2)*0.19f;
        p.box({0.032f*std::sin(angle),-0.002f+0.006f*i,0.032f*std::cos(angle)},
              {0.008f,0.022f,0.0015f},paper,F::Metal,0,compose(ry(angle),rz(-0.43f)));
    }
}

void plane(Parts &p) {
    for (float side : {-1.0f,1.0f}) {
        // A three-sided cylinder gives each thin wing a folded edge and a sharp nose.
        const Q fold = rz(side*0.095f);
        const Q sweep = ry(PI/2+side*0.225f);
        p.cylinder({side*0.040f,0.006f,0.023f},0.18f,0.0015f,
                   side < 0 ? paper : ivory,F::Paper,compose(fold,sweep),3);
        p.pieces.back().size = {0.360f,0.0015f,0.094f};
        p.rod({side*0.003f,0.005f,-0.132f},{side*0.024f,0.006f,0.112f},
              0.0007f,rgb(0xd6cbb3),F::Paper,5);
    }
    p.box({0,0,0.012f},{0.004f,0.023f,0.278f},rgb(0xd6cbb3),F::Paper,0,rx(-0.07f));
    p.rod({0,0.008f,-0.151f},{0,0.009f,0.140f},0.0016f,paper,F::Paper,5);
}

void plant(Parts &p) {
    constexpr Color glaze = rgb(0xdcd9ce);
    p.cylinder({0,-.215f,0},.068f,.006f,gray,F::Rubber,identity,32);
    p.loft({},{{-.213f,.068f,.068f},{-.209f,.077f,.077f},{-.202f,.08f,.08f},
               {-.071f,.092f,.092f},{-.066f,.091f,.091f}},glaze,F::Ceramic,40,1);
    p.cylinder({0,-.066f,0},.086f,.002f,rgb(0x473b32),F::Stone,identity,40);
    ring(p,{0,-.065f,0},.089f,.089f,.003f,glaze,F::Ceramic,40);
    constexpr Color leaves[] = {rgb(0x365f43),rgb(0x588053),rgb(0x47724b),rgb(0x396749)};
    for (int i = 0; i < 15; ++i) {
        const Q turn = ry(2.4f*i);
        const float spread = .062f-.008f*(i/5)+.004f*(i%3);
        const float height = .011f+.05f*(i/5)+.012f*(i%4);
        const V joint = rotate(turn,{0,height,spread});
        const V root = rotate(turn,{0,-.068f,.018f});
        const V bend = rotate(turn,{0,height*.33f-.037f,spread*.51f});
        p.rod(root,bend,.0023f,leaves[i%4],F::Grass,8,.78f);
        p.rod(bend,joint,.0018f,leaves[i%4],F::Grass,8,.62f);
        const Pose leaf{joint,compose(turn,rx(1.37f-.38f*(i/5)+.07f*(i%3)))};
        p.loft(leaf,{{0,.004f,.001f},{.018f,.023f,.002f,0,-.006f},
                     {.047f,.029f,.0024f,.004f,-.009f,.09f},
                     {.078f,.017f,.0015f,.007f,-.002f,.17f},
                     {.104f,.0009f,.0005f,.009f,.014f,.24f}},leaves[i%4],F::Grass,12,1);
        p.rod(joint,leaf.point({.004f,.047f,-.011f}),.00085f,rgb(0x81a066),F::Grass,6,.46f);
    }
}

void cooler(Parts &p) {
    constexpr Color white = rgb(0xe4e7e5);
    p.box({0,-.61f,0},{.315f,.035f,.329f},rubber,F::Plastic,.005f);
    p.loft({},{{-.597f,.155f,.165f},{-.589f,.161f,.171f},{-.067f,.161f,.171f},
               {-.061f,.158f,.168f}},white,F::Enamel,32,.21f);
    p.box({0,.057f,-.062f},{.322f,.239f,.218f},white,F::Plastic,.011f);
    for (float x : {-.146f,.146f})
        p.box({x,.054f,.104f},{.03f,.23f,.128f},white,F::Plastic,.009f);
    p.box({0,.048f,.047f},{.266f,.225f,.012f},charcoal,F::Plastic,.004f);
    p.box({0,-.053f,.126f},{.254f,.017f,.14f},charcoal,F::Plastic,.005f);
    for (int i = -10; i <= 10; ++i)
        p.box({.011f*i,-.044f,.124f},{.006f,.002f,.105f},silver,F::Brushed);
    for (float x : {-.051f,.051f}) {
        p.rod({x,.119f,.05f},{x,.119f,.13f},.011f,white,F::Plastic);
        p.cylinder({x,.101f,.129f},.008f,.041f,silver,F::Chrome);
        p.cylinder({x,.08f,.129f},.006f,.002f,rubber,F::Rubber);
        p.box({x,.135f,.132f},{.023f,.009f,.056f},x < 0 ? orange : teal,F::Plastic,.004f,rx(.16f));
    }
    p.box({0,.19f,0},{.326f,.058f,.346f},white,F::Plastic,.009f);
    for (int i = -1; i <= 1; ++i)
        p.cylinder({.012f*i,.19f,.174f},.002f,.002f,i ? gray : teal,F::Light,rx(PI/2));
    p.cylinder({0,.22f,0},.083f,.013f,charcoal,F::Plastic,identity,32);
    p.cylinder({0,.237f,0},.035f,.03f,teal,F::Plastic,identity,24);
    p.loft({},{{.249f,.032f,.032f},{.26f,.059f,.059f},{.285f,.119f,.119f},
               {.31f,.134f,.134f},{.603f,.134f,.134f},{.618f,.129f,.129f},
               {.627f,.113f,.113f}},rgb(0x82b9ce,122),F::Glass,40,1);
    p.cylinder({0,.397f,0},.131f,.176f,rgb(0x61adc8,152),F::Water,identity,40);
    for (float y : {.326f,.354f,.546f,.574f})
        ring(p,{0,y,0},.134f,.134f,.003f,rgb(0xa4d2d7,180),F::Glass,40);
}

void vending(Parts &p) {
    constexpr Color door = rgb(0x343b40);
    p.box({0,.028f,-.075f},{.90f,1.744f,.666f},charcoal,F::Enamel,.009f);
    p.box({0,.026f,.27f},{.894f,1.732f,.038f},rubber,F::Metal,.004f);
    p.box({-.096f,.217f,.29f},{.59f,1.14f,.014f},rgb(0x1d2326),F::Metal);
    for (float x : {-.414f,.222f})
        p.box({x,.217f,.343f},{.048f,1.14f,.114f},door,F::Enamel,.004f);
    p.box({0,.838f,.343f},{.894f,.105f,.114f},door,F::Enamel,.005f);
    p.box({0,-.595f,.343f},{.894f,.486f,.114f},door,F::Enamel,.005f);
    p.box({.346f,.217f,.343f},{.2f,1.14f,.114f},door,F::Enamel,.005f);
    constexpr Color cans[] = {rgb(0xbc5c49),rgb(0xd1a85d),rgb(0x658b96),rgb(0x527f63)};
    for (int row = 0; row < 6; ++row) {
        const float y = .68f-row*.179f;
        p.box({-.096f,y-.067f,.344f},{.585f,.014f,.093f},gray,F::Brushed,.002f);
        for (int col = 0; col < 6; ++col) {
            const float x = -.336f+col*.096f;
            p.loft({{x,y,.34f}},{{-.06f,.028f,.028f},{-.055f,.033f,.033f},
                   {.046f,.033f,.033f},{.055f,.028f,.028f}},cans[(col+2*row)%4],F::Enamel,20,1);
            p.cylinder({x,y+.056f,.34f},.028f,.003f,silver,F::Brushed,identity,20);
            p.box({x,y-.067f,.391f},{.033f,.01f,.001f},paper,F::Paper);
        }
        p.rod({-.39f,y-.031f,.38f},{.2f,y-.031f,.38f},.0025f,silver,F::Chrome);
    }
    p.box({-.096f,.217f,.395f},{.592f,1.14f,.005f},rgb(0xacc7d0,42),F::Glass);
    p.box({-.096f,-.564f,.4f},{.572f,.192f,.008f},rubber,F::Plastic,.003f);
    p.box({-.096f,-.553f,.404f},{.54f,.146f,.004f},gray,F::Brushed,.002f);
    p.rod({-.357f,-.622f,.406f},{.165f,-.622f,.406f},.004f,silver,F::Chrome);
    for (int i = 0; i < 6; ++i)
        p.box({-.096f,-.737f-i*.012f,.4f},{.54f,.005f,.002f},rubber,F::Plastic);
    p.box({.344f,.339f,.4f},{.147f,.55f,.009f},rubber,F::Plastic,.004f);
    p.box({.344f,.536f,.405f},{.109f,.052f,.002f},rgb(0x789493),F::Glass);
    p.box({.344f,.43f,.405f},{.07f,.033f,.004f},silver,F::Brushed,.002f);
    p.box({.344f,.43f,.407f},{.033f,.004f,.001f},rubber,F::Rubber);
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 3; ++col)
            p.box({.344f+(col-1)*.03f,.349f-row*.029f,.406f},{.022f,.019f,.007f},
                  row == 3 && col == 2 ? teal : silver,F::Brushed,.003f);
    }
    p.box({.344f,.136f,.406f},{.079f,.037f,.006f},charcoal,F::Plastic,.003f);
    for (float x : {-.357f,.357f})
        for (float z : {-.322f,.322f})
            p.cylinder({x,-.876f,z},.03f,.068f,rubber,F::Rubber);
}

void toilet(Parts &p) {
    constexpr Color ceramic = rgb(0xededeb);
    constexpr Color seat = rgb(0xf7f7f4);
    p.loft({},{{-.417f,.112f,.176f,0,-.048f},{-.407f,.116f,.18f,0,-.048f},
               {-.31f,.099f,.166f,0,-.056f},{-.227f,.104f,.176f,0,-.04f},
               {-.194f,.123f,.201f,0,.006f},{-.156f,.152f,.229f,0,.067f},
               {-.083f,.179f,.242f,0,.109f},{-.026f,.18f,.242f,0,.11f},
               {-.019f,.176f,.239f,0,.11f}},ceramic,F::Ceramic,48,.84f);
    p.box({0,-.082f,-.197f},{.29f,.126f,.287f},ceramic,F::Ceramic,.018f);
    p.cylinder({0,-.224f,-.235f},.052f,.235f,ceramic,F::Plastic,rx(PI/2),24);
    p.cylinder({0,-.224f,-.337f},.058f,.035f,gray,F::Rubber,rx(PI/2),24);
    p.loft({},{{-.021f,.164f,.213f,0,.12f},{-.018f,.155f,.206f,0,.12f}},
           rgb(0x899899),F::Ceramic,48,1);
    p.loft({},{{-.018f,.113f,.161f,0,.124f},{-.017f,.112f,.16f,0,.124f}},
           rgb(0xb9d3d8,211),F::Water,48,1);
    // Each half follows the inner and outer ellipses, including the solid ends beyond the opening.
    for (float side : {-1.f,1.f}) {
        vector<Ring> sections;
        for (int i = -32; i <= 32; ++i) {
            const float z = .2239f*std::sin(PI*i/64);
            const float outer = .175f*std::sqrt(1-z*z/(.224f*.224f));
            const float inner = .129f*std::sqrt(std::max(0.f,1-z*z/(.178f*.178f)));
            sections.push_back({z,(outer-inner)*.5f,.008f,side*(outer+inner)*.5f});
        }
        p.loft({{0,.002f,.119f},rx(PI/2)},std::move(sections),seat,F::Plastic,20,.43f);
    }
    for (float x : {-.08f,.08f}) {
        p.cylinder({x,-.009f,-.102f},.016f,.02f,silver,F::Chrome);
        p.box({x,.002f,-.091f},{.033f,.014f,.055f},seat,F::Plastic,.005f);
    }
    p.loft({},{{-.021f,.158f,.082f,0,-.251f},{-.009f,.168f,.09f,0,-.251f},
               {.378f,.193f,.099f,0,-.251f},{.386f,.192f,.098f,0,-.251f}},
           ceramic,F::Ceramic,40,.34f);
    p.loft({},{{.386f,.196f,.103f,0,-.251f},{.398f,.196f,.103f,0,-.251f},
               {.41f,.185f,.095f,0,-.251f}},ceramic,F::Ceramic,40,.33f);
    p.cylinder({0,.412f,-.251f},.029f,.005f,silver,F::Chrome,identity,32);
    for (float x : {-.012f,.012f})
        p.cylinder({x,.415f,-.251f},.011f,.003f,gray,F::Brushed,identity,20);
}

void beachBall(Parts &p) {
    constexpr Color colors[] = {paper,orange,teal,rgb(0xedbc4b),rgb(0xd46052),paper};
    constexpr float radius = 0.218f;
    const Q tilt = compose(rz(0.69f),rx(0.27f));
    for (int i = 0; i < 18; ++i) {
        const float lower = -PI/2+PI*i/18;
        const float upper = -PI/2+PI*(i+1)/18;
        const float lowY = radius*std::sin(lower);
        const float highY = radius*std::sin(upper);
        const float lowR = std::max(0.0f,radius*std::cos(lower));
        const float highR = std::max(0.0f,radius*std::cos(upper));
        const bool flip = highR > lowR;
        const Q turn = flip ? compose(tilt,rx(PI)) : tilt;
        p.cylinder(rotate(tilt,{0,(lowY+highY)*0.5f,0}),std::max(lowR,highR),highY-lowY,
                   colors[i/3],F::Plastic,turn,24,std::min(lowR,highR)/std::max(lowR,highR));
    }
    p.cylinder(rotate(tilt,{0,0.216f,0}),0.020f,0.004f,paper,F::Plastic,tilt);
    p.cylinder(rotate(tilt,{0,0.219f,0}),0.006f,0.004f,gray,F::Plastic,tilt);
}

void fan(Parts &p) {
    constexpr Color shell = rgb(0xd7dcdc);
    p.loft({},{{-.26f,.11f,.106f},{-.255f,.117f,.111f},{-.246f,.116f,.11f},
               {-.231f,.089f,.084f},{-.224f,.04f,.04f,0,-.027f}},shell,F::Plastic,36,1);
    p.rod({0,-.229f,-.036f},{0,.064f,-.068f},.015f,silver,F::Brushed,20,.78f);
    p.cylinder({0,.062f,-.068f},.018f,.062f,charcoal,F::Plastic,rz(PI/2),24);
    const Pose axis{{0,.078f,0},rx(PI/2)};
    p.loft(axis,{{-.134f,.032f,.032f},{-.128f,.045f,.045f},{-.11f,.051f,.051f},
                 {-.037f,.053f,.053f},{-.03f,.047f,.047f}},shell,F::Plastic,32,1);
    p.cylinder({0,.132f,-.09f},.006f,.022f,charcoal,F::Plastic);
    p.loft(axis,{{-.035f,.023f,.023f},{.025f,.03f,.03f},{.036f,.024f,.024f}},
           charcoal,F::Plastic,32,1);
    for (int i = 0; i < 5; ++i) {
        const Pose blade{{0,.078f,.002f},rz(2*PI*i/5)};
        p.loft(blade,{{.019f,.012f,.002f,0,0,.62f},{.052f,.025f,.002f,.01f,0,.44f},
                      {.105f,.034f,.0018f,.027f,0,.31f},{.14f,.031f,.0016f,.031f,0,.24f},
                      {.152f,.019f,.0013f,.024f,0,.21f},{.157f,.007f,.001f,.019f,0,.19f}},
               rgb(0x697b82),F::Plastic,16,1);
    }
    for (float side : {-1.f,1.f}) {
        const V rim = axis.point({0,side*.018f,0});
        ring(p,rim,.17f,.17f,.002f,gray,F::Metal,64,axis.rot);
        for (float radius : {.082f,.133f})
            ring(p,axis.point({0,side*.044f,0}),radius,radius,.0012f,gray,F::Metal,64,axis.rot);
        for (int i = 0; i < 64; ++i) {
            const V radial = rotate(rz(2*PI*i/64),{1,0,0});
            const V centre = axis.point({0,side*.044f,0});
            const V bend = centre+radial*.151f;
            p.rod(centre+radial*.025f,bend,.00085f,gray,F::Metal,5);
            p.rod(bend,rim+radial*.17f,.00085f,gray,F::Metal,5);
        }
    }
    for (int i = 0; i < 64; ++i) {
        const V offset = rotate(rz(2*PI*i/64),{.17f,0,0});
        p.rod(axis.point({0,-.018f,0})+offset,axis.point({0,.018f,0})+offset,.001f,gray,F::Metal,5);
    }
    p.cylinder(axis.point({0,.045f,0}),.032f,.007f,shell,F::Plastic,axis.rot,32);
    for (int i = 0; i < 4; ++i)
        p.box({.017f*(i-1.5f),-.232f,.067f},{.013f,.009f,.019f},i ? gray : charcoal,
              F::Plastic,.002f,rx(.14f));
}

void monitor(Parts &p) {
    constexpr Color shell = rgb(0xdbdad2);
    p.loft({},{{-.2f,.131f,.118f},{-.195f,.135f,.122f},{-.188f,.132f,.12f},
               {-.18f,.095f,.089f},{-.177f,.068f,.067f}},gray,F::Plastic,36,.67f);
    p.cylinder({0,-.163f,0},.064f,.029f,charcoal,F::Plastic,identity,32);
    p.cylinder({0,-.147f,0},.033f,.163f,gray,F::Plastic,rz(PI/2),24);
    const Pose axis{{0,.025f,0},rx(PI/2)};
    p.loft(axis,{{-.217f,.11f,.088f},{-.208f,.125f,.102f},{-.115f,.135f,.11f},
                 {.072f,.193f,.151f},{.142f,.201f,.161f}},shell,F::Plastic,40,.27f);
    p.loft(axis,{{.142f,.202f,.162f},{.148f,.207f,.166f},{.191f,.207f,.166f},
                 {.198f,.202f,.161f}},shell,F::Plastic,40,.21f);
    const Pose glass{{0,.038f,0},axis.rot};
    p.loft(glass,{{.197f,.18f,.136f},{.203f,.176f,.132f},{.211f,.141f,.107f},
                  {.216f,.072f,.054f}},rgb(0x344348),F::Glass,40,.32f);
    for (int i = 0; i < 19; ++i)
        p.box({.01f*(i-9),.131f,-.16f},{.003f,.002f,.072f},charcoal,F::Plastic,0,rx(-.085f));
    for (int i = 0; i < 4; ++i)
        p.box({.063f+.018f*i,-.117f,.199f},{.012f,.005f,.004f},gray,F::Plastic,.001f);
    p.cylinder({.164f,-.117f,.199f},.008f,.005f,gray,F::Plastic,axis.rot,20);
    p.cylinder({.144f,-.117f,.199f},.0016f,.003f,rgb(0x8cab5f),F::Light,axis.rot);
}

void telephone(Parts &p) {
    const Pose deck{{0,.005f,0},rx(.31f)};
    p.box({0,-.061f,-.062f},{.185f,.032f,.057f},rubber,F::Plastic,.005f);
    p.box({0,-.044f,-.062f},{.172f,.055f,.037f},charcoal,F::Plastic,.004f);
    p.box({0,-.066f,.079f},{.175f,.022f,.018f},rubber,F::Rubber,.003f);
    p.loft(deck,{{-.055f,.095f,.065f,0,-.024f},{-.04f,.105f,.096f},
                 {-.008f,.11f,.105f},{0,.106f,.102f}},charcoal,F::Plastic,32,.24f);
    p.box(deck.point({.037f,.001f,-.061f}),{.117f,.006f,.063f},rubber,F::Plastic,.003f,deck.rot);
    p.box(deck.point({.037f,.004f,-.061f}),{.1f,.002f,.047f},rgb(0x91a9a8),F::Glass,.001f,deck.rot);
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 3; ++col)
            p.box(deck.point({.021f*col,.003f,-.003f+.023f*row}),{.017f,.008f,.015f},
                  gray,F::Plastic,.003f,deck.rot);
        p.box(deck.point({.081f,.002f,-.003f+.023f*row}),{.022f,.006f,.012f},
              row == 3 ? teal : rubber,F::Plastic,.002f,deck.rot);
    }
    for (float z : {-.071f,.071f})
        p.box(deck.point({-.066f,.005f,z}),{.061f,.012f,.046f},rubber,F::Plastic,.005f,deck.rot);
    p.loft(deck.at({-.066f,0,0},rx(PI/2)),{
        {-.098f,.018f,.012f,0,-.026f},{-.091f,.027f,.016f,0,-.026f},
        {-.068f,.028f,.017f,0,-.026f},{-.049f,.022f,.012f,0,-.031f},
        {-.028f,.017f,.008f,0,-.035f},{.034f,.017f,.008f,0,-.035f},
        {.058f,.024f,.014f,0,-.029f},{.077f,.026f,.016f,0,-.026f},
        {.094f,.024f,.014f,0,-.026f},{.099f,.017f,.01f,0,-.026f}},
        rgb(0x454c50),F::Plastic,28,.58f);
    V previous = deck.point({-.066f,.025f,.096f});
    for (int i = 0; i <= 144; ++i) {
        const float angle = 2*PI*i/12;
        const V point{-.066f+.00054f*i,-.049f+.006f*std::sin(angle),.114f+.006f*std::cos(angle)};
        p.rod(previous,point,.0015f,rubber,F::Rubber,6);
        previous = point;
    }
    p.rod(previous,deck.point({.014f,-.023f,.098f}),.0015f,rubber,F::Rubber);
}

void stapler(Parts &p) {
    p.box({0,-0.023f,0},{0.043f,0.014f,0.168f},rubber,F::Rubber,0.005f);
    p.box({0,-0.012f,0.011f},{0.036f,0.009f,0.142f},charcoal,F::Metal,0.003f);
    p.box({0,-0.006f,0.066f},{0.026f,0.004f,0.025f},silver,F::Brushed,0.001f);
    p.box({0,0.004f,-0.061f},{0.036f,0.025f,0.032f},silver,F::Metal,0.005f);
    p.box({0,0.009f,0.001f},{0.027f,0.012f,0.148f},silver,F::Brushed,0.004f,rx(-0.08f));
    p.box({0,0.021f,-0.002f},{0.041f,0.020f,0.156f},rgb(0x7f4441),F::Plastic,0.009f,rx(-0.08f));
}

void lamp(Parts &p) {
    constexpr Color lacquer = rgb(0x485157);
    p.cylinder({0,-.278f,-.044f},.093f,.004f,rubber,F::Rubber,identity,40);
    p.loft({{0,0,-.044f}},{{-.276f,.096f,.096f},{-.268f,.096f,.096f},
            {-.264f,.093f,.093f},{-.26f,.03f,.03f}},lacquer,F::Enamel,40,1);
    p.cylinder({0,-.248f,-.044f},.014f,.026f,gray,F::Brushed);
    const V lower{0,-.232f,-.044f}, elbow{0,.007f,-.176f}, upper{0,.221f,.035f};
    for (float x : {-.011f,.011f}) {
        const V offset{x,0,0};
        p.rod(lower+offset,elbow+offset,.0045f,lacquer,F::Enamel);
        p.rod(elbow+offset,upper+offset,.0045f,lacquer,F::Enamel);
        p.rod(lower+offset,elbow+offset+V{0,0,.013f},.0017f,silver,F::Chrome);
    }
    for (const V pivot : {lower,elbow,upper}) {
        p.cylinder(pivot,.014f,.033f,lacquer,F::Metal,rz(PI/2),24);
        p.cylinder(pivot,.006f,.037f,silver,F::Brushed,rz(PI/2),16);
        p.cylinder(pivot,.0025f,.038f,rubber,F::Metal,rz(PI/2),6);
    }
    const Pose shade{{0,.202f,.101f},rx(-.51f)};
    p.rod(upper,shade.point({0,.048f,0}),.007f,gray,F::Brushed);
    p.loft(shade,{{-.048f,.074f,.074f},{-.044f,.074f,.074f},{.021f,.043f,.043f},
                  {.036f,.027f,.027f},{.04f,.021f,.021f},{.065f,.021f,.021f},
                  {.069f,.018f,.018f}},lacquer,F::Enamel,40,1);
    p.cylinder(shade.point({0,-.049f,0}),.07f,.002f,rgb(0xffebc8),F::Light,shade.rot,40);
    ring(p,shade.point({0,-.048f,0}),.073f,.073f,.0016f,lacquer,F::Enamel,40,shade.rot);
    p.cylinder({.049f,-.261f,-.014f},.009f,.006f,charcoal,F::Plastic,identity,20);
}

void wastebasket(Parts &p) {
    constexpr Color body = rgb(0x697478);
    p.cylinder({0,-.171f,0},.108f,.006f,charcoal,F::Plastic,identity,40);
    for (int i = 0; i < 48; ++i) {
        const Q turn = ry(2*PI*i/48);
        p.loft({{},turn},{{-.17f,.0072f,.0014f,0,.106f},{.169f,.0093f,.0014f,0,.139f}},
               body,F::Plastic,8,.22f);
    }
    ring(p,{0,.17f,0},.139f,.139f,.0035f,body,F::Plastic,48);
    for (float side : {-1.f,1.f}) {
        p.loft({{side*.045f,-.131f,side*.025f},rz(side*.33f)},
               {{-.031f,.033f,.027f},{-.017f,.046f,.043f,0,0,.37f},
                {.012f,.038f,.04f,0,0,-.4f},{.034f,.028f,.023f,.009f,0,.56f}},paper,F::Paper,7);
    }
}

void radio(Parts &p) {
    p.box({0,-0.039f,0},{0.307f,0.153f,0.119f},rgb(0x777b76),F::Plastic,0.006f);
    p.box({-0.076f,-0.040f,0.060f},{0.122f,0.118f,0.015f},charcoal,F::Plastic,0.006f);
    for (int i = 0; i < 7; ++i) {
        p.box({-0.076f,-0.076f+0.011f*i,0.069f},{0.093f,0.004f,0.005f},gray,F::Metal,0.001f);
    }
    p.box({0.072f,-0.018f,0.061f},{0.117f,0.037f,0.013f},rgb(0x647c65),F::Plastic,0.004f);
    p.box({0.078f,-0.017f,0.068f},{0.005f,0.023f,0.002f},orange,F::Plastic);
    for (float x : {0.042f,0.109f}) {
        p.cylinder({x,-0.062f,0.065f},0.018f,0.016f,charcoal,F::Plastic,rx(PI/2));
    }
    p.cylinder({-.126f,.04f,-.032f},.007f,.011f,charcoal,F::Plastic);
    p.rod({-.126f,.044f,-.032f},{-.008f,.076f,-.029f},.0028f,silver,F::Chrome);
    p.rod({-.008f,.076f,-.029f},{.11f,.108f,-.026f},.0016f,silver,F::Chrome);
    p.ball({.11f,.108f,-.026f},{.007f,.007f,.007f},charcoal,F::Plastic);
}

void disk(Parts &p) {
    const Color blue = rgb(0x3e607b);
    p.box({0,0,0},{0.09f,0.0035f,0.094f},blue,F::Plastic,0.0012f);
    p.box({0.010f,0.0007f,-0.033f},{0.049f,0.0044f,0.028f},silver,F::Brushed,0.001f);
    p.box({0.021f,0.0030f,-0.031f},{0.016f,0.0004f,0.023f},charcoal,F::Plastic);
    p.box({-0.005f,0.0019f,0.017f},{0.059f,0.0007f,0.042f},ivory,F::Paper);
    for (int i = 0; i < 3; ++i) {
        p.box({-0.005f,0.0023f,0.012f+i*0.009f},{0.049f,0.0004f,0.0007f},gray,F::Paper);
    }
}

void briefcase(Parts &p) {
    p.box({0,-0.013f,0},{0.444f,0.31f,0.120f},rgb(0x545e62),F::Cloth,0.019f);
    p.box({0,-0.012f,0.048f},{0.408f,0.284f,0.039f},charcoal,F::Rubber,0.015f);
    p.box({0,-0.012f,0.067f},{0.372f,0.249f,0.018f},rgb(0x596568),F::Cloth,0.008f);
    p.box({0,-0.045f,0.078f},{0.264f,0.134f,0.014f},rgb(0x637277),F::Cloth,0.006f);
    p.box({0,0.011f,0.087f},{0.252f,0.009f,0.006f},rubber,F::Rubber,0.002f);
    p.box({0.103f,0.008f,0.092f},{0.011f,0.018f,0.006f},silver,F::Brushed,0.002f);
    for (float x : {-0.065f,0.065f}) {
        p.box({x,0.163f,-0.005f},{0.025f,0.047f,0.032f},charcoal,F::Plastic,0.007f);
    }
    p.box({0,0.191f,-0.005f},{0.146f,0.026f,0.032f},rubber,F::Rubber,0.012f);
    for (float x : {-0.173f,0.173f}) {
        p.cylinder({x,-0.178f,-0.042f},0.026f,0.028f,rubber,F::Rubber,rz(PI/2));
        p.box({x,-0.180f,0.052f},{0.033f,0.040f,0.041f},charcoal,F::Plastic,0.005f);
    }
}

void duck(Parts &p) {
    const Color yellow = rgb(0xe9bc41);
    p.ball({0,-0.024f,-0.014f},{0.107f,0.066f,0.143f},yellow,F::Rubber,identity,16);
    p.ball({0,-0.006f,-0.065f},{0.075f,0.051f,0.056f},yellow,F::Rubber,rx(-0.36f));
    p.ball({0,0.025f,0.026f},{0.068f,0.067f,0.066f},yellow,F::Rubber,identity,16);
    p.ball({0,0.013f,0.065f},{0.050f,0.022f,0.055f},orange,F::Rubber);
    p.ball({0,0.015f,0.079f},{0.041f,0.003f,0.020f},rgb(0xa05029),F::Rubber);
    for (float x : {-0.026f,0.026f}) {
        p.ball({x,0.033f,0.046f},{0.012f,0.013f,0.011f},rubber,F::Plastic);
        p.ball({1.08f*x,0.036f,0.050f},{0.005f,0.005f,0.004f},paper,F::Plastic);
    }
    for (float x : {-0.042f,0.042f}) {
        p.ball({x,-0.021f,-0.028f},{0.028f,0.031f,0.083f},rgb(0xddac37),F::Rubber,rx(-0.18f));
    }
}

void extinguisher(Parts &p) {
    const Color red = rgb(0xa83c37);
    p.cylinder({0,-0.051f,0},0.073f,0.324f,red,F::Metal,identity,20);
    p.ball({0,0.109f,0},{0.146f,0.098f,0.146f},red,F::Metal,identity,16);
    p.cylinder({0,-0.217f,0},0.076f,0.025f,rubber,F::Rubber,identity,20);
    p.cylinder({0,0.168f,0},0.025f,0.033f,silver,F::Brushed);
    p.box({-0.018f,0.200f,0},{0.118f,0.012f,0.027f},charcoal,F::Metal,0.004f);
    p.box({-0.019f,0.217f,0},{0.117f,0.011f,0.029f},charcoal,F::Metal,0.004f,rz(-0.17f));
    p.cylinder({0.008f,0.181f,0.026f},0.016f,0.012f,gray,F::Metal,rx(PI/2));
    p.cylinder({0.008f,0.181f,0.033f},0.012f,0.004f,ivory,F::Plastic,rx(PI/2));
    ring(p,{-0.025f,0.185f,-0.026f},0.017f,0.017f,0.002f,silver,F::Metal,10);
    const V hose[] = {{0.024f,0.169f,0},{0.070f,0.151f,0},{0.091f,0.115f,0},
                      {0.096f,0.071f,0},{0.093f,0.015f,0},{0.086f,-0.056f,0}};
    for (int i = 0; i < 5; ++i) p.rod(hose[i],hose[i+1],0.008f,rubber,F::Rubber);
    p.rod(hose[5],{0.080f,-0.116f,0},0.011f,charcoal,F::Plastic,10,1.14f);
    p.box({.01f,.184f,.035f},{.001f,.014f,.001f},charcoal,F::Ink,0,rz(-.49f));
    for (int i = -7; i <= 7; ++i) {
        const Q turn = ry(i*.072f);
        p.box(rotate(turn,{0,.003f,.0732f}),{.0053f,.134f,.0005f},paper,F::Paper,0,turn);
        for (int line = 0; line < 6; ++line) {
            if (std::abs(i) > (line%3 == 2 ? 3 : 5)) continue;
            p.box(rotate(turn,{0,.04f-line*.013f,.0736f}),{.0053f,.002f,.0003f},charcoal,F::Ink,0,turn);
        }
    }
}

constexpr Color duckBlue = rgb(0x08777b);
constexpr Color safetyYellow = rgb(0xffbf22);
constexpr Color deepBlue = rgb(0x143540);

void caster(Parts &p, V hub) {
    const Q axle = rz(PI/2);
    const float r = cart::wheelRadius;
    p.loft({hub,axle},{{-.027f,.062f,.062f},{-.024f,.071f,.071f},{-.018f,r,r},
                       {.018f,r,r},{.024f,.071f,.071f},{.027f,.062f,.062f}},rubber,F::Rubber,24,1);
    p.cylinder(hub,.051f,.057f,silver,F::Brushed,axle,20);
    p.cylinder(hub,.041f,.060f,duckBlue,F::Enamel,axle,20);
    p.cylinder(hub,.023f,.069f,deepBlue,F::Gunmetal,axle);
    for (float side : {-1.f,1.f}) {
        const V bearing = hub+V{side*.039f,0,0};
        p.box(bearing+V{0,.029f,-.038f},{.011f,.106f,.038f},silver,F::Brushed,.004f,rx(-.92f));
        p.cylinder(bearing,.019f,.011f,silver,F::Brushed,axle,16);
        p.cylinder(bearing,.014f,.014f,charcoal,F::Metal,axle);
        p.cylinder(bearing,.011f,.020f,safetyYellow,F::Enamel,axle,6);
    }
    p.box(hub+V{0,.059f,-.081f},{.091f,.012f,.046f},silver,F::Brushed,.004f);
    p.cylinder(hub+V{0,.069f,-.081f},.036f,.013f,charcoal,F::Gunmetal,identity,16);
}

// Raised lettering stays visible in the software preview and on either face of the crossbar.
void cartBadge(Parts &p, Pose face) {
    constexpr string_view rows[]{
        " GGGG RRRR  U   U M   M BBBB   OOO ",
        "G     R   R U   U MM MM B   B O   O",
        "G     R   R U   U M M M B   B O   O",
        "G GGG RRRR  U   U M M M BBBB  O   O",
        "G   G R R   U   U M   M B   B O   O",
        "G   G R  R  U   U M   M B   B O   O",
        " GGGG R   R  UUU  M   M BBBB   OOO "
    };
    constexpr float pitch = .014f;
    for (int i = 0; i < 7; ++i) {
        const auto row = rows[i];
        for (size_t j = 0; j < row.size();) {
            if (row[j] == ' ') { ++j; continue; }
            const auto start = j;
            while (j < row.size() && row[j] != ' ') ++j;
            const float x = (float(start+j)-float(row.size()))*.5f;
            p.box(face.point({(x+.11f*(3-i))*pitch,(3-i)*pitch,0}),
                  {(j-start)*pitch,pitch,.003f},paper,F::Enamel,0,face.rot);
        }
    }
    for (float sign : {-1.f,1.f}) {
        p.cylinder(face.point({sign*.295f,0,0}),.012f,.006f,silver,F::Brushed,
                   compose(face.rot,rx(PI/2)),6);
    }
}

void serviceBell(Parts &p) {
    const V b = cart::bell;
    p.cylinder(b+V{0,-.050f,0},.034f,.028f,deepBlue,F::Gunmetal,identity,20);
    p.cylinder(b+V{0,-.034f,0},.060f,.011f,rubber,F::Rubber,identity,32);
    p.cylinder(b+V{0,-.028f,0},.058f,.005f,safetyYellow,F::Enamel,identity,32);
    p.cylinder(b+V{0,-.024f,0},.026f,.014f,silver,F::Chrome);
    p.loft({b,identity},{{-.021f,.055f,.055f},{-.018f,.057f,.057f},{-.013f,.055f,.055f},
                         {.002f,.052f,.052f},{.017f,.043f,.043f},{.026f,.029f,.029f},
                         {.030f,.012f,.012f}},rgb(0xee3425),F::Enamel,32,1);
    p.cylinder(b+V{0,.031f,0},.013f,.006f,charcoal,F::Gunmetal);
    p.cylinder(b+V{0,.039f,0},.007f,.014f,silver,F::Chrome);
    p.cylinder(b+V{0,.047f,0},.019f,.007f,silver,F::Chrome,identity,20);
    p.ball(b+V{0,.051f,0},{.037f,.012f,.037f},safetyYellow,F::Enamel,identity,16);
}

void grumboCart(Parts &p) {
    constexpr float deck = cart::deck;
    constexpr V bar = cart::handle;
    p.box({0,deck-.055f,0},{.896f,.086f,1.330f},duckBlue,F::Enamel,.018f);
    p.box({0,deck-.014f,0},{.888f,.016f,1.321f},silver,F::Brushed,.007f);
    p.box({0,deck-.007f,-.033f},{.816f,.010f,1.234f},rubber,F::Rubber,.004f);
    for (int i = -15; i <= 15; ++i)
        p.box({i*.025f,deck-.002f,-.033f},{.016f,.004f,1.208f},charcoal,F::Rubber,.002f);

    for (float side : {-1.f,1.f}) {
        const float x = side*cart::rail;
        p.box({side*.214f,deck-.055f,-.665f},{.123f,.043f,.005f},deepBlue,F::Gunmetal,.002f);
        for (int i = -1; i <= 1; ++i)
            p.box({side*.214f+i*.034f,deck-.055f,-.669f},{.024f,.028f,.002f},
                  safetyYellow,F::Tape,0,rz(side*.45f));
        for (float end : {-1.f,1.f}) {
            caster(p,{side*cart::wheel.x,cart::wheel.y,end*cart::wheel.z});
            p.box({side*.439f,deck-.053f,end*.583f},{.022f,.075f,.155f},rubber,F::Rubber,.010f);
            p.box({side*.367f,deck-.053f,end*.658f},{.154f,.075f,.024f},rubber,F::Rubber,.011f);
        }
        p.box({x,deck+.026f,0},{.048f,.088f,1.289f},duckBlue,F::Enamel,.012f);
        p.box({x,deck+.063f,0},{.051f,.014f,1.279f},safetyYellow,F::Enamel,.006f);
        p.box({side*.445f,deck+.016f,0},{.006f,.048f,1.190f},deepBlue,F::Enamel);
        for (int i = -7; i <= 7; ++i)
            p.box({side*.448f,deck+.016f,i*.076f},{.002f,.041f,.035f},safetyYellow,F::Tape,0,rx(.55f));

        const float post = side*.365f;
        p.box({post,deck+.038f,bar.z},{.084f,.116f,.096f},deepBlue,F::Gunmetal,.010f);
        p.cylinder({post,deck+.093f,bar.z},.036f,.029f,safetyYellow,F::Enamel,identity,16);
        p.rod({post,deck+.095f,bar.z},{post,bar.y,bar.z},.024f,silver,F::Brushed,16);
        p.ball({post,bar.y,bar.z},{.064f,.064f,.064f},duckBlue,F::Enamel,identity,16);
        p.cylinder({post,bar.y-.039f,bar.z},.028f,.046f,duckBlue,F::Enamel);
        for (float y : {deck+.018f,deck+.068f})
            p.cylinder({post,y,bar.z+.048f},.012f,.009f,silver,F::Brushed,rx(PI/2),6);
        p.cylinder(bar+V{side*.218f,0,0},.029f,.226f,rubber,F::Rubber,rz(PI/2),20);
        for (int i = -4; i <= 4; ++i)
            p.cylinder(bar+V{side*.218f+i*.022f,0,0},.030f,.005f,charcoal,F::Rubber,rz(PI/2),20);
        for (float grip : {.102f,.334f})
            p.cylinder(bar+V{side*grip,0,0},.031f,.013f,safetyYellow,F::Enamel,rz(PI/2),20);
    }
    p.box({0,deck+.036f,bar.z},{.736f,.105f,.068f},duckBlue,F::Enamel,.012f);
    p.box({0,deck+.083f,bar.z},{.678f,.016f,.071f},safetyYellow,F::Enamel,.006f);
    p.box({0,deck+.036f,bar.z+.034f},{.258f,.078f,.006f},deepBlue,F::Enamel,.002f);
    p.froment({{0,deck+.036f,bar.z+.038f},identity},.208f);
    p.cylinder(bar,.022f,.734f,silver,F::Brushed,rz(PI/2),20);
    const V sign = bar+V{0,-.166f,0};
    p.box(sign,{.746f,.162f,.044f},duckBlue,F::Enamel,.013f);
    p.box(sign,{.658f,.136f,.048f},deepBlue,F::Enamel,.008f);
    cartBadge(p,{sign+V{0,0,.025f},identity});
    cartBadge(p,{sign-V{0,0,.025f},ry(PI)});
    serviceBell(p);
}

void jumper(Parts &p) {
    constexpr Color lemon = rgb(0xffda19), wing = rgb(0xffb612), bill = rgb(0xff591b);
    constexpr Color boot = rgb(0xd73542);
    p.cylinder({0,-.303f,0},.184f,.034f,boot,F::Rubber,identity,32);
    p.cylinder({0,-.282f,0},.155f,.014f,charcoal,F::Metal,identity,32);
    p.cylinder({0,-.166f,0},.155f,.022f,boot,F::Enamel,identity,32);
    p.cylinder({0,-.245f,0},.049f,.077f,charcoal,F::Metal);
    p.cylinder({0,-.19f,0},.034f,.062f,silver,F::Chrome);
    const auto coil = [](int i) -> V {
        const float a = i*PI/10;
        return {.113f*std::cos(a),-.28f+i*.0018f,.113f*std::sin(a)};
    };
    for (int i = 0; i < 60; ++i) p.rod(coil(i),coil(i+1),.012f,silver,F::Chrome);

    p.ball({0,-.044f,-.044f},{.434f,.285f,.495f},lemon,F::Rubber,identity,28);
    p.ball({0,.165f,.102f},{.318f,.31f,.31f},lemon,F::Rubber,identity,28);
    p.ball({0,.01f,-.245f},{.19f,.126f,.207f},lemon,F::Rubber,rx(.62f),20);
    p.ball({0,.109f,.26f},{.191f,.048f,.154f},bill,F::Rubber,identity,20);
    p.ball({0,.125f,.265f},{.196f,.016f,.16f},rgb(0x812932),F::Rubber,identity,20);
    p.ball({0,.142f,.26f},{.21f,.048f,.174f},bill,F::Rubber,identity,20);
    for (float side : {-1.f,1.f}) {
        p.ball({side*.033f,.163f,.282f},{.013f,.006f,.023f},rgb(0xb63211),F::Rubber);
        p.ball({side*.101f,.191f,.215f},{.048f,.061f,.05f},rubber,F::Plastic,identity,18);
        p.ball({side*.105f,.202f,.236f},{.014f,.016f,.012f},WHITE,F::Plastic);
        p.ball({side*.183f,-.041f,-.069f},{.109f,.149f,.304f},wing,F::Rubber,rx(.23f),20);
        for (int i = 0; i < 3; ++i)
            p.ball({side*.222f,-.063f+.032f*i,-.102f+.028f*i},
                   {.035f,.04f,.149f},lemon,F::Rubber,rx(.32f));
    }
}

void spool(Parts &p) {
    constexpr Color blue = rgb(0x116c94), jacket = rgb(0x243241), copper = rgb(0xff7428);
    const Q axle = rz(PI/2);
    for (int i = -5; i <= 5; ++i)
        p.loft({{.029f*i,0,0},axle},{{-.015f,.221f,.221f},{-.011f,.232f,.232f},
            {0,.237f,.237f},{.011f,.232f,.232f},{.015f,.221f,.221f}},
            i == 4 ? copper : jacket,F::Rubber,32,1);
    for (float side : {-1.f,1.f}) {
        const Pose face{{side*.184f,0,0},ry(side*PI/2)};
        p.cylinder(face.point({0,0,-.012f}),.33f,.024f,charcoal,F::Gunmetal,axle,48);
        p.cylinder(face.pos,.307f,.008f,blue,F::Enamel,axle,48);
        ring(p,face.pos,.315f,.315f,.006f,silver,F::Brushed,40,axle);
        p.cylinder(face.point({0,0,.009f}),.119f,.018f,silver,F::Brushed,axle,32);
        p.cylinder(face.point({0,0,.019f}),.085f,.014f,charcoal,F::Gunmetal,axle,12);
        p.cylinder(face.point({0,0,.027f}),.059f,.01f,rubber,F::Rubber,axle,24);
        for (int i = 0; i < 8; ++i) {
            const Pose spoke = face.at({},rz(i*PI/4));
            const Color paint = i == 2 ? copper : silver;
            p.box(spoke.point({0,.207f,.008f}),{.026f,.178f,.012f},paint,F::Brushed,.005f,spoke.rot);
            for (float radius : {.102f,.28f})
                p.cylinder(spoke.point({0,radius,.018f}),.012f,.012f,paint,F::Chrome,axle,6);
        }
        p.box(face.point({0,.202f,.019f}),{.222f,.077f,.01f},charcoal,F::Enamel,.004f,face.rot);
        p.froment(face.at({0,.202f,.025f}),.186f);
    }
}

struct Prop {
    string_view name;
    V size;
    float mass;
    void (*build)(Parts &);
    Use use = Use::None;
    Finish material = Finish::Matte;
};

constexpr Prop catalog[] = {
    {springDuck,         {.49f,.64f,.70f},        2.4f,  jumper,       Use::None, Finish::Rubber},
    {cableDrum,          {.432f,.66f,.66f},      18.f,   spool,        Use::None, Finish::Metal},
    {"Coffee mug",       {0.124f,0.104f,0.092f},  0.34f, deskMug,      Use::Coffee},
    {"Office chair",     {0.63f,1.03f,0.65f},    12.5f,  chair,        Use::Seat},
    {"Cardboard box",    {0.48f,0.344f,0.37f},    0.74f, cardboard,    Use::None, Finish::Paper},
    {"Traffic cone",     {0.36f,0.60f,0.36f},     2.1f,  cone},
    {"Soda can",         {0.069f,0.12f,0.069f},   0.37f, soda,         Use::None, Finish::Metal},
    {"Paper plane",      {0.218f,0.044f,0.306f},  0.006f,plane,        Use::Paper},
    {"Potted plant",     {0.35f,0.436f,0.35f},    2.5f,  plant,        Use::Plant},
    {"Water cooler",     {0.35f,1.255f,0.40f},  26.0f,  cooler,       Use::Fountain},
    {"Vending machine",  {0.90f,1.82f,0.82f},  140.0f,  vending,      Use::Vending},
    {"Toilet",           {0.42f,0.834f,0.72f},  32.0f,  toilet,       Use::Toilet},
    {"Beach ball",       {0.44f,0.44f,0.44f},     0.11f, beachBall},
    {"Desk fan",         {0.36f,0.52f,0.27f},     1.8f,  fan,          Use::Fan},
    {"CRT monitor",      {0.414f,0.40f,0.436f}, 13.6f,  monitor},
    {"Desk telephone",   {0.23f,0.154f,0.25f},    0.83f, telephone},
    {"Stapler",          {0.044f,0.078f,0.17f},   0.24f, stapler,      Use::None, Finish::Metal},
    {"Task lamp",        {0.24f,0.56f,0.40f},     1.4f,  lamp,         Use::Lamp},
    {"Wastebasket",      {0.30f,0.348f,0.30f},    0.65f, wastebasket,  Use::Bin},
    {"Desk radio",       {0.31f,0.232f,0.15f},    0.67f, radio,        Use::Radio},
    {"Floppy disk",      {0.09f,0.007f,0.094f},   0.019f,disk},
    {"Roller briefcase", {0.444f,0.408f,0.208f},  4.5f,  briefcase,    Use::None, Finish::Leather},
    {"Rubber duck",      {0.113f,0.117f,0.19f},   0.045f,duck,         Use::None, Finish::Rubber},
    {"Fire extinguisher",{0.215f,0.475f,0.16f},   6.4f,  extinguisher, Use::None, Finish::Metal},
    {cart::name,         cart::size,               cart::mass, grumboCart, Use::Cart, Finish::Metal},
};

} // namespace

Entity makeProp(string_view name, string key, Pose centre) {
    Entity entity;
    entity.key = std::move(key);
    entity.bounds.pose = centre;
    const auto prop = std::find_if(std::begin(catalog),std::end(catalog),
                                   [name](const Prop &entry) { return entry.name == name; });
    if (prop == std::end(catalog)) {
        entity.solid = false;
        return entity;
    }
    entity.bounds.size = prop->size;
    entity.mass = prop->mass;
    entity.use = prop->use;
    entity.material = prop->material;
    entity.label = prop->name;
    entity.model = prop->name;
    prop->build(entity.parts);
    return entity;
}

vector<string> printNames() {
    vector<string> names;
    names.reserve(std::size(catalog));
    for (const Prop &prop : catalog) names.emplace_back(prop.name);
    return names;
}

vector<string> propNames() {
    vector<string> names;
    for (const Prop &prop : catalog)
        if (prop.name != springDuck && prop.name != cableDrum) names.emplace_back(prop.name);
    return names;
}

} // namespace office
