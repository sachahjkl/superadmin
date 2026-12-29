#include "grumbo_model.hpp"
#include "cart.hpp"

namespace office {
namespace {

constexpr float arm = .286f, forearm = .257f, palm = .048f;
constexpr float thigh = .302f, shin = .291f;
constexpr float handle = .177f, lowerGrip = .728f, upperGrip = 1.010f;
constexpr Color olive = rgb(0x939654), flush = rgb(0xa38852), shadow = rgb(0x656636);
constexpr Color hair = rgb(0x493d32), grey = rgb(0x948878), ink = rgb(0x272324);
constexpr Color denim = rgb(0x344c64), faded = rgb(0x48647a), navy = rgb(0x243849);
constexpr Color canvas = rgb(0x777965), trim = rgb(0xb7aa86), brass = rgb(0xba9151);
constexpr Color rubber = rgb(0xe4aa32), cuff = rgb(0xb77b1b), boot = rgb(0x503b31);
constexpr Color sole = rgb(0x292a29), paper = rgb(0xe7e1ce), steel = rgb(0x848782);
constexpr V across{1,0,0};

Color shade(Color c, float f) {
    return {static_cast<unsigned char>(c.r*f),static_cast<unsigned char>(c.g*f),
            static_cast<unsigned char>(c.b*f),255};
}

void line(Parts &p, std::initializer_list<V> points, float radius, Color c, Finish f = Finish::Matte) {
    for (auto v = points.begin()+1; v != points.end(); ++v)
        p.rod(v[-1],*v,radius,c,f,7);
}

void smooth(Surface &mesh);

void ear(Parts &p, float s) {
    // Round the pinna through the lobe, with a tighter turn at the tip.
    constexpr V guide[] = {
        {82,35,-4},{113,58,0},{158,59,13},{208,79,35},{239,94,53},
        {234,81,48},{215,49,32},{184,18,16},{157,-13,5},
        {132,-40,-3},{108,-42,-10},{89,-21,-14},{80,6,-13}
    };
    constexpr int knots = std::size(guide), count = knots*2;
    std::array<V,count> rim;
    for (int i = 0; i < knots; ++i) {
        const V a = guide[(i+knots-1)%knots], b = guide[i], c = guide[(i+1)%knots];
        rim[i*2] = b*.75f+(a+c)*.125f;
        rim[i*2+1] = (b+c)*.5f;
    }

    Surface shell;
    shell.finish = Finish::Skin;
    const auto ring = [&](float scale, float inset, Color color) {
        const int offset = int(shell.vertices.size());
        for (int i = 0; i < count; ++i) {
            const V centre{137,12,0};
            const V v = centre+(rim[i]-centre)*scale;
            // The outer fold thins towards the point and widens into the cheek.
            const float taper = std::clamp((v.x-142)/96,0.f,1.f);
            const float root = std::clamp((126-v.x)/32,0.f,1.f);
            const float z = v.z+inset*(1-.78f*taper)+root*(inset-9)*.74f;
            if (scale > 0 || !i)
                shell.vertices.push_back({V{s*v.x,v.y,z}*.001f,{},color});
            if (!offset) continue;
            const int a = offset+i, b = offset+(i+1)%count;
            if (offset > 1)
                for (int index : {a-count,b-count,scale > 0 ? a : offset})
                    shell.indices.push_back(static_cast<unsigned short>(index));
            if (scale > 0)
                for (int index : {offset == 1 ? 0 : b-count,b,a})
                    shell.indices.push_back(static_cast<unsigned short>(index));
        }
    };
    ring(0,22,olive);
    ring(.63f,17,olive);
    ring(.92f,8,shade(olive,.98f));
    ring(1,1,olive);
    ring(.97f,-4,shade(olive,1.05f));
    ring(.89f,-7,shade(olive,1.08f));
    ring(.79f,-4,flush);
    ring(.63f,3,rgb(0x986b42));
    ring(.46f,0,rgb(0xb28953));
    ring(.30f,1,flush);
    ring(0,9,shadow);
    if (s < 0)
        for (size_t i = 0; i < shell.indices.size(); i += 3)
            std::swap(shell.indices[i],shell.indices[i+1]);
    smooth(shell);
    for (auto &v : shell.vertices) {
        const float root = std::clamp((.129f-std::abs(v.point.x))/.019f,0.f,1.f);
        v.normal = Vector3Normalize(Vector3Lerp(v.normal,{s,v.point.y*6,v.point.z*7},root));
        const auto channel = [root](float a, float b) {
            return static_cast<unsigned char>(Lerp(a,b,root));
        };
        v.color = {channel(v.color.r,olive.r),channel(v.color.g,olive.g),channel(v.color.b,olive.b),255};
    }
    p.surfaces.push_back(std::move(shell));
    if (s < 0) p.ball({s*.121f,-.032f,-.018f},{.010f,.010f,.008f},brass,Finish::Metal);
}

// The sculpt uses millimetres. Positive depth faces the viewer.
float weight(float x, float width) {
    const float t = std::max(0.f,1-(x/width)*(x/width));
    return t*t*t;
}

float fade(float x) {
    const float t = std::clamp(x,0.f,1.f);
    return t*t*(3-2*t);
}

Color mixSkin(Color a, Color b, float t) {
    const auto channel = [t](float x, float y) { return static_cast<unsigned char>(Lerp(x,y,t)); };
    return {channel(a.r,b.r),channel(a.g,b.g),channel(a.b,b.b),255};
}

struct Section {
    float width, radius, centre;

    explicit Section(float y) {
        const float h = (y-3)/139;
        const float size = std::sqrt(std::max(0.f,1-h*h));
        width = 112*size*(1+.18f*h*h)+4*weight(y+36,62);
        radius = 105*size*(1+.23f*h*h);
        centre = 39*fade((-y-8)/126)-10*fade((y+27)/124);
    }

    float frontDepth(float x) const {
        const float u = x/width;
        return centre+radius*std::sqrt(std::max(0.f,1-u*u));
    }
};

struct Lid {
    float centre, opening;

