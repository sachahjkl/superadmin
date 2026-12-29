#include "effects.hpp"
#include "building.hpp"
#include "visibility.hpp"

#include <optional>
#include <rlgl.h>

namespace office {
namespace {

constexpr size_t particleLimit = 640, markLimit = 96, beamLimit = 32;
constexpr float tau = 2*PI;
constexpr uint32_t initialSeed = 0x6a09e667;

float unit(float value) { return std::clamp(value,0.0f,1.0f); }
float mix(float a, float b, float t) { return a+(b-a)*t; }
float square(float value) { return value*value; }

bool validPoint(V v) {
    constexpr float limit = 1e6f;
    return std::abs(v.x) <= limit && std::abs(v.y) <= limit && std::abs(v.z) <= limit;
}

V direction(V v, V fallback = up) {
    const float largest = std::max({std::abs(v.x),std::abs(v.y),std::abs(v.z)});
    if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z) || largest < 1e-8f)
        return fallback;
    return Vector3Normalize(v/largest);
}

struct Plane {
    V normal, right, vertical;
    explicit Plane(V normal) : normal(normal) {
        const V reference = std::abs(normal.y) > .98f ? front : up;
        right = Vector3Normalize(Vector3CrossProduct(reference,normal));
        vertical = Vector3CrossProduct(normal,right);
    }
};

Color opacity(Color color, float alpha) {
    color.a = static_cast<unsigned char>(color.a*unit(alpha));
    return color;
}

Color multiply(Color color, Color tint) {
    return {static_cast<unsigned char>(color.r*tint.r/255),
            static_cast<unsigned char>(color.g*tint.g/255),
            static_cast<unsigned char>(color.b*tint.b/255),
            static_cast<unsigned char>(color.a*tint.a/255)};
}

enum class ShapeFX { Chip, Shard, Spark, Cloud, Drop, Sheet, Brass, Ribbon, Mote, Ring, Flash, Label };
enum class Tile { Solid, Glow, Cloud, Hole, Paper, Flash, Spill, Splash, Runoff, Foam, Staple, Approved, Refused, Count };
constexpr int tileSize = 64, stampWidth = 3*tileSize;
constexpr int tileWidth(Tile tile) {
    return tile >= Tile::Approved ? stampWidth : tileSize;
}
constexpr int tileStart(Tile tile) {
    return int(tile)*tileSize + (tile == Tile::Refused ? stampWidth-tileSize : 0);
}
constexpr int atlasWidth = tileStart(Tile::Refused)+stampWidth;

struct Particle {
    V origin, velocity, normal;
    float age, life, size, gravity, drag, phase, spin;
    Color color;
    ShapeFX shape;
};


struct Trace {
    Beam beam;
    float age, life;
};

struct Cable { V from, to; };

template<class T, size_t capacity>
struct Pool {
    std::array<T,capacity> entries{};
    size_t size = 0, replace = 0;

    void push(T entry) {
        if (size < capacity) {
            entries[size++] = entry;
        } else {
            entries[replace] = entry;
            replace = (replace+1)%capacity;
        }
    }

    void update(float dt) { update(dt, [](const T &) { return false; }); }

    template<class Contact>
    void update(float dt, Contact contact) {
        for (size_t i = 0; i < size;) {
            T &entry = entries[i];
            if (dt >= entry.life-entry.age || contact(entry)) {
                entry = entries[--size];
            } else {
                entry.age += dt;
                ++i;
            }
        }
        if (!size) replace = 0;
    }

    void clear() { size = replace = 0; }
};

struct Surface {
    V centre, x, y;
};

struct Decal {
    HitKind kind;
    int index;
    Bone bone;
    Surface local, world;
    Tile tile;
    float age, life;

    std::optional<Pose> target(const Floor &floor) const {
        switch (kind) {
            case HitKind::Wall: return Pose{};
            case HitKind::Object:
                if (floor.physics.present(index)) return floor.physics.object(index);
                break;
            case HitKind::Person:
                if (size_t(index) < floor.staff.size() && unsigned(bone) < BoneCount)
                    return floor.staff[index].bones[bone];
                break;
            case HitKind::Miss: break;
        }
        return {};
    }

    bool attach(const Hit &hit, const Floor &floor, V right, float angle, float radius, float aspect) {
        const auto pose = target(floor);
        if (!pose || !validPoint(hit.point) || !validPoint(hit.normal) || Vector3LengthSqr(hit.normal) < 1e-8f)
            return false;
        const Plane plane(direction(hit.normal));
        const V n = plane.normal;
        const V tangent = std::abs(n.y) > .75f
            ? direction(right-n*Vector3DotProduct(n,right),plane.right) : plane.right;
        const V x = tangent*std::cos(angle)+Vector3CrossProduct(n,tangent)*std::sin(angle);
        world = {hit.point,x*radius,Vector3CrossProduct(n,x)*(radius*aspect)};
        const Q inverse = QuaternionInvert(pose->rot);
        local = {pose->local(world.centre),rotate(inverse,world.x),rotate(inverse,world.y)};
        return true;
    }

    bool follow(const Floor &floor) {
        if (kind == HitKind::Wall) return true;
        const auto pose = target(floor);
        if (!pose) return false;
        world = {pose->point(local.centre),rotate(pose->rot,local.x),rotate(pose->rot,local.y)};
        return true;
    }
};

bool hardSurface(const Entity &object) {
    return object.contactFinish() == Finish::Metal;
}

struct Burst {
    ShapeFX shape;
    int count;
    float life, size, speed, spread, gravity, drag;
    Color color;
};

// Condensed capitals leave room for the acute accent and both side stars.
bool capital(char32_t letter, int x, int y) {
    if (x < 0 || x >= 16) return false;
    if (letter == U'É' && y < 0) return y >= -6 && y <= -2 && x+y >= 2 && x+y <= 7;
    if (y < 0 || y >= 26) return false;
    const int edge = std::min(x,15-x);
    const int end = std::min(y,25-y);
    switch (letter) {
        case 'A': return edge >= (25-y)/5 && (edge < 9-(y+2)/5 || (y >= 16 && y < 21));
        case 'C': return edge+end >= 3 && (x < 5 || end < 5 || (x >= 11 && end < 9));
        case 'E': case U'É': case 'F':
            return x < 5 || y < 5 || (x < 14 && y >= 10 && y < 15) || (letter != 'F' && y >= 21);
        case 'P': case 'R':
            return x < 5 || (y < 16 && 15-x+std::min(y,15-y) >= 3 && (y < 5 || y >= 11 || x >= 11))
                   || (letter == 'R' && y >= 15 && std::abs(x-9-(y-15)/2) <= 2);
        case 'T': return y < 5 || (x >= 5 && x <= 10);
        case 'U': return edge+25-y >= 3 && (edge < 5 || y >= 21);
        case 'S': return edge+end >= 3 && (end < 5 || (y >= 10 && y < 16 && edge+std::min(y-10,15-y) >= 2)
                                          || (y <= 12 ? x < 5 : x >= 11));
        default: return false;
    }
}

