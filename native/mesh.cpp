#include "scene.hpp"

#include <numbers>

namespace office {
namespace {

constexpr V axes[] = {{1,0,0}, {0,1,0}, {0,0,1}};
constexpr V down{0,-1,0};
constexpr float diagonal = 0.7071067811865475f;
constexpr double tau = 2 * std::numbers::pi;

bool finite(V value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

V unit(double x, double y, double z) {
    const double length = std::sqrt(x*x + y*y + z*z);
    return {float(x/length), float(y/length), float(z/length)};
}

bool transparent(Finish finish, Color color) {
    return finish == Finish::Glass || finish == Finish::Water || color.a < 255;
}

bool valid(Pose pose) {
    const Q q = pose.rot;
    return finite(pose.pos) && finite({q.x,q.y,q.z}) && std::isfinite(q.w)
        && (q.x != 0 || q.y != 0 || q.z != 0 || q.w != 0);
}

struct Box {
    std::array<float, 3> core;
    float radius;

    Box(V half, float bevel)
        : core{half.x, half.y, half.z},
          radius(std::min(std::max(0.0f, bevel), std::min({half.x, half.y, half.z}))) {
        for (auto &extent : core) extent -= radius;
    }

    size_t triangles() const {
        if (radius == 0) return 12;
        size_t count = 32;
        for (int axis = 0; axis < 3; ++axis) {
            if (core[axis] > 0) count += 16;
            if (core[(axis+1)%3] > 0 && core[(axis+2)%3] > 0) count += 4;
        }
        return count;
    }
};

size_t triangleCount(const Piece &piece) {
    const V half = piece.size*0.5f;
    if (!valid(piece.pose) || !finite(half) || !(half.x > 0 && half.y > 0 && half.z > 0)) return 0;

    const size_t sides = std::max(3, piece.sides);
    switch (piece.shape) {
        case Shape::Box: return Box(half,piece.bevel).triangles();
        case Shape::Cylinder:
            if (!std::isfinite(piece.topRatio)) return 0;
            return sides*(piece.topRatio > 0 ? 4 : 2);
        case Shape::Sphere: return 2*sides*(std::max<size_t>(2,sides/2)-1);
    }
    return 0;
}

size_t triangleCount(const Loft &loft) {
    if (!valid(loft.pose) || loft.rings.size() < 2 || !(loft.exponent > 0) || !std::isfinite(loft.exponent))
        return 0;
    float previous = -INFINITY;
    for (const Ring &ring : loft.rings) {
        if (!(ring.y > previous && ring.radiusX > 0 && ring.radiusZ > 0)
            || !finite({ring.y,ring.radiusX,ring.radiusZ}) || !finite({ring.x,ring.z,ring.turn}))
            return 0;
        previous = ring.y;
    }
    const size_t caps = loft.open==Loft::Closed ? 2 : 1;
    return size_t(std::max(3,loft.sides))*(2*(loft.rings.size()-1)+caps);
}

void reserve(MeshData &mesh, size_t triangles) {
    mesh.vertices.reserve(triangles*9);
    mesh.normals.reserve(triangles*9);
    mesh.uv.reserve(triangles*6);
    mesh.edges.reserve(triangles*6);
    mesh.colors.reserve(triangles*12);
}

struct Vertex {
    V point;
    V normal;
    Vector2 edge{};
};

struct Emitter {
    MeshData &mesh;
    V position;
    Matrix rotation;
    Color color;
    float finish;

    Emitter(MeshData &mesh, Pose pose, Color color, Finish finish)
        : mesh(mesh), position(pose.pos), color(color), finish(float(int(finish))) {
        const auto [x,y,z,w] = pose.rot;
        const double length = std::sqrt(double(x)*x + double(y)*y + double(z)*z + double(w)*w);
        rotation = QuaternionToMatrix({float(x/length),float(y/length),float(z/length),float(w/length)});
    }

    V direction(V normal) const {
        return Vector3Transform(normal,rotation);
    }

    Vertex vertex(V point, V normal, Vector2 edge = {}) const {
        return {position + direction(point), direction(normal), edge};
    }

    void triangle(const Vertex &a, const Vertex &second, const Vertex &third, bool reverse = false) {
        const Vertex &b = reverse ? third : second;
        const Vertex &c = reverse ? second : third;
        emit(a,b,c,color,color,color);
    }

    void emit(const Vertex &a, const Vertex &b, const Vertex &c, Color ca, Color cb, Color cc) {
        // Check the area after rounding to world-space floats. Bent surfaces have no common inside point.
        const double ux = double(b.point.x)-a.point.x, vx = double(c.point.x)-a.point.x;
        const double uy = double(b.point.y)-a.point.y, vy = double(c.point.y)-a.point.y;
        const double uz = double(b.point.z)-a.point.z, vz = double(c.point.z)-a.point.z;
        const double x = uy*vz-uz*vy, y = uz*vx-ux*vz, z = ux*vy-uy*vx;
        const double area = x*x + y*y + z*z;
        if (!(area > 0) || !std::isfinite(area)) return;

        mesh.vertices.insert(mesh.vertices.end(), {a.point.x,a.point.y,a.point.z,
                                                    b.point.x,b.point.y,b.point.z,
                                                    c.point.x,c.point.y,c.point.z});
        mesh.normals.insert(mesh.normals.end(), {a.normal.x,a.normal.y,a.normal.z,
                                                b.normal.x,b.normal.y,b.normal.z,
                                                c.normal.x,c.normal.y,c.normal.z});
        mesh.uv.insert(mesh.uv.end(), {finish,1.0f,finish,1.0f,finish,1.0f});
        mesh.edges.insert(mesh.edges.end(), {a.edge.x,a.edge.y,b.edge.x,b.edge.y,c.edge.x,c.edge.y});
        mesh.colors.insert(mesh.colors.end(), {ca.r,ca.g,ca.b,ca.a,
                                                cb.r,cb.g,cb.b,cb.a,
                                                cc.r,cc.g,cc.b,cc.a});
    }

    void quad(const Vertex &a, const Vertex &b, const Vertex &c, const Vertex &d, bool reverse = false) {
        triangle(a,b,c,reverse);
        triangle(a,c,d,reverse);
    }
};

void boxMesh(Emitter &out, const Box &box) {
    for (int axis = 0; axis < 3; ++axis) {
        const int u = (axis+1)%3, v = (axis+2)%3;
        const V du = axes[u]*box.core[u], dv = axes[v]*box.core[v];
        if (box.core[u] > 0 && box.core[v] > 0) {
            for (float sign : {-1.0f,1.0f}) {
                const V normal = axes[axis]*sign, centre = normal*box.core[axis];
                out.quad(out.vertex(centre-du-dv + normal*box.radius,normal,{-1,-1}),
                         out.vertex(centre+du-dv + normal*box.radius,normal,{1,-1}),
                         out.vertex(centre+du+dv + normal*box.radius,normal,{1,1}),
                         out.vertex(centre-du+dv + normal*box.radius,normal,{-1,1}),sign < 0);
            }
        }

        if (box.radius == 0 || box.core[axis] == 0) continue;
        const V extent = axes[axis]*box.core[axis];
        for (float su : {-1.0f,1.0f}) {
            for (float sv : {-1.0f,1.0f}) {
                const V centre = du*su + dv*sv;
                const V nu = axes[u]*su, nv = axes[v]*sv;
                const V normals[] = {nu, (nu+nv)*diagonal, nv};
                const auto edge = [&](V end, V normal) {
                    return out.vertex(centre+end + normal*box.radius,normal,{1,1});
                };
                const V opposite = Vector3Negate(extent);
                const Vertex a = edge(extent,normals[0]), b = edge(opposite,normals[0]);
                const Vertex c = edge(extent,normals[1]), d = edge(opposite,normals[1]);
                const Vertex e = edge(extent,normals[2]), f = edge(opposite,normals[2]);
                out.quad(b,d,c,a,su != sv);
                out.quad(d,f,e,c,su != sv);
            }
        }
    }

    if (box.radius == 0) return;
    for (float sx : {-1.0f,1.0f}) {
        for (float sy : {-1.0f,1.0f}) {
            for (float sz : {-1.0f,1.0f}) {
                const V centre = {box.core[0]*sx,box.core[1]*sy,box.core[2]*sz};
                const V x = axes[0]*sx, y = axes[1]*sy, z = axes[2]*sz;
                const auto corner = [&](V normal) {
                    return out.vertex(centre + normal*box.radius,normal,{1,1});
                };
                const Vertex a = corner(x), b = corner(y), c = corner(z);
                const Vertex ab = corner((x+y)*diagonal), bc = corner((y+z)*diagonal), ca = corner((z+x)*diagonal);
                const bool reverse = sx*sy*sz < 0;
                out.triangle(a,ab,ca,reverse);
                out.triangle(ab,b,bc,reverse);
                out.triangle(ca,bc,c,reverse);
                out.triangle(ab,bc,ca,reverse);
            }
        }
    }
}

void sampleCircle(vector<Vector2> &circle, int sides) {
    if (circle.size() == size_t(sides)) return;
    circle.resize(sides);
    constexpr Vector2 cardinal[] = {{1,0},{0,1},{-1,0},{0,-1}};
    for (int side = 0; side < sides; ++side) {
        const auto quadrant = 4LL*side;
        const double angle = tau*side/sides;
        circle[side] = quadrant%sides == 0
            ? cardinal[quadrant/sides] : Vector2{float(std::cos(angle)),float(std::sin(angle))};
    }
}

void cylinderMesh(Emitter &out, V half, float ratio, const vector<Vector2> &circle) {
    const Vertex base = out.vertex({0,-half.y,0},down);
    const Vertex top = out.vertex({0,half.y,0},up);
    const double invX = 1.0/half.x, invZ = 1.0/half.z;
    const double slope = (1.0-ratio)/(2*double(half.y));
    const auto normal = [&](Vector2 angle) {
        return unit(angle.x*invX,slope,angle.y*invZ);
    };
    const auto rim = [&](Vector2 angle) {
        const V bottom = {half.x*angle.x,-half.y,half.z*angle.y};
        const V upper = {bottom.x*ratio,half.y,bottom.z*ratio};
        const V n = normal(angle);
        return std::array{out.vertex(bottom,n,{0,-1}),out.vertex(upper,n,{0,1})};
    };

    const auto first = rim(circle.front());
    auto previous = first;
    for (size_t side = 0; side < circle.size(); ++side) {
        const size_t next = (side+1)%circle.size();
        const auto current = next == 0 ? first : rim(circle[next]);
        const auto &[a,b] = previous;
        const auto &[d,c] = current;
        if (ratio > 0) {
            out.quad(a,b,c,d);
            out.triangle(top,{c.point,top.normal,circle[next]},{b.point,top.normal,circle[side]});
        } else {
            const Vector2 mid = Vector2Normalize(Vector2Add(circle[side],circle[next]));
            out.triangle(a,{top.point,out.direction(normal(mid)),{0,1}},d);
        }
        out.triangle(base,{a.point,base.normal,circle[side]},{d.point,base.normal,circle[next]});
        previous = current;
    }
}

void sphereMesh(Emitter &out, V half, const vector<Vector2> &circle, vector<Vertex> &ring) {
    const int bands = std::max(2,int(circle.size()/2));
    ring.resize(circle.size());
    const Vertex bottom = out.vertex({0,-half.y,0},down);
    const Vertex top = out.vertex({0,half.y,0},up);
    const double invX = 1.0/half.x, invY = 1.0/half.y, invZ = 1.0/half.z;

    for (int band = 1; band < bands; ++band) {
        const double angle = std::numbers::pi*(double(band)/bands-0.5);
        const double radius = std::cos(angle), height = std::sin(angle);
        const auto at = [&](Vector2 azimuth) {
            const double x = radius*azimuth.x, z = radius*azimuth.y;
            return out.vertex({float(half.x*x),float(half.y*height),float(half.z*z)},
                              unit(x*invX,height*invY,z*invZ));
        };

        // Keep only the previous latitude. Reuse its first vertex to close each ring.
        const Vertex first = at(circle.front()), oldFirst = ring.front();
        Vertex current = first;
        for (size_t side = 0; side < circle.size(); ++side) {
            const size_t next = (side+1)%circle.size();
            const Vertex following = next == 0 ? first : at(circle[next]);
            if (band == 1) out.triangle(bottom,current,following);
            else out.quad(ring[side],current,following,next == 0 ? oldFirst : ring[next]);
            if (band == bands-1) out.triangle(current,top,following);
            ring[side] = current;
            current = following;
        }
    }
}

struct Horizontal {
    double x, z;
};

Horizontal signedPower(Vector2 angle, double exponent) {
    // At a cusp, use the symmetric limit on the axis. Else scale negative powers before raising.
    const double scale = exponent < 0 && angle.x != 0 && angle.y != 0
        ? std::min(std::abs(angle.x),std::abs(angle.y)) : 1;
    const auto power = [&](double value) {
        return value == 0 ? 0 : std::copysign(std::pow(std::abs(value)/scale,exponent),value);
    };
    return {power(angle.x),power(angle.y)};
}

struct LoftSample {
    Horizontal point, gradient;
};

struct LoftFrame {
    const Ring *ring;
    double cosine, sine;

    explicit LoftFrame(const Ring &profile)
        : ring(&profile), cosine(std::cos(double(profile.turn))), sine(std::sin(double(profile.turn))) {}

    Horizontal turn(double x, double z) const {
        return {cosine*x + sine*z, -sine*x + cosine*z};
    }

    Horizontal point(Horizontal sample) const {
        const auto [x,z] = turn(sample.x*ring->radiusX,sample.z*ring->radiusZ);
        return {ring->x+x,ring->z+z};
    }

    Horizontal normal(Horizontal gradient) const {
        // The implicit superellipse has power 2/exponent. Its gradient points out.
        const double x = gradient.x/ring->radiusX, z = gradient.z/ring->radiusZ;
        const double length = std::sqrt(x*x+z*z);
        return turn(x/length,z/length);
    }
};

double averageGrade(double lower, double upper) {
    // Average unit normals, so uneven ring spacing does not bias the smoother toward a longer band.
    const double a = 1/std::sqrt(1+lower*lower), b = 1/std::sqrt(1+upper*upper);
    return (lower*a + upper*b)/(a+b);
}

void loftMesh(Emitter &out, const Loft &loft, const vector<Vector2> &circle,
              vector<Vertex> &ring, vector<LoftSample> &samples) {
    ring.resize(circle.size());
    samples.clear();
    samples.reserve(circle.size());
    for (Vector2 angle : circle)
        samples.push_back({signedPower(angle,loft.exponent),signedPower(angle,2.0-loft.exponent)});

    LoftFrame before(loft.rings.front()), frame = before, after(loft.rings[1]);
    for (size_t i = 0; i < loft.rings.size(); ++i) {
        const bool start = i == 0, end = i+1 == loft.rings.size();
        const bool open=(start && loft.open==Loft::Bottom) || (end && loft.open==Loft::Top);
        const Ring &profile = *frame.ring;
        const Vertex cap = start || end ? out.vertex({profile.x,profile.y,profile.z},start ? down : up) : Vertex{};
        const auto at = [&](const LoftSample &sample) {
            const Horizontal point = frame.point(sample.point);
            const auto [nx,nz] = frame.normal(sample.gradient);
            const auto grade = [&](LoftFrame adjacent) {
                const Horizontal neighbour = adjacent.point(sample.point);
                const double dy = double(adjacent.ring->y)-profile.y;
                return -(nx*(neighbour.x-point.x) + nz*(neighbour.z-point.z))/dy;
            };
            const double slope = open ? 0 : start ? grade(after) : end ? grade(before) :
                                 averageGrade(grade(before),grade(after));
            return out.vertex({float(point.x),profile.y,float(point.z)},unit(nx,slope,nz));
        };

        const Vertex first = at(samples.front()), oldFirst = ring.front();
        Vertex current = first;
        for (size_t side = 0; side < samples.size(); ++side) {
            const size_t next = (side+1)%samples.size();
            const Vertex following = next == 0 ? first : at(samples[next]);
            if (!start) out.quad(ring[side],current,following,next == 0 ? oldFirst : ring[next]);
            else if (!open) out.triangle(cap,{current.point,cap.normal},{following.point,cap.normal});
            if (end && !open) out.triangle(cap,{following.point,cap.normal},{current.point,cap.normal});
            ring[side] = current;
            current = following;
        }
        before = frame;
        frame = after;
        if (i+2 < loft.rings.size()) after = LoftFrame(loft.rings[i+2]);
    }
}

} // namespace

void joinContours(Loft &upper,float topLength,Loft &lower,float bottomLength) {
    // Use the same samples and tangent on both sides. A cap at this ring cuts through a bent limb.
    upper.open=Loft::Bottom;
    lower.open=Loft::Top;
    upper.sides=lower.sides=std::max(upper.sides,lower.sides);
    upper.exponent=lower.exponent=(upper.exponent+lower.exponent)*.5f;
    const auto &a=upper.rings.front(), &b=lower.rings.back();
    const float top=-topLength*.5f, bottom=bottomLength*.5f;
    const Ring joint{0,(a.radiusX+b.radiusX)*.507f,(a.radiusZ+b.radiusZ)*.51f,
                     (a.x+b.x)*.5f,(a.z+b.z)*.5f};
    const auto blend=[&](const Ring &from,float y,float t) {
        if (t==1.f) return Ring{y,joint.radiusX,joint.radiusZ,joint.x,joint.z};
        const float u=t*t*(3-2*t);
        return Ring{Lerp(from.y,y,t),Lerp(from.radiusX,joint.radiusX,u),Lerp(from.radiusZ,joint.radiusZ,u),
                    Lerp(from.x,joint.x,u),Lerp(from.z,joint.z,u)};
    };
    upper.rings.insert(upper.rings.begin(),{blend(a,top,1),blend(a,top,.67f),blend(a,top,.33f)});
    lower.rings.insert(lower.rings.end(),{blend(b,bottom,.33f),blend(b,bottom,.67f),blend(b,bottom,1)});
}

Geometry tessellate(const Parts &parts) {
    size_t opaque = 0, glass = 0;
    for (const Piece &piece : parts.pieces)
        (transparent(piece.finish,piece.color) ? glass : opaque) += triangleCount(piece);
    for (const Loft &loft : parts.lofts)
        (transparent(loft.finish,loft.color) ? glass : opaque) += triangleCount(loft);
    for (const Surface &surface : parts.surfaces) opaque += surface.indices.size()/3;

    Geometry geometry;
    geometry.marks = parts.marks;
    reserve(geometry.opaque,opaque);
    reserve(geometry.glass,glass);
    const auto meshFor = [&](Finish finish, Color color) -> MeshData & {
        return transparent(finish,color) ? geometry.glass : geometry.opaque;
    };
    vector<Vector2> circle;
    vector<Vertex> ring;
    for (const Piece &piece : parts.pieces) {
        if (triangleCount(piece) == 0) continue;
        Emitter out(meshFor(piece.finish,piece.color),piece.pose,piece.color,piece.finish);
        const V half = piece.size*0.5f;
        switch (piece.shape) {
            case Shape::Box:
                boxMesh(out,Box(half,piece.bevel));
                break;
            case Shape::Cylinder:
                sampleCircle(circle,std::max(3,piece.sides));
                cylinderMesh(out,half,std::max(0.0f,piece.topRatio),circle);
                break;
            case Shape::Sphere:
                sampleCircle(circle,std::max(3,piece.sides));
                sphereMesh(out,half,circle,ring);
                break;
        }
    }
    vector<LoftSample> samples;
    for (const Loft &loft : parts.lofts) {
        if (triangleCount(loft) == 0) continue;
        Emitter out(meshFor(loft.finish,loft.color),loft.pose,loft.color,loft.finish);
        sampleCircle(circle,std::max(3,loft.sides));
        loftMesh(out,loft,circle,ring,samples);
    }
    for (const Surface &surface : parts.surfaces) {
        Emitter out(geometry.opaque,{},WHITE,surface.finish);
        const auto &indices = surface.indices;
        const auto &points = surface.vertices;
        for (size_t i = 0; i+2 < indices.size(); i += 3) {
            const auto u = indices[i], v = indices[i+1], w = indices[i+2];
            if (std::max({u,v,w}) >= points.size()) continue;
            const auto &a = points[u], &b = points[v], &c = points[w];
            if (!finite(a.normal) || !finite(b.normal) || !finite(c.normal)) continue;
            auto vertex=[](const SurfaceVertex &v) -> Vertex {
                return {v.point,v.normal,{v.parentWeight>0 ? -2.f : 0.f,v.parentWeight}};
            };
            out.emit(vertex(a),vertex(b),vertex(c),a.color,b.color,c.color);
        }
    }
    return geometry;
}

} // namespace office