    Lid(float x, float side) {
        const float u = (side*x-48)/32;
        const float arch = std::max(0.f,1-u*u);
        centre = 13+2*u+side+4*arch;
        opening = (side < 0 ? 10.5f : 13.f)*arch*(1.34f-.34f*arch);
    }
};

struct Smile {
    float centre, opening;
    explicit Smile(float x) {
        const float u = x/76;
        centre = -84+32*u*u-8*u;
        opening = 17*std::max(0.f,1-u*u);
    }
};

struct SkinSample {
    float depth;
    Color color;
};

SkinSample sculpt(float x, float y, float base) {
    const float u = std::abs(x), side = x < 0 ? -1.f : 1.f;
    float depth = base;
    Color color = olive;

    // The lower face rolls over the jaw. The chin projects below the lower lip.
    const float jaw = weight(x,118)*weight(y+109,49);
    depth += 29*jaw+13*weight(x,126)*weight(y+65,71);
    const float cheek = weight(u-69,62)*weight(y+31+side*4,63);
    depth += 30*cheek;
    color = mixSkin(color,rgb(0xb58549),.57f*cheek);
    const Smile smile(x);
    const float mouth = weight(y-smile.centre,40)*fade((96-u)/28);
    depth = Lerp(depth,129-.0044f*x*x,mouth);
    const float lip = weight(y-smile.centre+smile.opening+3,10)*fade((80-u)/18);
    const float corner = weight(u-75,11)*weight(y-smile.centre,14);
    depth += 2.4f*lip-4*corner;
    color = mixSkin(color,flush,.85f*lip);
    color = shade(color,1-.24f*corner);

    // A broad orbital ridge flows into the lid folds and the raised cheek.
    const Lid lid(x,side);
    const float v = y-lid.centre;
    const float socket = weight(u-48,60)*weight(v,53);
    const float brow = weight(y-48-side*6,27)*weight(u-47,57);
    depth += 12*brow+29*socket;
    const float surround = fade((44-std::abs(u-48))/16);
    const float upper = weight(v-lid.opening-5,13)*surround;
    const float lower = weight(v+lid.opening+5,20)*surround;
    const float crease = weight(v+lid.opening+17,9)*surround;
    const float fold = weight(v-lid.opening-11,6)*surround;
    depth += 4*upper+4*lower-.85f*crease-.8f*fold;
    color = shade(color,1-.14f*socket-.19f*crease-.24f*fold+.16f*(upper+lower));

    // Widen the bridge at the tip. The nose and both wings share the same skin.
    const float tip = weight(y+35,40);
    const float nose = weight(x+3-6*tip,46+18*tip);
    const float bridge = weight(y+8,78)*fade((y+66)/33);
    const float wing = weight(u-34,30)*weight(y+39,28);
    const float nostril = weight(u-30,13)*weight(y+49-(u-30)*.22f,8);
    const float bulb = (1-(1-nose)*(1-nose))*(1-(1-tip)*(1-tip));
    depth += nose*29*bridge+47*bulb+13*wing-3*nostril;
    color = mixSkin(color,rgb(0xb6854c),std::min(1.f,nose*(tip+.68f*bridge)+.85f*wing));
    const float wart = weight(x-23,9)*weight(y+26,8);
    depth += 1.8f*wart;
    color = mixSkin(color,flush,wart);
    color = mixSkin(color,rgb(0x39271b),std::min(1.f,1.8f*nostril));

    if (y > 56) {
        for (int j = 0; j < 3; ++j) {
            const float fold = weight(y-73-j*9-.0015f*x*x,4.7f)*weight(x,67-j*6);
            depth -= 1.4f*fold;
            color = shade(color,1-.32f*fold);
        }
    }
    if (y < -12 && y > -48 && u > 60) {
        for (int j = 0; j < 4; ++j) {
            const float speck = weight(u-65-j*6,4.7f)*weight(y+32-8*(j%2)-side*(j+1),5);
            color = mixSkin(color,rgb(0x65502e),std::min(1.f,1.8f*speck));
        }
    }
    return {depth,color};
}

void smooth(Surface &mesh) {
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        auto &a = mesh.vertices[mesh.indices[i]], &b = mesh.vertices[mesh.indices[i+1]];
        auto &c = mesh.vertices[mesh.indices[i+2]];
        const V n = Vector3Normalize(Vector3CrossProduct(b.point-a.point,c.point-a.point));
        for (auto *v : {&a,&b,&c}) v->normal = v->normal+n;
    }
    for (auto &v : mesh.vertices) v.normal = Vector3Normalize(v.normal);
}

// The front of a ring can run under the jaw while the back rises into the skull.
// All measurements in this profile use millimetres in the head's rest frame.
struct NeckRing {
    float width, sideY, sideZ, throatY, throatZ, napeY, napeZ;

