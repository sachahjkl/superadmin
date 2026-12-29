#include "grumbo_model.hpp"
#include "cart.hpp"

#include <cstdlib>
#include <iostream>

namespace {
using namespace office;
constexpr V down{0,-1,0};

void require(bool ok, const char *why) {
    if (ok) return;
    std::cerr << "Grumbo: " << why << '\n';
    std::exit(1);
}

MeshData geometry(const Parts &parts) {
    auto mesh = tessellate(parts).opaque;
    require(mesh.triangles() > 0,"empty geometry");
    for (float v : mesh.vertices) require(std::isfinite(v),"invalid vertex");
    for (float n : mesh.normals) require(std::isfinite(n),"invalid normal");
    for (const auto &surface : parts.surfaces)
        for (auto index : surface.indices)
            require(index < surface.vertices.size(),"invalid index");
    return mesh;
}

float extent(const MeshData &mesh, Pose pose, V axis) {
    float maximum = -10;
    const V local = rotate(QuaternionInvert(pose.rot),axis);
    for (size_t i = 0; i < mesh.vertices.size(); i += 3) {
        const V v{mesh.vertices[i],mesh.vertices[i+1],mesh.vertices[i+2]};
        maximum = std::max(maximum,Vector3DotProduct(local,v));
    }
    return maximum+Vector3DotProduct(axis,pose.pos);
}

void checkSkin(const Surface &skin, bool face) {
    // Every directed edge must have exactly one reverse edge.
    vector<uint32_t> edges, reverse;
    const auto &v = skin.vertices;
    for (const auto &vertex : v)
        require(std::abs(Vector3Length(vertex.normal)-1) < .0001f,"non-unit skin normal");
    for (size_t i = 0; i < skin.indices.size(); i += 3) {
        const auto *indices = skin.indices.data()+i;
        const V a = v[indices[0]].point;
        const V normal = Vector3CrossProduct(v[indices[1]].point-a,v[indices[2]].point-a);
        require(Vector3Length(normal) > 1e-10f,"collapsed skin triangle");
        for (int j = 0; j < 3; ++j) {
            const uint32_t from = indices[j], to = indices[(j+1)%3];
            edges.push_back((from<<16)|to);
            reverse.push_back((to<<16)|from);
            if (!face) continue;
            require(Vector3DotProduct(v[from].normal,v[to].normal) > .70f,"abrupt facial normal");
            require(Vector3DotProduct(normal,v[from].normal) > 0,"inverted facial triangle");
        }
    }
    std::ranges::sort(edges);
    std::ranges::sort(reverse);
    require(edges == reverse && std::adjacent_find(edges.begin(),edges.end()) == edges.end(),
            "open or non-manifold skin edge");
    require(v.size()+edges.size()/3 == edges.size()/2+2,"unexpected skin topology");
}

void checkHead(const Parts &head, const MeshData &mesh) {
    for (const Piece &piece : head.pieces)
        require(piece.finish != Finish::Skin,"separate skin primitive");
    for (const Loft &loft : head.lofts)
        require(loft.finish != Finish::Skin,"separate skin contour");
    int faces = 0;
    for (const auto &surface : head.surfaces) {
        if (surface.finish != Finish::Skin) continue;
        const bool face = surface.vertices.size() > 1000;
        if (face) ++faces;
        checkSkin(surface,face);
    }
    require(faces == 1,"expected one continuous face");
    require(extent(mesh,{},front) > .175f,"lost nose silhouette");
    const auto again = tessellate(makeGrumbo().body[Head]).opaque;
    require(mesh.vertices == again.vertices && mesh.normals == again.normals && mesh.colors == again.colors,
            "head geometry is not deterministic");
}
// Sample the visible enamel from the front. A hidden or flat row of teeth loses the grin.
float smileHeight(const MeshData &head, float x) {
    float sum = 0;
    int hits = 0;
    for (int mm = -95; mm < -40; ++mm) {
        const float y = .001f*mm;
        float nearest = 1;
        bool enamel = false;
        for (size_t i = 0; i < head.vertices.size(); i += 9) {
            const float *v = head.vertices.data()+i;
            const float ax = v[3]-v[0], ay = v[4]-v[1], bx = v[6]-v[0], by = v[7]-v[1];
            const float area = ax*by-ay*bx;
            if (area >= -1e-10f) continue;
            const float u = ((x-v[0])*by-(y-v[1])*bx)/area;
            const float w = (ax*(y-v[1])-ay*(x-v[0]))/area;
            if (u < 0 || w < 0 || u+w > 1) continue;
            const float depth = v[2]+u*(v[5]-v[2])+w*(v[8]-v[2]);
            if (depth >= nearest) continue;
            nearest = depth;
            const auto *color = head.colors.data()+i/3*4;
            const float light = (1-u-w)*color[0]+u*color[4]+w*color[8];
            enamel = Finish(int(head.uv[i/3*2])) == Finish::Enamel && light > 178;
        }
        if (enamel) {
            sum += y;
            ++hits;
        }
    }
    require(hits >= 4,"smile is hidden");
    return sum/hits;
}

bool near(V a, V b) {
    return Vector3Distance(a,b) < .0001f;
}

void joints(const Staff &model, const Skeleton &pose, Errand job) {
    for (const Pose &bone : pose)
        require(std::abs(QuaternionLength(bone.rot)-1) < .0001f && Vector3Length(bone.pos) < 10,
                "invalid bone transform");
    for (Bone bone : {LArm,RArm,LThigh,RThigh}) {
        const auto next = bone+1;
        const V end = pose[bone].point({0,-model.sizes[bone].y/2,0});
        const V start = pose[next].point({0,model.sizes[next].y/2,0});
        require(near(end,start),"joint separated");
    }
    const Pose load = burdenPose(pose,job);
    for (Bone bone : {LForearm,RForearm}) {
        const V grip = pose[bone].point({0,-model.sizes[bone].y/2-.048f,0});
        const V expected = job == Errand::Mop ? V{0,bone == LForearm ? 1.010f : .728f,0}
                                               : V{bone == LForearm ? -.177f : .177f,0,0};
        require(near(grip,load.point(expected)),"glove missed its grip");
    }
}

void stance(const std::array<MeshData,BoneCount> &meshes) {
    for (int i = 0; i < 80; ++i) {
        const float distance = .88f*i/80;
        const auto bones = animateGrumbo({},.6f,distance,1,Errand::Coffee,0,0,0);
        const float l = -extent(meshes[LShin],bones[LShin],down);
        const float r = -extent(meshes[RShin],bones[RShin],down);
        require(std::min(l,r) > -.005f && std::min(l,r) < .010f,"no planted foot");
        if (i == 0) require(r > .040f && l < .010f,"right foot did not lift");
        if (i == 40) require(l > .040f && r < .010f,"left foot did not lift");
        const auto repeat = animateGrumbo({},.6f,distance+.88f,1,Errand::Coffee,0,0,0);
        require(near(bones[RShin].pos,repeat[RShin].pos),"stride does not repeat by distance");
    }
}

void pushCart(const Staff &model) {
    for (int i=0;i<80;++i) {
        const Pose feet{{2,0,-1},ry(i*.09f)};
        const Pose trolley=feet.at({.012f,-cart::floor,-cart::handle.z-.43f},ry(.03f));
        const auto bones=animateGrumbo(feet,i*.01f,i*.011f,1,Errand::Mop,0,.2f,0,&trolley);
        for (Bone bone : {LForearm,RForearm}) {
            const V grip=bones[bone].point({0,-model.sizes[bone].y/2-.048f,0});
            const V target=trolley.point(cart::handle+V{bone==LForearm ? -.22f : .22f,0,0});
            require(near(grip,target),"glove missed cart handle");
        }
    }
}

void task(const Staff &model, Errand job) {
    const auto parts = makeBurden(job);
    const auto mesh = geometry(parts);
    std::cout << " " << mesh.triangles();
    require(mesh.triangles() > 200 && mesh.triangles() < 5000,"load outside triangle budget");
    const auto load = [&](float t, float work) {
        return burdenPose(animateGrumbo({},t,0,0,job,work,0,0),job);
    };
    const Pose held = load(0,0), active = load(.45f,1);
    require(Vector3Distance(active.pos,load(1.37f,1).pos) > .02f,"missing work cycle");
    if (job == Errand::Coffee)
        require(std::ranges::count(parts.marks,Imprint::Face::Print,&Imprint::face) == 4,
                "missing espresso stamps");
    if (job == Errand::Deliver)
        require(extent(mesh,held,up) > 1.53f && held.pos.x > .10f,"paper stack too low or centred");
    if (job == Errand::Collect)
        require(active.pos.z < held.pos.z-.12f,"crate does not reach forward");
    if (job == Errand::Mop) {
        require(-extent(mesh,held,down) > .055f,"mop drags in transit");
        require(active.pos.x-load(1.31f,1).pos.x > .49f,"short mop sweep");
        for (int i = 0; i < 36; ++i) {
            const float floor = -extent(mesh,load(.05f*i,1),down);
            require(floor > -.005f && floor < .015f,"mop missed the floor");
        }
    }
    const Pose world{{2,1,-3},ry(.78f)};
    for (int i = 0; i < 100; ++i) {
        const float t = .071f*i;
        for (float work : {0.f,.5f,1.f}) {
            for (float flinch : {0.f,1.f}) {
                const auto at = [&](Pose feet) {
                    return animateGrumbo(feet,t,t*.63f,1-work,job,work,std::sin(t),flinch);
                };
                const auto local = at({}), moved = at(world);
                joints(model,moved,job);
                for (int j = 0; j < BoneCount; ++j)
                    require(near(world.point(local[j].pos),moved[j].pos),"lost feet transform");
                const Pose a = world*burdenPose(local,job), b = burdenPose(moved,job);
                require(near(a.pos,b.pos) && near(rotate(a.rot,front),rotate(b.rot,front)),
                        "load does not follow feet");
            }
        }
    }
}

} // namespace

