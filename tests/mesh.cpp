#include "scene.hpp"

#include <cassert>
#include <limits>
#include <map>

using namespace office;

namespace {

bool near(float a, float b) {
    return std::abs(a-b) < 0.00002f;
}

void expect(V actual, V expected) {
    assert(near(actual.x,expected.x));
    assert(near(actual.y,expected.y));
    assert(near(actual.z,expected.z));
}

V vectorAt(const vector<float> &values, size_t i) {
    return {values[i*3],values[i*3+1],values[i*3+2]};
}

V point(const MeshData &mesh, size_t i) {
    return vectorAt(mesh.vertices,i);
}

V normal(const MeshData &mesh, size_t i) {
    return vectorAt(mesh.normals,i);
}

Vector2 edge(const MeshData &mesh, size_t i) {
    return {mesh.edges[2*i],mesh.edges[2*i+1]};
}

void checkStreams(const MeshData &mesh, size_t triangles, Color color, Finish finish) {
    assert(size_t(mesh.triangles()) == triangles);
    assert(mesh.vertices.size() == triangles*9);
    assert(mesh.normals.size() == triangles*9);
    assert(mesh.uv.size() == triangles*6);
    assert(mesh.edges.size() == triangles*6);
    assert(mesh.colors.size() == triangles*12);
    for (size_t i = 0; i < triangles*3; ++i) {
        const V p = point(mesh,i);
        assert(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
        assert(near(Vector3Length(normal(mesh,i)),1));
        assert(mesh.colors[4*i] == color.r);
        assert(mesh.colors[4*i+1] == color.g);
        assert(mesh.colors[4*i+2] == color.b);
        assert(mesh.colors[4*i+3] == color.a);
        assert(mesh.uv[2*i] == float(int(finish)));
        assert(mesh.uv[2*i+1] >= 0.75f && mesh.uv[2*i+1] <= 1);
        const auto [x,y] = edge(mesh,i);
        assert(std::abs(x) <= 1 && std::abs(y) <= 1);
    }
}

void checkMesh(const MeshData &mesh, size_t triangles, V centre, Color color, Finish finish) {
    checkStreams(mesh,triangles,color,finish);
    for (size_t i = 0; i < triangles*3; i += 3) {
        const V a = point(mesh,i), b = point(mesh,i+1), c = point(mesh,i+2);
        const V cross = Vector3CrossProduct(b-a,c-a);
        assert(Vector3LengthSqr(cross) > 0);
        assert(Vector3DotProduct(cross,(a+b+c)/3.0f-centre) > 0);
    }
}

void checkClosed(const MeshData &mesh) {
    using Point = std::array<float, 3>;
    struct Edge { int count = 0, direction = 0; };
    std::map<std::array<Point, 2>, Edge> edges;
    const auto at = [&](size_t i) {
        const V p = point(mesh,i);
        return Point{p.x,p.y,p.z};
    };
    for (size_t i = 0; i < mesh.vertices.size()/3; i += 3) {
        for (size_t j = 0; j < 3; ++j) {
            const Point a = at(i+j), b = at(i+(j+1)%3);
            Edge &edge = a < b ? edges[{a,b}] : edges[{b,a}];
            ++edge.count;
            edge.direction += a < b ? 1 : -1;
        }
    }
    for (const auto &[key, edge] : edges) assert(edge.count == 2 && edge.direction == 0);
}

void checkBounds(const MeshData &mesh, Pose frame, V half) {
    V min{INFINITY,INFINITY,INFINITY}, max{-INFINITY,-INFINITY,-INFINITY};
    for (size_t i = 0; i < mesh.vertices.size()/3; ++i) {
        const V p = frame.local(point(mesh,i));
        min = Vector3Min(min,p);
        max = Vector3Max(max,p);
    }
    expect(min,Vector3Negate(half));
    expect(max,half);
}

void boxes() {
    const Pose frame{{3,4,-2},compose(ry(.6f),rx(.8f))};
    const Color color = rgb(0x24b7da);
    Parts parts;
    parts.box(frame.pos,{2,4,6},color,Finish::Wood,0,frame.rot);
    Geometry geometry = tessellate(parts);
    checkMesh(geometry.opaque,12,frame.pos,color,Finish::Wood);
    assert(geometry.glass.triangles() == 0);
    checkClosed(geometry.opaque);
    checkBounds(geometry.opaque,frame,{1,2,3});
    for (size_t i = 0; i < geometry.opaque.vertices.size()/3; i += 3) {
        const V a = point(geometry.opaque,i), b = point(geometry.opaque,i+1), c = point(geometry.opaque,i+2);
        const V face = Vector3Normalize(Vector3CrossProduct(b-a,c-a));
        const V localFace = rotate(QuaternionInvert(frame.rot),face);
        const int axis = std::abs(localFace.x) > .9f ? 0 : std::abs(localFace.y) > .9f ? 1 : 2;
        const std::array<float, 3> half{1,2,3};
        const int u = (axis+1)%3, v = (axis+2)%3;
        for (size_t j = 0; j < 3; ++j) {
            expect(normal(geometry.opaque,i+j),face);
            const auto [x,y,z] = frame.local(point(geometry.opaque,i+j));
            const std::array<float, 3> local{x,y,z};
            const Vector2 wear = edge(geometry.opaque,i+j);
            assert(near(wear.x,local[u]/half[u]) && near(wear.y,local[v]/half[v]));
        }
    }

    parts.pieces.front().bevel = .25f;
    geometry = tessellate(parts);
    checkMesh(geometry.opaque,92,frame.pos,color,Finish::Wood);
    checkBounds(geometry.opaque,frame,{1,2,3});
    checkClosed(geometry.opaque);
    bool smooth = false;
    for (size_t i = 0; i < geometry.opaque.vertices.size()/3; ++i) {
        const V p = frame.local(point(geometry.opaque,i));
        const V n = rotate(QuaternionInvert(frame.rot),normal(geometry.opaque,i));
        const V core{std::clamp(p.x,-.75f,.75f),std::clamp(p.y,-1.75f,1.75f),std::clamp(p.z,-2.75f,2.75f)};
        expect(p-core,n*.25f);
        const int components = (std::abs(n.x) > .01f) + (std::abs(n.y) > .01f) + (std::abs(n.z) > .01f);
        smooth |= components > 1;
    }
    assert(smooth);
    for (size_t i = 0; i < geometry.opaque.vertices.size()/3; i += 3) {
        bool fillet = false;
        for (size_t j = 0; j < 3; ++j) {
            const V n = rotate(QuaternionInvert(frame.rot),normal(geometry.opaque,i+j));
            fillet |= std::max({std::abs(n.x),std::abs(n.y),std::abs(n.z)}) < .99f;
        }
        if (fillet) {
            for (size_t j = 0; j < 3; ++j) {
                const Vector2 wear = edge(geometry.opaque,i+j);
                assert(wear.x == 1 && wear.y == 1);
            }
        }
    }

    parts.pieces.front().bevel = 5;
    geometry = tessellate(parts);
    checkMesh(geometry.opaque,68,frame.pos,color,Finish::Wood);
    checkClosed(geometry.opaque);
    checkBounds(geometry.opaque,frame,{1,2,3});

    parts.pieces.front().size = {2,2,6};
    geometry = tessellate(parts);
    checkMesh(geometry.opaque,48,frame.pos,color,Finish::Wood);
    checkClosed(geometry.opaque);
    checkBounds(geometry.opaque,frame,{1,1,3});

    parts.pieces.front().size = {2,2,2};
    geometry = tessellate(parts);
    checkMesh(geometry.opaque,32,frame.pos,color,Finish::Wood);
    checkClosed(geometry.opaque);
    checkBounds(geometry.opaque,frame,{1,1,1});
}

void cylinders() {
    constexpr int sides = 8;
    const Pose frame{{-2,3,7},compose(rz(.6f),rx(.4f))};
    const Q inverse = QuaternionInvert(frame.rot);
    const Color color = rgb(0xee8822);
    Parts parts;
    parts.pieces.push_back({frame,{4,6,2},color,Finish::Metal,Shape::Cylinder,0,.25f,sides});
    Geometry geometry = tessellate(parts);
    checkMesh(geometry.opaque,4*sides,frame.pos,color,Finish::Metal);
    checkClosed(geometry.opaque);
    checkBounds(geometry.opaque,frame,{2,3,1});
    int caps[2]{};
    for (size_t i = 0; i < geometry.opaque.vertices.size()/3; i += 3) {
        const V n = rotate(inverse,normal(geometry.opaque,i));
        if (near(std::abs(n.y),1)) {
            ++caps[n.y > 0];
            for (size_t j = 0; j < 3; ++j) {
                expect(rotate(inverse,normal(geometry.opaque,i+j)),up*n.y);
                const V p = frame.local(point(geometry.opaque,i+j));
                const float ratio = n.y > 0 ? .25f : 1;
                const Vector2 wear = edge(geometry.opaque,i+j);
                assert(near(p.y,3*n.y));
                assert(near(wear.x,p.x/(2*ratio)) && near(wear.y,p.z/ratio));
            }
        } else {
            for (size_t j = 0; j < 3; ++j) {
                const V p = frame.local(point(geometry.opaque,i+j));
                const float ratio = p.y > 0 ? .25f : 1;
                expect(rotate(inverse,normal(geometry.opaque,i+j)),
                       Vector3Normalize({p.x/(4*ratio),.125f,p.z/ratio}));
                assert(near(p.x*p.x/4+p.z*p.z,ratio*ratio));
                const Vector2 wear = edge(geometry.opaque,i+j);
                assert(wear.x == 0 && wear.y == (p.y > 0 ? 1 : -1));
            }
        }
    }
    assert(caps[0] == sides && caps[1] == sides);

    parts.pieces.front().topRatio = 2;
    geometry = tessellate(parts);
    checkMesh(geometry.opaque,4*sides,frame.pos,color,Finish::Metal);
    checkBounds(geometry.opaque,frame,{4,3,2});
    for (size_t i = 0; i < geometry.opaque.vertices.size()/3; ++i) {
        const V n = rotate(inverse,normal(geometry.opaque,i));
        assert(near(std::abs(n.y),1) || n.y < 0);
    }

    Parts cone;
    cone.cylinder({},2,4,color,Finish::Metal,identity,sides,0);
    geometry = tessellate(cone);
    checkMesh(geometry.opaque,2*sides,{},color,Finish::Metal);
    checkClosed(geometry.opaque);
    int poles = 0;
    for (size_t i = 0; i < geometry.opaque.vertices.size()/3; ++i) {
        if (point(geometry.opaque,i).y != 2) continue;
        ++poles;
        expect(point(geometry.opaque,i),{0,2,0});
        assert(near(normal(geometry.opaque,i).y,1/std::sqrt(5.0f)));
        const Vector2 wear = edge(geometry.opaque,i);
        assert(wear.x == 0 && wear.y == 1);
    }
    assert(poles == sides);

    cone.pieces.front().sides = 2;
    cone.pieces.front().topRatio = -1;
    geometry = tessellate(cone);
    checkMesh(geometry.opaque,6,{},color,Finish::Metal);
    checkClosed(geometry.opaque);
}

void spheres() {
    const Pose frame{{2,1,-3},compose(rx(.8f),rz(.7f))};
    const Color color = rgb(0x3f9359);
    Parts parts;
    parts.ball(frame.pos,{2,4,6},color,Finish::Cloth,frame.rot,12);
    Geometry geometry = tessellate(parts);
    checkMesh(geometry.opaque,120,frame.pos,color,Finish::Cloth);
    checkBounds(geometry.opaque,frame,{1,2,3});
    checkClosed(geometry.opaque);
    for (size_t i = 0; i < geometry.opaque.vertices.size()/3; ++i) {
        const V p = frame.local(point(geometry.opaque,i));
        expect(normal(geometry.opaque,i),rotate(frame.rot,Vector3Normalize({p.x,p.y/4,p.z/9})));
        assert(near(p.x*p.x+p.y*p.y/4+p.z*p.z/9,1));
        const Vector2 wear = edge(geometry.opaque,i);
        assert(wear.x == 0 && wear.y == 0);
    }

    parts.pieces.front().sides = 11;
    geometry = tessellate(parts);
    checkMesh(geometry.opaque,88,frame.pos,color,Finish::Cloth);
    checkClosed(geometry.opaque);

    parts.pieces.front().sides = 0;
    geometry = tessellate(parts);
    checkMesh(geometry.opaque,6,frame.pos,color,Finish::Cloth);
    checkClosed(geometry.opaque);
}

void loftProfile() {
    const Pose frame{{2,-1,3},compose(rx(.6f),ry(.4f))};
    const Q inverse = QuaternionInvert(frame.rot);
    const Color color = rgb(0x563a20);
    Parts parts;
    parts.loft(frame,{{-2,2,1,10},{0,1.5f,.8f,10},{1,2.5f,1,10.5f}},color,Finish::Leather,12,1);
    const Geometry geometry = tessellate(parts);
    const MeshData &mesh = geometry.opaque;
    checkStreams(mesh,72,color,Finish::Leather);
    checkClosed(mesh);
    assert(geometry.glass.triangles() == 0);

    const V lower = Vector3Normalize({1,.25f,0}), upper = Vector3Normalize({1,-1.5f,0});
    const V waistNormal = Vector3Normalize(lower+upper);
    int bottomCaps = 0, topCaps = 0, waist = 0;
    for (size_t i = 0; i < mesh.vertices.size()/3; i += 3) {
        const V a = frame.local(point(mesh,i)), b = frame.local(point(mesh,i+1)), c = frame.local(point(mesh,i+2));
        const V face = Vector3CrossProduct(b-a,c-a);
        assert(Vector3LengthSqr(face) > 0);
        if (near(a.y,b.y) && near(a.y,c.y)) {
            const V n = a.y < 0 ? Vector3Negate(up) : up;
            assert(Vector3DotProduct(face,n) > 0);
            assert(near(a.y,a.y < 0 ? -2 : 1));
            if (a.y < 0) ++bottomCaps;
            else ++topCaps;
            for (size_t j = 0; j < 3; ++j) expect(rotate(inverse,normal(mesh,i+j)),n);
        } else {
            const V middle = (a+b+c)/3.0f;
            const V spine{10 + std::max(middle.y,0.0f)*.5f,middle.y,0};
            assert(Vector3DotProduct(face,middle-spine) > 0);
        }
        for (size_t j = 0; j < 3; ++j) {
            const Vector2 wear = edge(mesh,i+j);
            assert(wear.x == 0 && wear.y == 0);
            const V p = frame.local(point(mesh,i+j));
            if (near(p.x,11.5f) && near(p.y,0) && near(p.z,0)) {
                expect(rotate(inverse,normal(mesh,i+j)),waistNormal);
                ++waist;
            }
        }
    }
    assert(bottomCaps == 12 && topCaps == 12 && waist > 0);
}

void loftTurnsAndMarks() {
    const Pose frame{{-1,2,4},rz(.4f)};
    const Color color = rgb(0x0c6688,140);
    const Ring base{0,2,1,2,1,PI*.5f};
    const Ring top{2,1,.5f,-3,3,0};
    constexpr float exponent = .35f;
    Parts parts;
    parts.loft(frame,{base,top},color,Finish::Enamel,8,exponent);
    const Pose mark = frame.at({0,1,0},ry(.2f));
    parts.mark(mark,{.3f,.08f},"INSPECTED",WHITE,true);
    const Geometry geometry = tessellate(parts);
    checkStreams(geometry.glass,32,color,Finish::Enamel);
    checkClosed(geometry.glass);
    assert(geometry.opaque.triangles() == 0);

    const float power = std::pow(std::sqrt(.5f),exponent);
    const V a = V{base.x,base.y,base.z} + rotate(ry(base.turn),{base.radiusX*power,0,base.radiusZ*power});
    const V b = V{top.x,top.y,top.z} + V{top.radiusX*power,0,top.radiusZ*power};
    const V radial = rotate(ry(base.turn),{1/base.radiusX,0,1/base.radiusZ});
    const V side = Vector3Normalize({radial.x,-Vector3DotProduct(radial,b-a)/(b.y-a.y),radial.z});
    int found = 0;
    for (size_t i = 0; i < geometry.glass.vertices.size()/3; ++i) {
        const V p = frame.local(point(geometry.glass,i));
        const V n = rotate(QuaternionInvert(frame.rot),normal(geometry.glass,i));
        if (near(p.x,a.x) && near(p.y,a.y) && near(p.z,a.z) && !near(std::abs(n.y),1)) {
            expect(n,side);
            ++found;
        }
    }
    assert(found > 0);

    assert(geometry.marks.size() == 1);
    parts.marks.front().text = "CHANGED";
    const Imprint &imprint = geometry.marks.front();
    assert(imprint.text == "INSPECTED" && imprint.mono);
    assert(near(imprint.size.x,.3f) && near(imprint.size.y,.08f));
    expect(imprint.pose.pos,mark.pos);
    expect(imprint.pose.point(up),mark.point(up));
    assert(imprint.color.r==255 && imprint.color.g==255 && imprint.color.b==255 && imprint.color.a==255);
}

void materials() {
    const Color glass = rgb(0xa1b2c3), water = rgb(0x881200,231), translucent = rgb(0x0155ab,0), opaque = rgb(0xb7e311);
    Parts parts;
    parts.box({},{1,1,1},glass,Finish::Glass);
    parts.box({4,0,0},{1,1,1},opaque,Finish::Stone);
    parts.box({8,0,0},{1,1,1},water,Finish::Water);
    parts.box({12,0,0},{1,1,1},translucent,Finish::Brick);
    parts.box({16,0,0},{1,1,1},opaque,Finish::Water);
    const Geometry geometry = tessellate(parts);
    checkMesh(geometry.opaque,12,{4,0,0},opaque,Finish::Stone);
    assert(geometry.glass.triangles() == 48);

    const Piece expected[] = {parts.pieces[0],parts.pieces[2],parts.pieces[3],parts.pieces[4]};
    for (size_t i = 0; i < 48*3; ++i) {
        const Piece &piece = expected[i/36];
        const Color color = piece.color;
        assert(geometry.glass.colors[i*4] == color.r);
        assert(geometry.glass.colors[i*4+1] == color.g);
        assert(geometry.glass.colors[i*4+2] == color.b);
        assert(geometry.glass.colors[i*4+3] == color.a);
        assert(geometry.glass.uv[i*2] == float(int(piece.finish)));
    }
}

void indexedSurface() {
    Parts source, model;
    const Pose frame{{1,-3,2},ry(.78f)};
    source.surfaces.push_back({{{{0,0,0},front,RED},{{0,1,0},front,GREEN},{{1,0,0},front,BLUE}},
                               {1,2,0, 0,1,8, 0,0,1, 0},Finish::Skin});
    model.add(source,frame);
    const auto mesh = tessellate(model).opaque;
    assert(mesh.triangles()==1);
    for (size_t i=0;i<3;++i) {
        const auto &vertex = source.surfaces[0].vertices[(i+1)%3];
        expect(point(mesh,i),frame.point(vertex.point));
        expect(normal(mesh,i),rotate(frame.rot,front));
        assert(mesh.colors[i*4]==vertex.color.r && mesh.colors[i*4+1]==vertex.color.g);
        assert(mesh.colors[i*4+2]==vertex.color.b && mesh.colors[i*4+3]==255);
        assert(mesh.uv[i*2]==float(int(Finish::Skin)));
    }
}

void emptyAndInvalid() {
    Parts parts;
    const Color color = rgb(0x112233);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    parts.box({},{1,0,1},color);
    parts.box({},{1,-1,1},color);
    parts.box({},{1,nan,1},color);
    parts.box({0,nan,0},{1,1,1},color);
    parts.ball({},{1,1,1},color,Finish::Glass,{0,0,0,0});
    parts.box({1e20f,1e20f,1e20f},{1,1,1},color);
    parts.cylinder({},1,1,color,Finish::Matte,identity,8,nan);
    parts.loft({},{{0,1,1},{0,1,1}},color,Finish::Matte);
    parts.loft({},{{0,1,1},{1,1,1,0,0,nan}},color,Finish::Matte);
    parts.loft({},{{0,1,1},{1,1,1}},color,Finish::Matte,8,0);
    for (const Geometry &geometry : {tessellate({}),tessellate(parts)}) {
        checkMesh(geometry.opaque,0,{},color,Finish::Matte);
        checkMesh(geometry.glass,0,{},color,Finish::Glass);
    }
}

} // namespace

int main() {
    boxes();
    cylinders();
    spheres();
    loftProfile();
    loftTurnsAndMarks();
    materials();
    indexedSurface();
    emptyAndInvalid();
}