    V sample(float s, float c) const {
        const float y = Lerp(sideY,c>0 ? throatY : napeY,c*c);
        const float z = Lerp(sideZ,c>0 ? throatZ : napeZ,std::abs(c));
        const float side = c>0 ? width*(1-.28f*c*c*fade((-sideZ+23)/34)) : width;
        return {s*side,y,z};
    }
};

constexpr NeckRing neckRings[]{
    {0,-184,68, -184,68, -184,68},
    {34,-178,68, -178,37, -178,99},
    {57,-162,68, -162,17, -162,119},
    {67,-140,67, -140,9, -140,125},
    {64,-121,62, -122,5, -119,117},
    {63,-106,50, -111,-13, -100,105},
    {70,-96,30, -115,-48, -83,99},
    {80,-88,7, -128,-85, -70,97},
    {91,-80,-10, -126,-118, -57,96},
};

SurfaceVertex skull(float s, float c, float y) {
    const Section section(y);
    const float x = s*section.width;
    const float base = section.centre+c*section.radius;
    const float mask = fade(c/.43f)*fade((y+136)/20);
    const auto skin = mask > 0 ? sculpt(x,y,base) : SkinSample{base,olive};
    const V point{x,y,-Lerp(base,skin.depth,mask)};
    return {point*.001f,{},mixSkin(olive,skin.color,mask)};
}

void faceSkin(Parts &p) {
    constexpr int columns = 112;
    constexpr int junction = 2*(int(std::size(neckRings))-1);
    constexpr int rows = junction+69, crown = 1+rows*columns;
    Surface mesh;
    mesh.finish = Finish::Skin;
    mesh.vertices.reserve(crown+1);
    mesh.indices.reserve(rows*columns*6);
    mesh.vertices.push_back({{0,-.184f,.068f},{},olive,1});
    std::array<Vector2,columns> circle;
    for (int j = 0; j < columns; ++j) {
        const float t = j*(2*PI/columns);
        const float angle = t-.52f*std::sin(t);
        circle[j] = {std::sin(angle),std::cos(angle)};
    }
    for (int i = 0; i < rows; ++i) {
        for (int j = 0; j < columns; ++j) {
            const auto [s,c] = circle[j];
            const float seam = -110+65*(.5f*(1-c)+.13f*(1-c*c));
            const float step = (142-seam)/(rows-junction);
            if (i>=junction) {
                mesh.vertices.push_back(skull(s,c,seam+step*(i-junction)));
            } else {
                const auto point = [=](int ring) {
                    if (ring>=int(std::size(neckRings)))
                        return skull(s,c,seam+step*(ring-int(std::size(neckRings)))*3).point*1000.f;
                    return neckRings[std::max(0,ring)].sample(s,c);
                };
                const int k = i/2;
                const V a = point(k), b = point(k+1);
                const V first = (b-point(k-1))*.5f, last = (point(k+2)-a)*.5f;
                const V pos = i%2 ? b : (a+b)*.5f+(first-last)*.125f;
                const float anchor = 1-fade((i-6.f)/9.f);
                mesh.vertices.push_back({pos*.001f,{},shade(olive,1-.08f*anchor),anchor});
            }
            const int a = 1+i*columns+j, b = 1+i*columns+(j+1)%columns;
            if (i == 0) {
                for (int k : {0,a,b}) mesh.indices.push_back(static_cast<unsigned short>(k));
            } else {
                for (int k : {a-columns,a,b,b,b-columns,a-columns})
                    mesh.indices.push_back(static_cast<unsigned short>(k));
            }
            if (i == rows-1)
                for (int k : {a,crown,b}) mesh.indices.push_back(static_cast<unsigned short>(k));
        }
    }
    mesh.vertices.push_back({{0,.142f,.010f},up,olive});
    mesh.vertices[0].normal = {0,-1,0};
    // Sample both sides of each fold. The normal must not depend on the triangle diagonal.
    for (int i = 0; i < rows; ++i) {
        const int row = 1+i*columns;
        for (int j = 0; j < columns; ++j) {
            const auto point = [&](int dx, int dy) {
                if (i+dy < 0) return mesh.vertices[0].point;
                if (i+dy >= rows) return mesh.vertices[crown].point;
                return mesh.vertices[row+dy*columns+(j+dx+columns)%columns].point;
            };
            const V x = point(2,0)-point(-2,0)+point(3,0)-point(-3,0);
            const V y = point(0,2)-point(0,-2)+point(0,3)-point(0,-3);
            mesh.vertices[row+j].normal = Vector3Normalize(Vector3CrossProduct(y,x));
        }
    }
    p.surfaces.push_back(std::move(mesh));
}

float faceDepth(float x, float y) {
    return sculpt(x,y,Section(y).frontDepth(x)).depth;
}

// Keep the eye and the mouth on the same curved profile as the surrounding skin.
template <class Sample>
void inlay(Parts &p, int columns, int rows, Finish finish, Sample sample) {
    Surface mesh;
    mesh.finish = finish;
    mesh.vertices.reserve((rows+1)*(columns+1));
    mesh.indices.reserve(rows*columns*6);
    for (int i = 0; i <= rows; ++i) {
        for (int j = 0; j <= columns; ++j) {
            const int k = int(mesh.vertices.size());
            mesh.vertices.push_back(sample(2.f*j/columns-1,2.f*i/rows-1));
            if (i && j)
                for (int a : {k-columns-2,k-1,k,k,k-columns-1,k-columns-2})
                    mesh.indices.push_back(static_cast<unsigned short>(a));
        }
    }
    smooth(mesh);
    p.surfaces.push_back(std::move(mesh));
}

// Follow the direction of growth. A shared cross section keeps the surface smooth
// while the outer hairs thin down to a point.
template <class Sample>
void sweep(Surface &mesh, int length, int width, float side, Sample sample) {
    for (int i = 0; i <= length; ++i) {
        for (int j = 0; j <= width; ++j) {
            const int k = int(mesh.vertices.size());
            mesh.vertices.push_back(sample(float(i)/length,2.f*j/width-1));
            if (!i || !j) continue;
            const int a = k-width-2, b = k-width-1, c = k-1;
            for (int index : {a,side > 0 ? b : c,k,k,side > 0 ? c : b,a})
                mesh.indices.push_back(static_cast<unsigned short>(index));
        }
    }
}

void eyebrow(Parts &p, float s) {
    Surface brow;
    brow.finish = Finish::Matte;
    const auto sample = [s](float t, float v, float rise, Color c) {
        const float x = s*(14+77*t);
        const float width = .15f+9*fade((1-t)*1.6f)*fade((t+.035f)*6);
        const float y = 46+6*s+9*std::sin(PI*t)+t*(s < 0 ? 4 : -10)+v*width;
        const float depth = faceDepth(x,y)+width*(.72f-.84f*v*v)+rise;
        return SurfaceVertex{V{x,y,-depth}*.001f,{},c};
    };
    sweep(brow,12,4,s,[&](float t, float v) {
        const float grain = .93f+.10f*std::sin(9*v+t*6);
        return sample(t,v,0,shade(hair,grain));
    });
    for (int i = 0; i < 5; ++i) {
        sweep(brow,4,2,s,[&](float t, float v) {
            const float u = .07f+i*.093f+t*(.21f+.037f*(i%3));
            const float h = -.23f+.16f*(i%3)+t*(1.02f+.15f*(i%2));
            const float offset = v*(.14f-.13f*t);
            return sample(u,h+offset,t*t*6+.5f,i == 2 ? shade(grey,.82f) : shade(hair,1.14f));
        });
    }
    smooth(brow);
    p.surfaces.push_back(std::move(brow));
}
void eye(Parts &p, float s) {
    inlay(p,40,18,Finish::Enamel,[s](float u, float v) {
        const float x = s*48+31.8f*u;
        const Lid lid(x,s);
        const float y = lid.centre+v*lid.opening;
        const float dx = x-s*46, dy = y-16;
        const float radius = std::sqrt(dx*dx+dy*dy);
        Color c = shade(rgb(0xf1dfae),1-.19f*v*v);
        c = mixSkin(c,rgb(0x50331b),fade((16-radius)/2));
        const Color amber = mixSkin(rgb(0xe4a234),rgb(0x784922),fade((dy+10)/20));
        c = mixSkin(c,amber,fade((14-radius)/2));
        c = mixSkin(c,ink,fade((9-radius)/2));
        c = mixSkin(c,WHITE,fade((14-(dx+3)*(dx+3)-(dy-3)*(dy-3))/11));
        if (v > .86f) c = hair;
        const float depth = faceDepth(x,y)+1.4f+2.7f*(1-u*u)*(1-v*v);
        return SurfaceVertex{V{x,y,-depth}*.001f,{},c};
    });

    eyebrow(p,s);
}

void grin(Parts &p) {
    inlay(p,44,12,Finish::Enamel,[](float u, float v) {
        const float x = 75.8f*u;
        const Smile smile(x);
        const float y = smile.centre+v*smile.opening;
        const float depth = faceDepth(x,y)+1.4f;
        const bool tooth = v > .02f && v < .96f && std::abs(u) < .86f;
        const bool fang = std::abs(x-44-(y+77)*.21f) < 3-.22f*(y+76) && v < .60f;
        const Color color = tooth || fang ? paper : v < -.62f ? rgb(0x893e32) : rgb(0x39201c);
        return SurfaceVertex{V{x,y,-depth}*.001f,{},color};
    });
}
void templeHair(Surface &locks, float s) {
    // Stay on the skull while the locks curve around the ear. Offset the ends
    // along the sweep so the hair thins gradually at the temple and nape.
    const auto strand = [s](float t, float v, float lift, float silver) {
        const float arc = std::sin(PI*t);
        const float edge = 1-v*v;
        const float ruffle = .041f*std::sin(16*v+s)+.038f*std::sin(9*v+2*t);
        const float nape = fade((t-.58f)/.42f);
        const float angle = Lerp(-.29f,PI/2,t)+(.10f*v-.17f*edge+ruffle)*(1-nape);
        const float height = 54+22*arc*(1-nape)-56*fade(t)+v*(14+13*arc+6*fade(4*t));
        const float y = height+(1-nape)*(6*std::sin(6*t+3*v+s)+14*arc);
        const float roots = fade(4*t-.35f*v*v)*(1-.60f*nape);
        const float ripple = std::sin(11*v+3*t+s*(1-nape))+.5f*std::sin(21*v-5*t);
        const float depth = -2+roots*(2+edge*(10+1.2f*ripple))+lift;
        const float a = s*std::cos(angle), b = std::sin(angle);
        const V point = skull(a,-b,y).point+V{a,0,b}*(depth*.001f);
        const float tone = .45f+.16f*std::sin(5*v-3*t+s*(1-nape))+.08f*ripple+silver;
        const Color pepper = mixSkin(hair,grey,std::clamp(tone,0.f,1.f));
        const float cover = fade(.11f+roots*edge*1.5f+lift*.24f)*fade((depth+1)/4);
        return SurfaceVertex{point,{},mixSkin(shade(olive,.91f),pepper,cover)};
    };
    sweep(locks,18,8,s,[&](float t, float v) {
        return strand(t,v,0,0);
    });
    for (int i = 0; i < 13; ++i) {
        const float seed = i*2.4f+s;
        const float start = .08f+.16f*std::sin(seed);
        const float finish = .84f+.14f*std::cos(3*seed);
        const float level = -.86f+1.72f*i/12;
        sweep(locks,7,2,s,[&](float t, float v) {
            const float width = (.049f+.019f*std::cos(seed))*(1.04f-t);
            const float u = Lerp(start,finish,t);
            const float height = level+.16f*std::sin(5*t+seed)+v*width;
            const float lift = -1.2f+4*fade(t*4)+t*t*(.6f+2*std::sin(seed));
            return strand(u,height,lift-.4f*v*v,.23f*std::cos(seed));
        });
    }
}

void crownHair(Surface &locks) {
    // A triangular section stays visible in profile even where a wisp bends over.
    for (int i = 0; i < 5; ++i) {
        const float phase = i*2.4f;
        const V root{-18.f+4*i,135,10+6*std::sin(phase)};
        const V lift{-10+14*std::cos(phase),47+10*std::sin(phase),-11+15*std::sin(phase)};
        const V tip{33+18*std::sin(phase),15+14*std::cos(phase),9+18*std::cos(phase)};
        const Color c = mixSkin(hair,grey,.45f+.29f*std::sin(phase));
        for (int j = 0; j <= 8; ++j) {
            const float t = j/8.f;
            const float width = (2.4f+.5f*std::cos(phase))*(1.04f-t);
            const V centre = root+lift*(2*t*(1-t))+tip*(t*t);
            const V axis = Vector3Normalize(lift*(1-2*t)+tip*t);
            const V edge = Vector3Normalize(Vector3CrossProduct(axis,front));
            const V normal = Vector3CrossProduct(axis,edge);
            const int start = int(locks.vertices.size());
            for (int k = 0; k < 3; ++k) {
                const float a = 2*PI*k/3;
                const V point = centre+(edge*std::cos(a)+normal*std::sin(a))*width;
                locks.vertices.push_back({point*.001f,{},shade(c,.84f+.23f*t)});
                if (j) {
                    const int b = start+k, d = start+(k+1)%3;
                    for (int index : {b-3,d-3,b,b,d-3,d})
                        locks.indices.push_back(static_cast<unsigned short>(index));
                }
            }
        }
    }
}

void head(Parts &p) {
    faceSkin(p);
    Surface locks;
    locks.finish = Finish::Matte;
    for (float s : {-1.f,1.f}) {
        ear(p,s);
        eye(p,s);
        templeHair(locks,s);
    }
    grin(p);
    crownHair(locks);
    smooth(locks);
    p.surfaces.push_back(std::move(locks));
}
void overalls(Parts &hips, Parts &chest) {
    hips.loft({},{{-.098f,.109f,.086f},{-.068f,.174f,.126f},{-.013f,.192f,.147f},
                  {.045f,.187f,.149f},{.097f,.174f,.139f}},denim,Finish::Denim,24);
    hips.loft({},{{.022f,.194f,.151f},{.029f,.197f,.155f},{.068f,.193f,.153f},
                  {.073f,.188f,.149f}},boot,Finish::Leather,24);
    hips.box({0,.048f,-.155f},{.075f,.045f,.010f},brass,Finish::Brushed,.004f);
    hips.box({0,.048f,-.162f},{.053f,.029f,.006f},boot,Finish::Leather,.002f);
    for (float s : {-1.f,1.f}) {
        const Pose pouch{{s*.189f,.003f,.006f},ry(s*PI/2)};
        hips.loft(pouch,{{-.073f,.040f,.016f},{-.063f,.057f,.031f},
                         {.022f,.056f,.032f},{.042f,.053f,.025f}},boot,Finish::Leather,12,.51f);
        hips.loft(pouch,{{-.008f,.051f,.035f},{.018f,.059f,.038f},{.046f,.054f,.031f}},
                  shade(boot,1.3f),Finish::Leather,12,.51f);
        hips.ball(pouch.point({0,.005f,.036f}),{.013f,.013f,.013f},brass,Finish::Metal,identity,8);
    }
    for (int i = 0; i < 3; ++i) {
        const V base{.192f,.030f,.024f*i-.017f};
        const V tip = base+V{.013f,.085f+.015f*(i%2),.016f*(i-1)};
        hips.rod(base,tip,.005f,steel,Finish::Brushed);
        hips.rod(tip-up*.044f,tip,.012f,i ? cuff : rgb(0xb15132),Finish::Rubber,10,.84f);
    }
    chest.loft({},{{-.175f,.168f,.129f},{-.106f,.190f,.150f,0,-.013f},
                   {-.034f,.205f,.159f,0,-.012f},{.052f,.201f,.148f},
                   {.114f,.207f,.134f,0,.009f},{.158f,.162f,.109f,0,.012f},
                   {.182f,.090f,.074f,0,.007f}},canvas,Finish::Cloth,24);
    chest.loft({},{{.151f,.099f,.086f},{.185f,.083f,.074f},{.198f,.075f,.068f}},
               shade(canvas,.77f),Finish::Cloth,18);
    chest.loft({},{{-.174f,.179f,.144f},{-.119f,.195f,.155f,0,-.012f},
                   {-.066f,.208f,.162f,0,-.012f},{-.027f,.208f,.163f,0,-.012f}},
               denim,Finish::Denim,24);
    chest.loft({},{{-.073f,.134f,.018f,0,-.155f},{-.012f,.143f,.019f,0,-.157f},
                   {.056f,.124f,.017f,0,-.139f},{.081f,.119f,.015f,0,-.132f}},
               denim,Finish::Denim,20,.48f);
    for (float s : {-1.f,1.f}) {
        chest.loft({{s*.104f,0,0}},{{.044f,.022f,.009f,0,-.141f},{.089f,.024f,.010f,0,-.119f},
                   {.143f,.022f,.012f,s*.009f,-.082f},{.171f,.022f,.038f,s*.009f,-.023f},
                   {.177f,.020f,.031f,s*.004f,.007f}},faded,Finish::Denim,12,.53f);
        chest.loft({},{{-.060f,.026f,.011f,s*.051f,.154f},{.058f,.024f,.013f,s*.080f,.141f},
                   {.112f,.023f,.014f,s*.097f,.136f},{.148f,.023f,.016f,s*.105f,.105f},
                   {.175f,.021f,.045f,s*.109f,.056f}},
                   denim,Finish::Denim,12,.56f);
        chest.cylinder({s*.101f,.065f,-.151f},.011f,.008f,brass,Finish::Metal,rx(PI/2),12);
        chest.box({s*.107f,.104f,-.114f},{.049f,.018f,.011f},steel,Finish::Brushed,.003f,rx(.5f));
    }
    chest.loft({},{{-.062f,.136f,.012f,0,.148f},{.004f,.123f,.014f,0,.149f},
                   {.058f,.109f,.012f,0,.145f}},denim,Finish::Denim,18,.49f);
    line(chest,{{-.092f,.047f,.155f},{0,.047f,.159f},{.092f,.047f,.155f}},.0015f,trim);
    const Pose patch{{0,.035f,-.169f},compose(ry(PI),rx(-.28f))};
    chest.box(patch.pos,{.152f,.046f,.007f},trim,Finish::Canvas,.003f,patch.rot);
    chest.mark(patch.at({0,0,.004f}),{.136f,.031f},"GRUMBO",navy,true);
    chest.loft({},{{-.092f,.050f,.009f,0,-.173f},{-.074f,.082f,.010f,0,-.175f},
                   {-.018f,.084f,.010f,0,-.174f},{-.010f,.083f,.012f,0,-.174f}},
               faded,Finish::Denim,14,.48f);
    line(chest,{{-.078f,-.021f,-.185f},{0,-.019f,-.187f},{.078f,-.021f,-.185f}},.0016f,trim);
    chest.cylinder({-.059f,-.004f,-.182f},.004f,.039f,rgb(0xb64c2e),Finish::Plastic,rz(.1f),8);
}

void sleeve(Parts &upper, Parts &lower, float s) {
    upper.loft({},{{-.078f,.062f,.061f},{-.060f,.067f,.065f},
                   {.008f,.073f,.073f},{.108f,.082f,.082f},{.154f,.067f,.067f,-s*.011f},
                   {.177f,.047f,.048f,-s*.015f},{.190f,.027f,.026f,-s*.018f},
                   {.193f,.009f,.009f,-s*.019f}},canvas,Finish::Cloth,18,.89f);
    upper.loft({},{{-.078f,.070f,.068f},{-.070f,.074f,.071f},{-.042f,.072f,.071f}},
               shade(canvas,1.18f),Finish::Cloth,16);
    upper.loft({},{{-.112f,.060f,.059f},{-.078f,.059f,.060f},{-.052f,.055f,.054f}},
               olive,Finish::Skin,18,.88f);
    lower.loft({},{{-.059f,.041f,.042f},{-.024f,.054f,.055f},{.054f,.064f,.067f},
                   {.096f,.062f,.063f}},olive,Finish::Skin,18,.88f);
    joinContours(upper.lofts.back(),arm,lower.lofts.back(),forearm);
    lower.loft({},{{-.145f,.045f,.044f},{-.104f,.047f,.045f},{-.044f,.061f,.058f},
                   {-.015f,.064f,.063f}},rubber,Finish::Rubber,16);
    lower.loft({},{{-.034f,.064f,.061f},{-.022f,.069f,.066f},{-.012f,.067f,.064f}},
               cuff,Finish::Rubber,16);
    const V centre{0,-forearm/2-palm,0};
    lower.ball(centre+V{s*.015f,.009f,0},{.083f,.112f,.100f},rubber,Finish::Rubber,identity,14);
    for (int i = 0; i < 4; ++i) {
        const float z = -.033f+i*.022f;
        const float bend = .046f-.005f*std::abs(i-1);
        lower.loft({centre+V{0,0,z}},{{-bend-.012f,.011f,.008f,-s*.016f},
                   {-bend,.030f,.012f,-s*.005f},{-bend+.014f,.026f,.012f,s*.015f},
                   {-.005f,.014f,.011f,s*.031f}},shade(rubber,1-.024f*i),Finish::Rubber,10,.88f);
    }
    lower.ball(centre+V{-s*.026f,.007f,-.026f},{.039f,.070f,.039f},
               rubber,Finish::Rubber,rz(-s*.5f),12);
}

constexpr float bootPitch = .245f;
constexpr V soleCentre{0,-.078f,-.042f};

void trouser(Parts &upper, Parts &lower, float s) {
    upper.loft({},{{-.110f,.076f,.082f},
                   {-.032f,.086f,.093f},{.099f,.097f,.112f},{.159f,.079f,.085f}},
               denim,Finish::Denim,18);
    lower.loft({},{{-.134f,.069f,.073f},{-.099f,.078f,.081f},{-.074f,.071f,.072f},
                   {.037f,.082f,.085f},{.111f,.076f,.076f}},denim,Finish::Denim,18);
    joinContours(upper.lofts.front(),thigh,lower.lofts.back(),shin);
    lower.loft({},{{-.127f,.078f,.079f},{-.118f,.080f,.083f},{-.086f,.080f,.084f}},
               faded,Finish::Denim,16);
    lower.loft({},{{.065f,.041f,.012f,0,-.075f},{.090f,.065f,.021f,0,-.073f},
                   {.157f,.067f,.023f,0,-.071f},{.184f,.039f,.013f,0,-.062f}},
               navy,Finish::Canvas,14,.6f);
    const Pose shoe = Pose{{0,-shin/2,0},rx(bootPitch)}.at(soleCentre);
    lower.loft(shoe,{{0,.071f,.126f},{.009f,.076f,.129f},{.031f,.076f,.127f}},
               sole,Finish::Rubber,20,.62f);
    lower.loft(shoe,{{.026f,.075f,.126f},{.050f,.074f,.124f},{.068f,.066f,.112f,0,.003f},
                     {.079f,.065f,.085f,0,.026f},{.125f,.066f,.070f,0,.042f}},
               boot,Finish::Leather,20,.69f);
    for (int i = 0; i < 3; ++i)
        lower.rod(shoe.point({-.037f,.081f+i*.011f,-.050f+i*.009f}),
                  shoe.point({.037f,.082f+i*.011f,-.050f+i*.009f}),.004f,trim,Finish::Cloth,7);
    lower.box(shoe.point({s*.072f,.048f,.025f}),{.006f,.014f,.042f},brass,Finish::Metal,.002f);
}
void tray(Parts &p, Color color, Finish finish) {
    p.loft({},{{-.017f,.158f,.105f},{-.012f,.177f,.118f},{.005f,.183f,.123f},
               {.012f,.182f,.122f}},color,finish,24,.47f);
    p.loft({},{{.011f,.170f,.112f},{.013f,.170f,.112f}},shade(color,.74f),finish,24,.48f);
    for (float s : {-1.f,1.f})
        p.rod({s*handle,0,-.059f},{s*handle,0,.059f},.013f,boot,Finish::Leather,10);
}

void files(Parts &p) {
    tray(p,boot,Finish::Leather);
    constexpr Color folders[] = {rgb(0xd79c49),rgb(0x527875),rgb(0xa85946),rgb(0x6e8aa2)};
    for (int i = 0; i < 17; ++i) {
        const float turn = .072f*std::sin(i*3.71f)+(i == 16 ? .34f : 0);
        const float shift = .010f*std::sin(i*1.52f)+.005f*i;
        const Pose folder{{shift,.014f+i*.049f,.007f*std::cos(i*4.2f)},ry(turn)};
        p.loft(folder,{{0,.154f,.106f},{.006f,.154f,.106f}},folders[i%4],Finish::Canvas,12,.26f);
        p.loft(folder,{{.006f,.149f,.102f},{.025f,.150f,.102f,.002f},
                       {.026f,.147f,.101f},{.043f,.149f,.102f}},
               shade(paper,1-.033f*(i%3)),Finish::Paper,12,.25f);
        p.loft(folder,{{.043f,.154f,.106f},{.049f,.154f,.106f}},folders[i%4],Finish::Canvas,12,.26f);
        p.box(folder.point({-.092f+.059f*(i%4),.042f,-.112f}),{.048f,.006f,.021f},
              folders[i%4],Finish::Paper,0,folder.rot);
        if (i%3 == 0) p.mark(folder.at({0,.025f,-.103f},ry(PI)),{.089f,.017f},"URGENT",ink,true);
    }
}

void crate(Parts &p) {
    constexpr Color plastic = rgb(0x486766);
    tray(p,plastic,Finish::Plastic);
    for (float s : {-1.f,1.f}) {
        p.box({0,.070f,s*.109f},{.324f,.122f,.012f},plastic,Finish::Plastic,.005f);
        p.box({s*.157f,.070f,0},{.012f,.122f,.215f},plastic,Finish::Plastic,.005f);
        p.rod({-.160f,.13f,s*.111f},{.160f,.13f,s*.111f},.009f,navy,Finish::Plastic);
        p.rod({s*.16f,.13f,-.111f},{s*.16f,.13f,.111f},.009f,navy,Finish::Plastic);
        for (int i = -3; i <= 3; ++i)
            p.rod({i*.044f,.017f,s*.116f},{i*.044f,.127f,s*.116f},.003f,navy,Finish::Plastic);
    }
    p.box({0,.073f,-.121f},{.166f,.061f,.005f},paper,Finish::Paper);
    p.mark({{0,.073f,-.124f},ry(PI)},{.144f,.035f},"COURRIER",ink,true);
}

void coffee(Parts &p) {
    tray(p,steel,Finish::Brushed);
    constexpr Color white = rgb(0xf6f7f5);
    for (float s : {-1.f,1.f}) {
        const Pose cup{{s*.074f,.055f,0},ry(s < 0 ? PI : 0)};
        p.loft(cup,{{-.042f,.037f,.037f},{-.038f,.054f,.054f},{-.032f,.058f,.058f}},
               white,Finish::Ceramic,24,.98f);
        p.cylinder(cup.pos,.028f,.068f,white,Finish::Ceramic,identity,28,1.14f);
        p.cylinder(cup.point({0,.034f,0}),.032f,.003f,white,Finish::Ceramic,identity,28);
        p.cylinder(cup.point({0,.0356f,0}),.029f,.0009f,rgb(0x75462c),Finish::Enamel,identity,28);
        const auto arc = [&](float angle) {
            return cup.point({.026f+.022f*std::cos(angle),.001f+.019f*std::sin(angle),0});
        };
        for (int j = -5; j < 5; ++j)
            p.rod(arc(.32f*j),arc(.32f*(j+1)),.0045f,white,Finish::Ceramic,8);
        for (float yaw : {0.f,PI}) p.froment(cup.at({},ry(yaw)),.030f,.058f);
    }
}

void mop(Parts &p) {
    p.cylinder({0,.592f,0},.013f,1.108f,rgb(0xc39660),Finish::Wood,identity,14);
    p.cylinder({0,1.125f,0},.017f,.065f,navy,Finish::Rubber);
    p.loft({},{{-.004f,.059f,.059f},{.018f,.053f,.053f},{.055f,.025f,.025f},
               {.086f,.021f,.021f}},rgb(0x438683),Finish::Plastic,20,.96f);
    p.cylinder({0,.061f,0},.025f,.018f,steel,Finish::Brushed);
    for (int i = 0; i < 40; ++i) {
        const Pose strand{{},ry(i*2.4f)};
        const float end = .074f+.013f*(i%5);
        const Color cotton = shade(paper,.78f+.05f*(i%5));
        p.loft(strand,{{-.070f,.009f,.009f,end,.006f},{-.064f,.021f,.011f,end-.012f,.003f},
                        {-.053f,.024f,.011f,end-.027f,-.004f},
                        {-.028f,.017f,.010f,.056f,.003f},{.003f,.012f,.009f,.037f}},
               cotton,Finish::Cloth,8,.9f);
    }
}

} // namespace