int main() {
    using namespace office;
    static_assert(BoneCount == 11);
    const Staff model = makeGrumbo();
    for (const auto &part:model.body[Chest].lofts)
        require(part.finish!=Finish::Skin,"a rigid neck protrudes through the skull");
    std::array<MeshData,BoneCount> meshes;
    int total = 0;
    for (int i = 0; i < BoneCount; ++i) {
        const V size = model.sizes[i];
        require(size.x > .07f && size.y > .14f && size.z > .07f,"invalid collision body");
        meshes[i] = geometry(model.body[i]);
        total += meshes[i].triangles();
    }
    const auto neutral = animateGrumbo({},0,0,0,Errand::Coffee,0,0,0);
    const float top = extent(meshes[Head],neutral[Head],up);
    std::cout << "Grumbo: " << total << " triangles, height " << top << " m; loads:";
    require(total < 35000,"model exceeds triangle budget");
    const auto turn = animateGrumbo({},0,0,0,Errand::Coffee,0,.7f,0);
    const auto recoil = animateGrumbo({},0,0,0,Errand::Coffee,0,0,1);
    require(rotate(turn[Head].rot,front).x < -.55f,"head ignores yaw");
    require(recoil[Head].pos.z > neutral[Head].pos.z+.08f,"missing recoil");
    checkHead(model.body[Head],meshes[Head]);
    const float centre = smileHeight(meshes[Head],0);
    const float left = smileHeight(meshes[Head],-.052f), rightCorner = smileHeight(meshes[Head],.052f);
    require(left > centre+.013f && rightCorner > centre+.003f && left > rightCorner+.007f,
            "Grumbo lost his crooked grin");
    const V right{1,0,0};
    require(extent(meshes[Head],{},right)+extent(meshes[Head],{},right*-1) > .44f,
            "missing ear silhouette");
    require(top > 1.30f && top < 1.42f,"wrong standing height");
    require(std::ranges::any_of(model.body[Chest].marks,[](const Imprint &m) {
        return m.text == "GRUMBO" && rotate(m.pose.rot,front).z > .9f;
    }),"missing name patch");
    for (Bone leg : {LShin,RShin})
        require(std::abs(extent(meshes[leg],neutral[leg],down)) < .008f,"standing boot misses floor");
    stance(meshes);
    pushCart(model);
    for (auto job : {Errand::Mop,Errand::Collect,Errand::Deliver,Errand::Coffee})
        task(model,job);
    std::cout << '\n';
}