Color impression(bool approved, int x, int y, float grit) {
    const int edge = std::min(x,stampWidth-1-x), end = std::min(y,tileSize-1-y);
    const int depth = std::min({edge,end,(edge+end-2)/2});
    if (depth < 2) return BLANK;
    bool ink = depth < 7 || (depth >= 9 && depth < 11);
    const std::u32string_view word = approved ? U"ACCEPTÉ" : U"REFUSÉ";
    const int column = x-(stampWidth-(int(word.size())*19-3))/2;
    if (column >= 0 && column/19 < int(word.size()))
        ink |= capital(word[column/19],column%19,y-22);
    if (edge >= 12 && edge <= 26 && std::abs(y-32) <= 7) {
        const float angle = std::atan2(float(edge-19),float(32-y));
        const float sector = std::abs(std::remainder(angle,tau/5));
        ink |= std::hypot(edge-19,y-32)*std::cos(sector-1.11f) < 3.25f;
    }
    // Small voids and patches of low pressure break up the edges of the ink.
    const float pressure = std::sin(x*.39f+y*.63f)*std::cos(y*.48f-x*.17f);
    if (ink && grit+.095f*pressure > .012f)
        return opacity(rgb(approved ? 0x007449 : 0xd83920),.91f+.08f*grit+.06f*pressure);
    return opacity(rgb(0xfff3d9),.67f+.12f*grit+.05f*pressure);
}

Color coffee(Tile tile, float u, float v, float radius, float grit) {
    const float a = std::atan2(v,u);
    const float wave = .046f*std::sin(3*a)+.026f*std::cos(7*a)+.016f*std::sin(13*a);
    const bool wall = tile == Tile::Runoff;
    const float spur = square(square(unit(std::cos(9*a+std::sin(5*a)))));
    const float rim = tile == Tile::Splash ? .55f+wave+.25f*spur : .65f+wave+.07f*std::cos(2*a);
    const float depth = rim-radius;
    const float edge = unit(1-std::abs(depth-.04f)*12);
    float alpha = unit(depth*32)*(.88f+.12f*edge);
    if (wall && v>0) {
        for (int i=-1;i<=1;++i) {
            const float length=.92f-.17f*i*i+.05f*i;
            const float x=u-.31f*i+.019f*std::sin(12*v+i);
            const float d=std::hypot(x,std::max(0.f,v-length));
            alpha=std::max(alpha,.84f*unit((.065f-d)*32));
        }
    }
    for (int i = 0; i < 14; ++i) {
        const float angle = 2.4f*i+(wall ? .7f : 0);
        const float distance = .76f+.047f*(i%4);
        const float drop = .042f+.012f*(i%5);
        const float d = square(u-distance*std::cos(angle))+square(v-distance*std::sin(angle));
        alpha = std::max(alpha,.92f*unit(2-2*d/square(drop)));
    }
    const bool glint=edge>.73f && v<-.24f && std::sin(a*14)>0;
    const Color wet=glint ? rgb(0xcb8649) : edge>.44f ? rgb(0x491903) : rgb(0x78330d);
    return opacity(wet,alpha*(.92f+.08f*grit));
}