Staff makeGrumbo() {
    Staff model;
    model.sizes = {V{.36f,.18f,.28f},V{.38f,.35f,.29f},V{.235f,.268f,.245f},
                   V{.14f,arm,.14f},V{.115f,forearm,.115f},V{.14f,arm,.14f},V{.115f,forearm,.115f},
                   V{.173f,thigh,.19f},V{.146f,shin,.152f},V{.173f,thigh,.19f},V{.146f,shin,.152f}};
    model.bind({0,.244f,0},{0,.321f,-.068f},{.194f,.102f,0},{.094f,0,0});
    overalls(model.body[Hips],model.body[Chest]);
    head(model.body[Head]);
    sleeve(model.body[LArm],model.body[LForearm],-1);
    sleeve(model.body[RArm],model.body[RForearm],1);
    trouser(model.body[LThigh],model.body[LShin],-1);
    trouser(model.body[RThigh],model.body[RShin],1);
    return model;
}

Parts makeBurden(Errand job) {
    Parts p;
    switch (job) {
        case Errand::Mop: mop(p); break;
        case Errand::Collect: crate(p); break;
        case Errand::Deliver: files(p); break;
        case Errand::Coffee: coffee(p); break;
    }
    return p;
}

namespace {

Q frame(V x, V y, V z) {
    return QuaternionNormalize(QuaternionFromMatrix({
        x.x,y.x,z.x,0,
        x.y,y.y,z.y,0,
        x.z,y.z,z.z,0,
        0,0,0,1
    }));
}

Pose limb(V start, V end, float length) {
    const V y = Vector3Normalize(start-end);
    const V z = Vector3Normalize(Vector3CrossProduct(across,y));
    return {start-y*(length/2),frame(Vector3CrossProduct(y,z),y,z)};
}

V joint(V start, V goal, V pole, float a, float b) {
    const V axis = Vector3Normalize(goal-start);
    const V bend = Vector3Normalize(pole-axis*Vector3DotProduct(pole,axis));
    const float d = std::clamp(Vector3Distance(goal,start),std::abs(a-b)+.001f,a+b-.001f);
    const float along = (a*a-b*b+d*d)/(2*d);
    return start+axis*along+bend*std::sqrt(std::max(0.f,a*a-along*along));
}

void step(Skeleton &bones, bool right, float phase, float walk) {
    const float s = right ? 1.f : -1.f;
    const V hip = bones[Hips].point({s*.094f,0,0});
    const float swing = std::max(0.f,s*std::cos(phase));
    const float lift = .052f*walk*swing*swing;
    V ankle{s*.111f,.078f+lift,-.023f-s*.135f*walk*std::sin(phase)};
    // The sole is rigid with the shin. Compensate for toe and heel roll.
    float low = .066f, high = .28f;
    for (int i = 0; i < 12; ++i) {
        ankle.y = (low+high)*.5f;
        const V knee = joint(hip,ankle,front,thigh,shin);
        const Q q = limb(knee,ankle,shin).rot;
        const V localUp = rotate(QuaternionInvert(compose(q,rx(bootPitch))),up);
        const float support = std::abs(localUp.x)*.071f+std::abs(localUp.z)*.126f;
        if (ankle.y+Vector3DotProduct(localUp,soleCentre) < lift+support) low = ankle.y;
        else high = ankle.y;
    }
    const V knee = joint(hip,ankle,front,thigh,shin);
    bones[right ? RThigh : LThigh] = limb(hip,knee,thigh);
    bones[right ? RShin : LShin] = limb(knee,ankle,shin);
}

Pose load(Errand job, float t, float work, float bob, float sway, float flinch) {
    const float cycle = .5f+.5f*std::sin(3.2f*t);
    const float reach = work*(.38f+.62f*cycle);
    if (job == Errand::Mop) {
        const float sweep = work*std::sin(t*3.6f);
        const float x = -.354f+.169f*work-.29f*sweep;
        const float z = .32f-.23f*work+.018f*std::sin(t*7.2f)*work;
        const float tilt = std::sqrt(x*x+z*z);
        const V axis{x,std::sqrt(1-tilt*tilt),z};
        const float clearance = .070f*axis.y+.133f*tilt;
        const V base{.205f-.086f*work+.277f*sweep+sway,clearance+(1-work)*(.083f+bob)+.03f*flinch,
                     -.744f+.218f*work+.014f*std::cos(t*3.6f)*work+.056f*flinch};
        return {base,QuaternionFromVector3ToVector3(up,axis)};
    }
    V centre{sway,.793f+bob+.044f*flinch,-.377f+.033f*flinch};
    if (job == Errand::Collect) centre = centre+V{0,.10f*reach,-.165f*reach};
    if (job == Errand::Deliver) centre = centre+V{.125f,.070f*reach,-.087f-.063f*reach};
    if (job == Errand::Coffee) centre = centre+V{0,.028f-.064f*reach,-.113f*reach};
    return {centre,rz((job == Errand::Deliver ? -.034f : 0)+sway*.75f+.046f*flinch)};
}

V grip(const Pose &forearmPose) {
    return forearmPose.point({0,-forearm/2-palm,0});
}

} // namespace

Skeleton animateGrumbo(Pose feet, float time, float distance, float walk, Errand job,
                       float work, float look, float flinch, const Pose *cartPose) {
    const float phase = distance*(2*PI/.88f);
    const float sway = .020f*walk*std::cos(phase);
    const float bob = .004f*std::sin(time*2.7f)+.011f*walk*std::cos(2*phase);
    const float sweep = job == Errand::Mop ? work*std::sin(time*3.6f) : 0;
    const float turn = .067f*walk*std::sin(phase);
    const float lean = .125f+.055f*walk+work*(.117f+.039f*std::sin(time*3.2f))-.22f*flinch;
    const float yaw = std::clamp(look,-1.13f,1.13f);
    Skeleton bones;
    bones[Hips] = {{sway,.648f+bob-.023f*flinch,0},ry(turn)};
    step(bones,false,phase,walk);
    step(bones,true,phase,walk);
    const Q spine = compose(ry(-turn-.14f*sweep),compose(rx(-lean),rz(.04f*flinch-sway)));
    const V waist = bones[Hips].point({0,.077f,0});
    bones[Chest] = {waist+rotate(spine,{0,.167f,0}),spine};
    const Pose neck = bones[Chest].at({0,.203f,-.026f});
    const float peek = !cartPose && job == Errand::Deliver ? -.048f : 0;
    bones[Head] = neck.at({peek,.118f,-.042f},
                          compose(ry(yaw+.06f*std::sin(time*1.6f)-.15f*sweep),
                                  compose(rx(.15f+.09f*flinch-.08f*work),rz(-peek+.03f*std::sin(time*2)))));
    const Pose burden = cartPose ? Pose{} : load(job,time,work,bob,sway,flinch);
    for (bool right : {false,true}) {
        const float s = right ? 1.f : -1.f;
        const V shoulder = bones[Chest].point({s*.194f,.102f,0});
        const V goal = cartPose ? feet.local(cartPose->point(cart::handle+V{s*.22f,0,0}))
                                : burden.point(job == Errand::Mop ? V{0,right ? lowerGrip : upperGrip,0}
                                                                  : V{s*handle,0,0});
        const V elbow = joint(shoulder,goal,{s*.65f,-1,.4f},arm,forearm+palm);
        bones[right ? RArm : LArm] = limb(shoulder,elbow,arm);
        bones[right ? RForearm : LForearm] = limb(elbow,goal,forearm);
    }
    for (auto &bone : bones) bone = feet*bone;
    return bones;
}

Pose burdenPose(const Skeleton &bones, Errand job) {
    const V left = grip(bones[LForearm]), right = grip(bones[RForearm]);
    const Q reference = bones[Hips].rot;
    const V vertical = rotate(reference,up);
    if (job == Errand::Mop) {
        const V axis = Vector3Normalize(left-right);
        return {right-axis*lowerGrip,compose(QuaternionFromVector3ToVector3(vertical,axis),reference)};
    }
    const V x = Vector3Normalize(right-left);
    const V z = Vector3Normalize(Vector3CrossProduct(x,vertical));
    return {(left+right)*.5f,frame(x,Vector3CrossProduct(z,x),z)};
}

} // namespace office