Texture2D makeAtlas() {
    std::array<Color,atlasWidth*tileSize> pixels{};
    for (int tile = 0; tile < int(Tile::Count); ++tile) {
        for (int y = 0; y < tileSize; ++y) {
            for (int x = 0; x < tileWidth(Tile(tile)); ++x) {
                const float u = (x+.5f)/tileSize*2-1, v = (y+.5f)/tileSize*2-1;
                const float radius = std::sqrt(u*u+v*v);
                const uint32_t hash = (uint32_t(x+y*atlasWidth)+1)*0x9e3779b9u;
                const float grit = float((hash^(hash>>13)) & 255)/255;
                Color color = WHITE;
                float alpha = 1;
                switch (Tile(tile)) {
                    case Tile::Solid: break;
                    case Tile::Glow:
                        alpha = square(unit(1-radius));
                        break;
                    case Tile::Cloud: {
                        const float billows = .08f*std::sin(12*u+4*v)*std::cos(11*v-3*u)
                                            + .10f*std::sin(6*u-5*v);
                        alpha = square(unit((.83f-radius+billows)*1.45f))*(.85f+.15f*grit);
                        break;
                    }
                    case Tile::Hole: {
                        const float angle = std::atan2(v,u);
                        const float chip = radius-.06f*std::cos(5*angle)-.04f*std::sin(9*angle)-.08f*grit;
                        const float bevel=unit(1-std::abs(chip-.32f)*10);
                        const float split=square(unit(.56f*std::sin(13*angle+radius*2)+
                                                      .44f*std::sin(18*angle)+.12f));
                        color=chip<.23f ? rgb(0x231e19) : v>.15f ? rgb(0xb9a892) : rgb(0x5d5044);
                        alpha=unit((.32f-chip)*13)+bevel*mix(.56f,.92f,grit)
                            +unit((.85f-chip)*2.5f)*(split*.72f+grit*.14f);
                        break;
                    }
                    case Tile::Foam: {
                        const float curl=std::sin(15*u+3*v)*std::cos(16*v-5*u);
                        const float bubbles=std::sin(24*v+3*u)*std::sin(29*u+6*v);
                        const float depth=.66f+.14f*curl+.12f*bubbles+.09f*grit-radius;
                        color=depth<.055f || bubbles<-.85f ? rgb(0xb4d5da) : rgb(0xf1fbff);
                        alpha=unit(depth*22)*(.74f+.22f*grit);
                        break;
                    }
                    case Tile::Staple: {
                        const float tip=std::abs(std::abs(u)-.79f);
                        color=v<.02f && tip>.05f ? rgb(0xcfd9e2) : rgb(0x293841);
                        alpha=unit((.84f-std::abs(u))*48)*unit((.38f-std::abs(v))*30);
                        if (std::hypot(tip*3,v)<.52f) alpha=1;
                        break;
                    }
                    case Tile::Approved: case Tile::Refused:
                        color = impression(Tile(tile) == Tile::Approved,x,y,grit);
                        break;
                    case Tile::Spill: case Tile::Splash: case Tile::Runoff:
                        color = coffee(Tile(tile),u,v,radius,grit);
                        break;
                    case Tile::Paper:
                        if (y > 5 && y < 15 && x > 6 && x < 42) color = rgb(0x536d78);
                        if (y > 19 && y < 57 && y%8 < 2 && x > 6 && x < 55-(y%3)*5)
                            color = rgb(0xa6bac4);
                        break;
                    case Tile::Flash:
                        alpha = unit((.95f-radius)*3)
                              * unit(std::max(1-radius*2.7f,
                                  .28f/(.045f+std::min(std::abs(u),std::abs(v)))-.75f));
                        break;
                    case Tile::Count: break;
                }
                pixels[y*atlasWidth+tileStart(Tile(tile))+x] = opacity(color,alpha);
            }
        }
    }
    ::Image image{pixels.data(),atlasWidth,tileSize,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    Texture2D texture = LoadTextureFromImage(image);
    if (texture.id) {
        SetTextureFilter(texture,TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(texture,TEXTURE_WRAP_CLAMP);
    }
    return texture;
}

struct Painter {
    Pose eye;
    V right, vertical, forward;

    void quad(Tile tile, V a, V b, V c, V d, Color ab, Color cd) const {
        const float u = (tileStart(tile)+.5f)/atlasWidth;
        const float end = u+(tileWidth(tile)-1.0f)/atlasWidth;
        constexpr float top = .5f/tileSize, bottom = 1-top;
        rlCheckRenderBatchLimit(4);
        const auto vertex = [](V p, float x, float y, Color color) {
            rlColor4ub(color.r,color.g,color.b,color.a);
            rlTexCoord2f(x,y);
            rlVertex3f(p.x,p.y,p.z);
        };
        vertex(a,u,bottom,ab);
        vertex(b,end,bottom,ab);
        vertex(c,end,top,cd);
        vertex(d,u,top,cd);
    }

    void card(Tile tile, V pos, V x, V y, Color color) const {
        quad(tile,pos-x-y,pos+x-y,pos+x+y,pos-x+y,color,color);
    }

    void billboard(Tile tile, V pos, float w, float h, float angle, Color color) const {
        const float c = std::cos(angle), s = std::sin(angle);
        card(tile,pos,(right*c+vertical*s)*w,(vertical*c-right*s)*h,color);
    }

    void flare(V from,V to,float width,Color color) const {
        const V axis=to-from;
        const V centre=(from+to)*.5f;
        const V side=direction(Vector3CrossProduct(axis,eye.pos-centre),right);
        card(Tile::Glow,centre,side*width,axis*.79f,color);
    }

    void strip(V from, V to, float width, Color color, float tail = 1) const {
        if (Vector3LengthSqr(to-from) < 1e-12f) return;
        const V side = direction(Vector3CrossProduct(to-from,eye.pos-(from+to)*.5f),right)*width;
        const Color edge = opacity(color,0), head = opacity(color,tail);
        quad(Tile::Solid,from+side,to+side,to,from,edge,head);
        quad(Tile::Solid,from,to,to-side,from-side,head,edge);
    }

    void ring(V pos, V x, V y, float width, float phase, float turns, int steps, Color color) const {
        const float delta = turns*tau/steps;
        const float cosDelta = std::cos(delta), sinDelta = std::sin(delta);
        float c = std::cos(phase), s = std::sin(phase);
        V a = x*c+y*s;
        const Color edge = opacity(color,0);
        for (int i = 0; i < steps; ++i) {
            const float next = c*cosDelta-s*sinDelta;
            s = s*cosDelta+c*sinDelta;
            c = next;
            const V b = x*c+y*s;
            quad(Tile::Solid,pos+a*(1+width),pos+b*(1+width),pos+b,pos+a,edge,color);
            quad(Tile::Solid,pos+a,pos+b,pos+b*(1-width),pos+a*(1-width),color,edge);
            a = b;
        }
    }
};

V location(const Particle &p) {
    const float travel = p.age/(1+p.age*p.drag);
    V pos = p.origin+p.velocity*travel+up*(.5f*p.gravity*p.age*p.age);
    if (p.shape == ShapeFX::Chip) {
        const float height = Vector3DotProduct(pos-p.origin,p.normal);
        if (height < 0) pos = pos-p.normal*(1.36f*height);
    }
    if (p.shape == ShapeFX::Mote || p.shape == ShapeFX::Cloud) {
        const float sway = p.size*.8f*p.age;
        pos = pos+V{std::sin(p.phase+p.age*4)*sway,0,std::cos(p.phase+p.age*3)*sway};
    }
    return pos;
}

void paintCable(const Painter &paint, Cable cable) {
    const V delta = cable.to-cable.from;
    const float length = Vector3Length(delta);
    const Plane plane(delta/length);
    const float horizontal = std::hypot(delta.x,delta.z);
    const float sag = std::min(.055f,horizontal*.012f);
    const auto at = [&](float t) { return cable.from+delta*t-up*(4*sag*t*(1-t)); };
    constexpr int sides = 8, segments = 12;
    std::array<V,sides> radial;
    std::array<Color,sides> shade;
    const V light = direction({-.4f,1,.6f});
    for (int i = 0; i < sides; ++i) {
        const float angle = tau*i/sides;
        radial[i] = plane.right*std::cos(angle)+plane.vertical*std::sin(angle);
    }
    for (int i = 0; i < sides; ++i) {
        const float lightness = unit(.70f+.30f*Vector3DotProduct(light,radial[i]));
        shade[i] = ColorFromNormalized({lightness,lightness,lightness,1});
    }
    const auto tube = [&](V from, V to, float base, float tip, Color steel, bool caps) {
        for (int i = 0; i < sides; ++i) {
            const int next = (i+1)%sides;
            const V a = from+radial[i]*base, b = from+radial[next]*base;
            const V c = to+radial[next]*tip, d = to+radial[i]*tip;
            const Color color = multiply(steel,shade[i]);
            paint.quad(Tile::Solid,a,b,c,d,color,color);
            if (caps) {
                paint.quad(Tile::Solid,from,b,a,a,color,color);
                paint.quad(Tile::Solid,to,d,c,c,color,color);
            }
        }
    };
    const float fitting = std::min(.038f,length*.18f)/length;
    const float start = fitting, end = 1-fitting;
    V from = at(start);
    for (int i = 1; i <= segments; ++i) {
        const V to = at(mix(start,end,float(i)/segments));
        tube(from,to,.0026f,.0026f,rgb(0x93928b),false);
        from = to;
    }
    tube(cable.from,at(start),.010f,.004f,rgb(0x626461),true);
    tube(at(end),at(1-fitting*.36f),.004f,.010f,rgb(0x858780),true);
    tube(at(1-fitting*.36f),cable.to,.016f,.016f,rgb(0x676863),true);
}

void paintParticle(const Painter &paint, const Particle &p, V pos) {
    const float t = unit(p.age/p.life);
    const float fade = 1-t;
    const float angle = p.phase+p.age*p.spin;
    const Color color = opacity(p.color,unit(fade*3.1f));
    switch (p.shape) {
        case ShapeFX::Cloud: {
            const float size = p.size*mix(.48f,2.1f,std::sqrt(t));
            paint.billboard(Tile::Cloud,pos,size,size*.87f,p.phase+p.age*p.spin*.19f,
                            opacity(p.color,(.27f+.73f*unit(t*9))*square(fade)));
            break;
        }
        case ShapeFX::Spark:
        case ShapeFX::Drop: {
            const float size = p.size*(.4f+.6f*fade);
            const V speed = p.velocity/square(1+p.age*p.drag)+up*(p.gravity*p.age);
            paint.strip(pos-speed*(p.shape == ShapeFX::Drop ? .014f : .024f)-p.normal*.001f,
                        pos,size,opacity(color,.75f));
            paint.billboard(Tile::Glow,pos+direction(paint.eye.pos-pos)*.002f,
                            size*2.8f,size*2.8f,angle,color);
            break;
        }
        case ShapeFX::Chip:
        case ShapeFX::Shard:
        case ShapeFX::Sheet:
        case ShapeFX::Brass:
        case ShapeFX::Ribbon: {
            const Q turn = p.shape==ShapeFX::Brass
                ? compose(ry(.65f*std::sin(angle)),rz(angle*1.21f)) : compose(ry(angle*.87f),rx(angle));
            const V length = rotate(turn,{p.size,0,0});
            const V y = rotate(turn,{0,p.size,0});
            const V z = rotate(turn,{0,0,1});
            const float light = .64f+.36f*std::abs(z.y);
            const Color shade = multiply(color,ColorFromNormalized({light,light,light,1}));
            const V x = Vector3DotProduct(z,paint.eye.pos-pos) >= 0 ? length : length*-1;
            if (p.shape == ShapeFX::Sheet) {
                paint.card(Tile::Paper,pos,x*.72f,y,color);
            } else if (p.shape == ShapeFX::Brass) {
                const V base=pos-length, mouth=pos+length;
                const Color dark=multiply(color,rgb(0x443425));
                const Color bright=rgb(0xffe09b,color.a);
                const auto edge=[&](float a) { return (y*std::cos(a)+z*(p.size*std::sin(a)))*.41f; };
                V a=edge(0);
                for (int i=1;i<=10;++i) {
                    const V b=edge(i*PI*.2f);
                    const V n=Vector3Normalize(a+b);
                    const float light=Vector3DotProduct(n,rotate(paint.eye.rot,{-.36f,.72f,.55f}));
                    const Color side=light>.78f ? bright : light>.25f ? color : light>-.46f ? shade : dark;
                    paint.quad(Tile::Solid,base+a,base+b,mouth+b,mouth+a,side,side);
                    paint.quad(Tile::Solid,mouth+a,mouth+b,mouth+b*.73f,mouth+a*.73f,bright,color);
                    paint.quad(Tile::Solid,mouth+a*.73f,mouth+b*.73f,mouth,mouth,dark,dark);
                    paint.quad(Tile::Solid,base+b,base+a,base,base,shade,color);
                    a=b;
                }
            } else if (p.shape == ShapeFX::Chip) {
                const V a=pos-x*.68f-y*.21f,b=pos+x*.45f-y*.52f,c=pos+x*.75f+y*.14f,d=pos-x*.32f+y*.53f;
                const Color dark=multiply(shade,rgb(0x948677));
                paint.quad(Tile::Solid,a,b,c,d,dark,shade);
                paint.quad(Tile::Solid,d,c,c+y*.17f,d+y*.27f,shade,color);
            } else if (p.shape == ShapeFX::Ribbon) {
                paint.card(Tile::Solid,pos,x*.3f,y,shade);
            } else {
                const V a = pos-x*.68f-y*.46f, b = pos+x-y*.65f, c = pos+x*.2f+y;
                paint.quad(Tile::Solid,a,b,c,c,shade,color);
            }
            break;
        }
        case ShapeFX::Mote: {
            const float pulse = .38f+.62f*square(std::sin(angle));
            paint.billboard(Tile::Glow,pos,p.size,p.size,angle,opacity(color,pulse*unit(t*12)));
            break;
        }
        case ShapeFX::Ring: {
            const Plane plane(p.normal);
            const V x = Vector3DotProduct(p.normal,paint.eye.pos-pos) >= 0 ? plane.right : plane.right*-1;
            const float radius = p.size*mix(.17f,1,std::sqrt(t));
            paint.ring(pos,x*radius,plane.vertical*radius,.055f+.09f*fade,0,1,24,
                       opacity(color,fade*.86f));
            break;
        }
        case ShapeFX::Flash: {
            const float size = p.size*mix(.70f,1.35f,t);
            paint.billboard(Tile::Glow,pos,size*1.65f,size*1.65f,angle,opacity(color,.72f*fade));
            paint.billboard(Tile::Flash,pos+direction(paint.eye.pos-pos)*.001f,
                            size,size,angle,opacity(color,fade));
            break;
        }
        case ShapeFX::Label: {
            if (Vector3DotProduct(p.normal,paint.eye.pos-pos) <= 0) break;
            const Plane plane(p.normal);
            const V seat = pos+(plane.vertical*.015f+p.normal*.026f)*square(fade);
            paint.card(Tile::Solid,seat,plane.right*p.size,
                       (plane.vertical+p.normal*(fade*.28f))*(p.size*.16f),color);
            break;
        }
    }
}

} // namespace

struct Effects::Impl {
    Pool<Particle,particleLimit> particles;
    Pool<Decal,markLimit> marks;
    Pool<Trace,beamLimit> beams;
    Pool<Decal,32> stamps;
    Pool<Decal,64> stains;
    std::optional<Cable> cable;
    mutable Texture2D atlas{};
    uint32_t seed = initialSeed;

    float random() {
        seed = seed*1664525u+1013904223u;
        return float(seed >> 8)*(1.0f/16777216);
    }

    void burst(const Burst &spec, V pos, const Plane &plane, float scale, Color tint) {
        const Color color = multiply(spec.color,tint);
        const float speedScale = std::sqrt(scale);
        for (int i = 0; i < spec.count; ++i) {
            const float angle = random()*tau;
            const V side = plane.right*std::cos(angle)+plane.vertical*std::sin(angle);
            const V velocity = plane.normal*(spec.speed*mix(.30f,1.23f,random()))
                             + side*(spec.spread*mix(.14f,1,random()));
            particles.push({pos,velocity*speedScale,plane.normal,0,
                            spec.life*mix(.66f,1.19f,random()),spec.size*scale*mix(.58f,1.42f,random()),
                            spec.gravity,spec.drag,angle,mix(-9.0f,9.0f,random()),
                            opacity(color,mix(.69f,1,random())),spec.shape});
        }
    }

    void form(ShapeFX shape, V pos, V normal, float life, float size, Color color, float spin = 0) {
        particles.push({pos,{},normal,0,life,size,0,0,random()*tau,spin,color,shape});
    }
};

Effects::Effects() : impl(std::make_unique<Impl>()) {
    if (IsWindowReady()) impl->atlas = makeAtlas();
}

Effects::~Effects() {
    if (impl->atlas.id && IsWindowReady()) UnloadTexture(impl->atlas);
}

void Effects::reset() {
    impl->particles.clear();
    impl->marks.clear();
    impl->stamps.clear();
    impl->stains.clear();
    impl->beams.clear();
    clearCable();
    impl->seed = initialSeed;
}

void Effects::stamp(const Hit &hit, const Floor &floor, bool approved, V right) {
    Decal mark{hit.kind,hit.index,hit.bone,{},{},approved ? Tile::Approved : Tile::Refused,0,0};
    float radius = .15f;
    if (hit.kind == HitKind::Person)
        radius = hit.bone == Chest || hit.bone == Hips ? .145f : hit.bone == Head ? .103f : .075f;
    const float tilt = mix(.045f,.15f,impl->random());
    const float angle = impl->random() < .5f ? -tilt : tilt;
    if (mark.attach(hit,floor,right,angle,radius,1.f/3)) impl->stamps.push(mark);
}

void Effects::stain(const Hit &hit, const Floor &floor, float size) {
    if (!std::isfinite(size) || size <= 0) return;
    const float pattern = impl->random();
    const bool wall=std::abs(hit.normal.y)<.65f;
    const Tile tile = wall ? Tile::Runoff : pattern < .5f ? Tile::Splash : Tile::Spill;
    Decal mark{hit.kind,hit.index,hit.bone,{},{},tile,0,mix(15,30,impl->random())};
    const float aspect = wall ? 1.28f : mix(.78f,1,impl->random());
    const float angle = wall ? mix(-.09f,.09f,pattern) : impl->random()*tau;
    if (hit.kind==HitKind::Person) size=std::min(size,.08f);
    if (mark.attach(hit,floor,{},angle,size,aspect)) impl->stains.push(mark);
}

void Effects::toyMark(const Hit &hit,const Floor &floor,Tool tool) {
    const bool foam=tool==Tool::Extinguisher;
    if (!foam && tool!=Tool::Stapler) return;
    Decal mark{hit.kind,hit.index,hit.bone,{},{},foam ? Tile::Foam : Tile::Staple,0,foam ? 9.f : 26.f};
    const float radius=foam ? (hit.kind==HitKind::Person ? .102f : .226f) : .029f;
    const float angle=impl->random()*(foam ? tau : .75f);
    if (mark.attach(hit,floor,{},angle,radius,foam ? .88f : .20f)) impl->marks.push(mark);
}

void Effects::impact(const Hit &hit,const Floor &floor,float scale) {
    if ((hit.kind!=HitKind::Wall && hit.kind!=HitKind::Object) || !std::isfinite(scale) || scale<=0) return;
    if (hit.kind==HitKind::Object && size_t(hit.index)>=floor.level.objects.size()) return;
    scale=std::clamp(scale,.35f,1.5f);
    Decal mark{hit.kind,hit.index,hit.bone,{},{},Tile::Hole,0,mix(32,46,impl->random())};
    if (!mark.attach(hit,floor,{},impl->random()*tau,.042f*scale,.85f+.15f*impl->random())) return;
    impl->marks.push(mark);
    const bool hard=hit.kind==HitKind::Object && hardSurface(floor.level.objects[hit.index]);
    if (hard) {
        emit(Effect::Spark,hit.point,hit.normal,scale);
        impl->burst({ShapeFX::Cloud,2,.29f,.055f,.53f,.52f,.45f,.73f,rgb(0xb7bdc3,94)},
                    hit.point,Plane(direction(hit.normal)),scale,WHITE);
    } else {
        emit(Effect::Impact,hit.point,hit.normal,scale);
    }
}

void Effects::collision(const Entity &object,V point,V normal,float speed) {
    if (object.mass<=0 || speed<4.5f || !std::isfinite(speed) || !validPoint(point)) return;
    const auto plane=Plane(direction(normal));
    const float energy=std::clamp(object.mass*speed/62.f,0.f,1.f);
    if (energy<.11f) return;
    const V origin=point+plane.normal*.006f;
    impl->burst({ShapeFX::Cloud,3,.31f,.066f,.32f,.57f,.34f,1.2f,rgb(0xc8bdac,94)},
                origin,plane,energy,WHITE);
    if (hardSurface(object) && speed>7) {
        impl->burst({ShapeFX::Spark,5,.16f,.0036f,1.18f,2.4f,-7,1.4f,rgb(0xffc069)},
                    origin,plane,energy,WHITE);
    }
}

void Effects::follow(const Floor &floor) {
    const auto refresh = [&](auto &pool) {
        for (size_t i = 0; i < pool.size;) {
            if (pool.entries[i].follow(floor)) ++i;
            else pool.entries[i] = pool.entries[--pool.size];
        }
    };
    refresh(impl->marks);
    refresh(impl->stamps);
    refresh(impl->stains);
}

void Effects::emit(Effect effect, V pos, V normal, float scale, Color tint) {
    if (!validPoint(pos) || !std::isfinite(scale) || scale <= 0 || !tint.a) return;
    scale = std::clamp(scale,.025f,8.0f);
    const Plane plane(direction(normal));
    const V surface = pos+plane.normal*.003f;
    const auto burst = [&](Burst spec) { impl->burst(spec,surface,plane,scale,tint); };
    const auto form = [&](ShapeFX shape, float life, float size, Color color, float spin = 0) {
        impl->form(shape,surface,plane.normal,life,size*scale,multiply(color,tint),spin);
    };
    switch (effect) {
        case Effect::Impact:
            burst({ShapeFX::Chip,13,.35f,.0065f,1.48f,1.95f,-9.6f,1.13f,rgb(0xd0c2ae)});
            burst({ShapeFX::Cloud,5,.47f,.094f,.52f,.65f,.29f,1.35f,rgb(0xc8bcad,128)});
            burst({ShapeFX::Cloud,2,.16f,.072f,1.9f,.19f,.01f,1.47f,rgb(0xe4dbce,137)});
            break;
        case Effect::Spark:
            burst({ShapeFX::Spark,9,.21f,.0047f,3.45f,3.15f,-8,.85f,rgb(0xffb543)});
            burst({ShapeFX::Spark,5,.094f,.0062f,1.93f,2.1f,-4,.71f,rgb(0xffefb7)});
            break;
        case Effect::Dust:
            burst({ShapeFX::Cloud,8,1.17f,.17f,.49f,.65f,.14f,1.05f,rgb(0xc6b8a0,133)});
            break;
        case Effect::Glass:
            burst({ShapeFX::Shard,19,.94f,.035f,1.9f,2.3f,-7.5f,.36f,rgb(0xb8e0de,205)});
            burst({ShapeFX::Spark,5,.25f,.008f,2.4f,1.8f,-4,.75f,rgb(0xdfedfa,184)});
            break;
        case Effect::Smoke:
            burst({ShapeFX::Cloud,9,1.78f,.21f,.54f,.39f,.48f,.72f,rgb(0x8c8581,158)});
            break;
        case Effect::Steam:
            burst({ShapeFX::Cloud,7,1.08f,.134f,.98f,.30f,.39f,.55f,rgb(0xe4eeed,119)});
            break;
        case Effect::Splash:
            burst({ShapeFX::Drop,15,.57f,.010f,1.9f,1.7f,-7,.42f,rgb(0x95dce7,196)});
            form(ShapeFX::Ring,.60f,.34f,rgb(0xc4edee,181));
            impl->form(ShapeFX::Ring,surface+plane.normal*.003f,plane.normal,.39f,.21f*scale,
                       multiply(rgb(0xa6dae8,153),tint));
            break;
        case Effect::Paper:
            burst({ShapeFX::Sheet,8,1.65f,.091f,1.55f,1.43f,-1.7f,.76f,rgb(0xf7f2e4)});
            break;
        case Effect::GripContact:
            burst({ShapeFX::Cloud,1,.22f,.032f,.13f,.23f,.08f,1.5f,rgb(0xb7ac9a,91)});
            break;
        case Effect::PushContact:
            burst({ShapeFX::Cloud,2,.28f,.042f,.18f,.36f,.04f,1.2f,rgb(0xb7ac9a,99)});
            break;
        case Effect::DoorFit:
            form(ShapeFX::Label,.27f,.071f,rgb(0xe4ddca));
            burst({ShapeFX::Cloud,2,.32f,.039f,.08f,.31f,-.21f,1.2f,rgb(0xbcb2a0,85)});
            break;
        case Effect::Shot:
            burst({ShapeFX::Spark,3,.081f,.0028f,4.0f,.87f,-2,.8f,rgb(0xffca79)});
            burst({ShapeFX::Cloud,4,.34f,.038f,.85f,.18f,.76f,1.66f,rgb(0xcbc7c2,76)});
            break;
        case Effect::Casing:
            burst({ShapeFX::Brass,1,1.56f,.012f,2.3f,.33f,-9.8f,.2f,rgb(0xe6b95d)});
            break;
        case Effect::Arrival:
            form(ShapeFX::Ring,.79f,.84f,rgb(0xb8ffe1,212));
            form(ShapeFX::Flash,.27f,.23f,rgb(0xdbffeb,224),1);
            burst({ShapeFX::Mote,17,.94f,.052f,.88f,1.48f,.17f,.76f,rgb(0x9df6d9)});
            break;
        case Effect::Coffee:
            burst({ShapeFX::Drop,11,.58f,.014f,1.38f,1.27f,-6.8f,.55f,rgb(0x894722,234)});
            burst({ShapeFX::Cloud,5,1.02f,.093f,.56f,.29f,.30f,.8f,rgb(0xdfd5c7,112)});
            break;
        case Effect::Confetti: {
            constexpr Color colors[] = {rgb(0xffb84f),rgb(0xed617d),rgb(0x70e2cc),rgb(0x9dadff)};
            for (Color color : colors)
                burst({ShapeFX::Ribbon,7,1.95f,.055f,2.45f,2.08f,-2.1f,.77f,color});
            break;
        }
        case Effect::Alarm:
            form(ShapeFX::Flash,.28f,.28f,rgb(0xff542f,201),1);
            form(ShapeFX::Ring,.47f,.54f,rgb(0xff643f,218));
            burst({ShapeFX::Mote,7,.48f,.047f,.42f,.78f,.04f,1.0f,rgb(0xff8a59,179)});
            break;
        case Effect::Firefly:
            burst({ShapeFX::Mote,5,2.45f,.028f,.16f,.19f,.015f,1.0f,rgb(0xeaddaf,195)});
            break;
    }
}

void Effects::trace(Beam beam, float lifetime) {
    if (!validPoint(beam.from) || !validPoint(beam.to) || !beam.color.a ||
        !std::isfinite(beam.width) || beam.width <= 0 || !std::isfinite(lifetime) || lifetime <= 0 ||
        Vector3DistanceSqr(beam.from,beam.to) < 1e-10f) return;
    beam.width = std::clamp(beam.width,.0005f,.25f);
    impl->beams.push({beam,0,std::min(lifetime,8.0f)});
}

void Effects::cable(V from, V to) {
    if (!validPoint(from) || !validPoint(to) || Vector3DistanceSqr(from,to) < 1e-10f) {
        clearCable();
        return;
    }
    impl->cable = Cable{from,to};
}

void Effects::clearCable() {
    impl->cable.reset();
}

std::optional<V> Effects::update(float dt, const Physics *world) {
    if (!std::isfinite(dt) || dt <= 0) return {};
    std::optional<V> landed;
    // Use the rendered path so a desk can catch a case before it reaches the floor.
    impl->particles.update(dt, [&](const Particle &p) {
        if (!world || p.shape != ShapeFX::Brass) return false;
        Particle next = p;
        next.age += dt;
        const V from = location(p), delta = location(next) - from;
        const float distance = Vector3Length(delta);
        if (distance < .00001f) return false;
        const auto hit = world->pick({from,delta / distance},distance);
        if (hit.kind == HitKind::Miss) return false;
        landed = hit.point;
        return true;
    });
    impl->marks.update(dt);
    impl->stains.update(dt);
    impl->beams.update(dt);
    return landed;
}

size_t Effects::count() const {
    return impl->particles.size+impl->marks.size+impl->beams.size+impl->cable.has_value()
           +impl->stamps.size+impl->stains.size;
}

void Effects::flash(Pose eye,V barrel,V axis,float strength) const {
    if (strength<=.01f || !IsWindowReady() || !validPoint(barrel)) return;
    if (!impl->atlas.id) impl->atlas=makeAtlas();
    if (!impl->atlas.id) return;
    const Painter paint{eye,rotate(eye.rot,{1,0,0}),rotate(eye.rot,up),rotate(eye.rot,front)};
    const Plane bore(direction(axis,paint.forward));
    const V root=barrel+bore.normal*.004f;
    const float power=unit(strength);
    const float reach=.054f+.13f*power;
    const V plume=root+bore.normal*reach;
    const V centre=root+bore.normal*(reach*.38f);
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ADDITIVE);
    rlBegin(RL_QUADS);
    rlSetTexture(impl->atlas.id);
    // Air and hot gas surround a much smaller white core. Break up the edge along the bore.
    const float radius=.067f+.069f*power;
    paint.billboard(Tile::Glow,centre,radius,radius,0,opacity(rgb(0xff6a17,162),power));
    paint.flare(root,plume,.035f*power,opacity(rgb(0xff9135,212),power));
    for (int i=0;i<7;++i) {
        const float a=2.4f*i+power*.69f;
        const V side=bore.right*std::cos(a)+bore.vertical*std::sin(a);
        const V tip=root+(plume-root)*(.21f+.085f*i)+side*(radius*(.21f+.076f*(i%4)));
        const V mid=Vector3Lerp(root,tip,.55f)+side*.004f;
        paint.flare(root,mid,.013f*power,opacity(rgb(0xffd26a,205),power));
        paint.flare(mid,tip,.007f*power,opacity(rgb(0xff8627,166),power));
    }
    paint.billboard(Tile::Glow,centre,.043f*power,.043f*power,0,opacity(rgb(0xfff0b4),power));
    paint.flare(root,centre,.015f*power,opacity(rgb(0xfffbdc),power));
    rlEnd();
    EndBlendMode();
    rlEnableDepthMask();
}

void Effects::discharge(Pose eye, const RobotOpening &damage, Pose bone) const {
    if (damage.age>=RobotDamage::duration || !IsWindowReady()) return;
    const V centre=bone.point(damage.point);
    if (Vector3DistanceSqr(centre,eye.pos)>144) return;
    if (!impl->atlas.id) impl->atlas=makeAtlas();
    if (!impl->atlas.id) return;
    const V normal=rotate(bone.rot,damage.normal);
    const V x=rotate(bone.rot,damage.tangent()), y=Vector3CrossProduct(normal,x);
    const Painter paint{eye,rotate(eye.rot,{1,0,0}),rotate(eye.rot,up),rotate(eye.rot,front)};
    const float t=damage.age, fade=unit((RobotDamage::duration-t)*3);
    const float radius=damage.radius();
    const V start=centre+normal*.009f;
    rlDisableDepthMask();
    rlBegin(RL_QUADS);
    rlSetTexture(impl->atlas.id);
    for (int i=0;i<3;++i) {
        const float phase=i*2.0944f+t*3;
        const V radial=x*std::cos(phase)+y*std::sin(phase);
        const V side=Vector3CrossProduct(normal,radial);
        const float strength=fade*(.78f+.22f*std::sin(phase*7+t*34));
        const auto bolt=[&](V a,V b,float width) {
            paint.strip(a,b,width*3.4f,opacity(rgb(0x207aff,129),strength));
            paint.strip(a,b,width,opacity(rgb(0xd9fbff),strength));
        };
        V previous=start;
        for (int k=1;k<=8;++k) {
            const float u=k*.125f, wave=std::sin(phase*5+k*8.3f+t*53);
            const V next=start+radial*(radius*u*1.35f)+side*(radius*.21f*wave)
                        +normal*(radius*(3.4f*u*(1-u)+.11f*wave));
            bolt(previous,next,.0027f-.0013f*u);
            if (k==4) {
                const V fork=next+(radial*.19f+side*.35f+normal*(wave*.24f))*radius;
                bolt(next,fork,.0017f);
                bolt(fork,fork+(side*.29f-normal*.31f)*radius,.0012f);
            }
            previous=next;
        }
    }
    // Keep the short burst independent of the optional particle pool.
    for (int i=0;i<13;++i) {
        const float life=.21f+.029f*(i%9);
        if (t>=life) continue;
        const float a=2.4f*i;
        const V velocity=(x*std::cos(a)+y*std::sin(a))*(.54f+.2f*(i%5))+normal*(.45f+.21f*(i%4));
        const V tip=start+velocity*t-up*(2.9f*t*t);
        const V tail=tip-(velocity-up*(5.8f*t))*.024f;
        paint.strip(tail,tip,.003f,opacity(rgb(0x96edff),1-t/life));
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

void Effects::project(const View &view, RenderTexture scene, Shader shader) const {
    if ((!impl->marks.size && !impl->stamps.size && !impl->stains.size) || !IsWindowReady()) return;
    if (!impl->atlas.id) impl->atlas = makeAtlas();
    if (!impl->atlas.id) return;

    const Matrix vp = MatrixMultiply(rlGetMatrixModelview(),rlGetMatrixProjection());
    const int boxToClip = GetShaderLocation(shader,"boxToClip");
    const int clipToBox = GetShaderLocation(shader,"clipToBox");
    const int tile = GetShaderLocation(shader,"tile");
    const int depth = GetShaderLocation(shader,"depthImage");
    const int atlas = GetShaderLocation(shader,"atlas");
    const auto attachDepth = [&](unsigned id) {
        rlFramebufferAttach(scene.id,id,RL_ATTACHMENT_DEPTH,RL_ATTACHMENT_TEXTURE2D,0);
        rlEnableFramebuffer(scene.id);
    };
    bool active = false;
    const auto projectPool = [&](const auto &pool,bool stain=false) {
        for (size_t i = 0; i < pool.size; ++i) {
            const Decal &mark = pool.entries[i];
            const auto &[p,x,y] = mark.world;
            // Acoustic panels extend 44.5 mm beyond the wall collider.
            const bool panel=mark.kind==HitKind::Wall && mark.tile==Tile::Runoff;
            const float reach = stain && !panel ? .018f : .055f;
            const float radius = std::sqrt(Vector3LengthSqr(x)+Vector3LengthSqr(y)+reach*reach);
            if (!view.sees(p,radius,mark.tile==Tile::Hole ? 23.f : farPlane)) continue;
            const V normal = Vector3Normalize(Vector3CrossProduct(x,y));
            if (Vector3DotProduct(normal,view.eye.pos-p) <= 0) continue;
            if (!active) {
                rlDrawRenderBatchActive();
                attachDepth(0);
                rlDisableDepthTest();
                // Exit faces also cover the mark when the near plane cuts the box.
                rlSetCullFace(RL_CULL_FACE_FRONT);
                BeginShaderMode(shader);
                active = true;
            }
            const V z = normal*reach;
            const Matrix box{x.x,y.x,z.x,p.x, x.y,y.y,z.y,p.y, x.z,y.z,z.z,p.z, 0,0,0,1};
            const Matrix clip = MatrixMultiply(box,vp);
            const float dry = mark.life ? mark.age/mark.life : 0;
            const Vector4 region{float(tileStart(mark.tile)),float(tileWidth(mark.tile)),1-dry*dry,stain ? dry : 0};
            SetShaderValueMatrix(shader,boxToClip,clip);
            SetShaderValueMatrix(shader,clipToBox,MatrixInvert(clip));
            SetShaderValue(shader,tile,&region,SHADER_UNIFORM_VEC4);
            SetShaderValueTexture(shader,depth,scene.depth);
            SetShaderValueTexture(shader,atlas,impl->atlas);
            DrawCube({},2,2,2,WHITE);
            rlDrawRenderBatchActive();
        }
    };
    projectPool(impl->marks);
    projectPool(impl->stamps);
    projectPool(impl->stains,true);
    if (!active) return;
    EndShaderMode();
    rlSetCullFace(RL_CULL_FACE_BACK);
    rlEnableDepthTest();
    attachDepth(scene.depth.id);
}

void Effects::draw(Pose eye, float, bool transients) const {
    if (!count() || !IsWindowReady() || !validPoint(eye.pos)) return;
    if (!impl->atlas.id) impl->atlas = makeAtlas();
    if (!impl->atlas.id) return;
    const V toward = direction(rotate(eye.rot,front),front);
    const Plane reference(toward*-1);
    const V right = direction(rotate(eye.rot,{1,0,0}),reference.right);
    const Painter paint{eye,right,direction(Vector3CrossProduct(right,toward),reference.vertical),toward};
    if (impl->cable) {
        rlBegin(RL_QUADS);
        rlSetTexture(impl->atlas.id);
        paintCable(paint,*impl->cable);
        rlEnd();
        rlDrawRenderBatchActive();
    }
    if (!transients) return;
    enum class Layer { Particle, Beam };
    struct Draw { V pos; float depth; size_t index; Layer layer; };
    std::array<Draw,particleLimit+beamLimit> queue;
    size_t used = 0;
    const auto submit = [&](V pos, size_t index, Layer layer) {
        const float depth = Vector3DotProduct(pos-eye.pos,paint.forward);
        queue[used++] = {pos,depth,index,layer};
    };
    for (size_t i = 0; i < impl->particles.size; ++i) {
        submit(location(impl->particles.entries[i]),i,Layer::Particle);
    }
    for (size_t i = 0; i < impl->beams.size; ++i) {
        const Beam &beam = impl->beams.entries[i].beam;
        submit((beam.from+beam.to)*.5f,i,Layer::Beam);
    }
    if (!used) return;
    // Transparent corners must not hide a second particle or a spark.
    rlDisableDepthMask();
    std::sort(queue.begin(),queue.begin()+used,[](const Draw &a, const Draw &b) { return a.depth > b.depth; });
    rlBegin(RL_QUADS);
    rlSetTexture(impl->atlas.id);
    for (size_t i = 0; i < used; ++i) {
        const Draw &draw = queue[i];
        switch (draw.layer) {
            case Layer::Particle:
                paintParticle(paint,impl->particles.entries[draw.index],draw.pos);
                break;
            case Layer::Beam: {
                const Trace &trace = impl->beams.entries[draw.index];
                Beam beam = trace.beam;
                const float f=unit(trace.age/trace.life);
                if (beam.travelling) {
                    const V travel=beam.to-beam.from;
                    const float head=std::min(1.f,.31f+1.25f*f);
                    const float tail=std::max(.08f,head-.22f+.16f*f);
                    beam.to=beam.from+travel*head;
                    beam.from+=travel*tail;
                }
                beam.color = opacity(beam.color,1-f);
                paint.strip(beam.from,beam.to,beam.width,beam.color);
                break;
            }
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

} // namespace office
