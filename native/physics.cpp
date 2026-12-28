#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/GroupFilterTable.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

#include "physics.hpp"

#include <limits>
#include <stdexcept>

namespace office {
namespace {

namespace J = JPH;

struct JoltRuntime {
    J::Factory factory;
    JoltRuntime() {
        J::RegisterDefaultAllocator();
        J::Factory::sInstance = &factory;
        J::RegisterTypes();
    }
    ~JoltRuntime() {
        J::UnregisterTypes();
        J::Factory::sInstance = nullptr;
    }
};

// Each world owns its solver. A warm world never creates worker threads.
constexpr int maxJobs = 2048;
constexpr int maxImpacts = 256;
constexpr float collisionStep = 1.0f / 120.0f;
constexpr float playerPadding = 0.02f;
constexpr J::ObjectLayer fixed = 0, moving = 1, pickOnly = 2;

struct Layers final : J::BroadPhaseLayerInterface, J::ObjectVsBroadPhaseLayerFilter,
                      J::ObjectLayerPairFilter {
    J::uint GetNumBroadPhaseLayers() const override { return 3; }
    J::BroadPhaseLayer GetBroadPhaseLayer(J::ObjectLayer layer) const override {
        return J::BroadPhaseLayer(static_cast<J::uint8>(layer));
    }
    bool ShouldCollide(J::ObjectLayer a, J::ObjectLayer b) const override {
        return a != pickOnly && b != pickOnly && (a == moving || b == moving);
    }
    bool ShouldCollide(J::ObjectLayer a, J::BroadPhaseLayer b) const override {
        return ShouldCollide(a, b.GetValue());
    }
};

struct PlayerLayers final : J::ObjectLayerFilter {
    bool ShouldCollide(J::ObjectLayer layer) const override { return layer != pickOnly; }
};

J::Vec3 jv(V v) { return {v.x, v.y, v.z}; }
V ov(J::Vec3Arg v) { return {v.GetX(), v.GetY(), v.GetZ()}; }
J::Quat jq(Q q) { return J::Quat(q.x, q.y, q.z, q.w).Normalized(); }
Q oq(J::QuatArg q) { return {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}; }

bool finite(V v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool valid(Pose p) {
    const float norm = QuaternionLength(p.rot);
    return finite(p.pos) && std::isfinite(norm) && norm > 0;
}
bool boxSize(V v) { return finite(v) && v.x > 0 && v.y > 0 && v.z > 0; }
bool sameSize(V a, V b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
bool inRange(int i, size_t count) { return i >= 0 && static_cast<size_t>(i) < count; }

J::RefConst<J::Shape> box(V size) {
    // Thin glass needs a smaller convex radius than Jolt's default.
    const float radius = std::min(0.02f, 0.125f * std::min({size.x, size.y, size.z}));
    return new J::BoxShape(jv(size) * 0.5f, radius);
}

J::RefConst<J::Shape> propShape(const Entity &entity, J::TempAllocator &scratch) {
    if (entity.use != Use::Seat || !entity.solid || entity.parts.pieces.empty()) return box(entity.bounds.size);
    // Keep the seat and frame open so a worker can sit without intersecting the chair.
    J::StaticCompoundShapeSettings settings;
    for (const auto &piece : entity.parts.pieces) {
        if (!boxSize(piece.size) || !valid(piece.pose)) continue;
        J::RefConst<J::Shape> shape;
        if (piece.shape == Shape::Cylinder) {
            const float radius = std::min(piece.size.x, piece.size.z) * 0.5f;
            const float halfHeight = piece.size.y * 0.5f;
            shape = new J::CylinderShape(halfHeight, radius, 0.1f * std::min(halfHeight, radius));
        } else {
            shape = box(piece.size);
        }
        settings.AddShape(jv(piece.pose.pos), jq(piece.pose.rot), shape);
    }
    if (settings.mSubShapes.empty()) return box(entity.bounds.size);
    const auto result = settings.Create(scratch);
    if (result.HasError()) throw std::runtime_error("Cannot build the chair collider");
    return result.Get();
}

J::RefConst<J::Shape> capsule(float height, float radius) {
    const float cylinder = height * 0.5f - radius;
    J::RefConst<J::Shape> shape;
    if (cylinder > 0) shape = new J::CapsuleShape(cylinder, radius);
    else shape = new J::SphereShape(radius);
    return new J::RotatedTranslatedShape({0, height * 0.5f, 0}, J::Quat::sIdentity(), shape);
}

// Zero identifies architecture. Other values encode an index and a hit kind.
constexpr J::uint64 objectTag(int index) { return (J::uint64(index) + 1) << 8; }
constexpr J::uint64 personTag(int index, Bone bone) { return objectTag(index) | (1 + int(bone)); }
constexpr int tagIndex(J::uint64 tag) { return int(tag >> 8) - 1; }
constexpr bool isObject(J::uint64 tag) { return tag != 0 && (tag & 255) == 0; }

struct ImpactListener final : J::ContactListener {
    // A worker has one body per bone. Architecture has no tag, so keep its body ID.
    static uint64_t participant(const J::Body &body) {
        const auto tag = body.GetUserData();
        if (tag && !isObject(tag)) return (uint64_t{1} << 32) + tagIndex(tag);
        return body.GetID().GetIndexAndSequenceNumber();
    }

    struct Impact {
        uint64_t first, second;
        float remaining = 0, peak = 0;
        int pending = -1;
    };
    struct Seat {
        int chair = -1;
        V home{};
    };

    vector<Impact> recent;
    vector<Contact> impacts;
    vector<Seat> seats;

    ImpactListener() {
        recent.reserve(maxImpacts);
        impacts.reserve(maxImpacts);
    }

    J::ValidateResult OnContactValidate(const J::Body &a, const J::Body &b, J::RVec3Arg,
                                        const J::CollideShapeResult &) override {
        // Jolt puts the dynamic body first. Animated arms can overlap their own armrests.
        if (b.IsKinematic() && isObject(a.GetUserData())) {
            const int worker = tagIndex(b.GetUserData());
            if (inRange(worker, seats.size()) && seats[worker].chair == tagIndex(a.GetUserData()) &&
                (a.GetPosition() - jv(seats[worker].home)).LengthSq() < 0.03f * 0.03f &&
                a.GetLinearVelocity().LengthSq() < 1 && a.GetAngularVelocity().LengthSq() < 1)
                return J::ValidateResult::RejectAllContactsForThisBodyPair;
        }
        return J::ValidateResult::AcceptAllContactsForThisBodyPair;
    }

    void advance(float dt) {
        for (auto &impact : recent) impact.remaining -= dt;
        std::erase_if(recent, [](const Impact &impact) { return impact.remaining <= 0; });
    }

    vector<Contact> drain() {
        if (impacts.empty()) return {};
        vector<Contact> result(impacts.begin(), impacts.end());
        for (auto &impact : recent) impact.pending = -1;
        impacts.clear();
        return result;
    }

    void record(uint64_t a, uint64_t b, Contact contact) {
        if (a > b) std::swap(a, b);
        auto it = std::find_if(recent.begin(), recent.end(), [=](const Impact &impact) {
            return impact.first == a && impact.second == b;
        });
        if (it == recent.end()) {
            if (impacts.size() == maxImpacts) return;
            if (recent.size() == maxImpacts) {
                it = std::min_element(recent.begin(), recent.end(), [](const Impact &x, const Impact &y) {
                    return x.remaining < y.remaining;
                });
                *it = {a, b};
            } else {
                recent.push_back({a, b});
                it = recent.end() - 1;
            }
        }
        // Require a quiet interval. Continuous chatter never starts another impact.
        it->remaining = 0.15f;
        if (contact.speed <= it->peak) return;
        if (it->pending >= 0) {
            contact.previousSpeed = impacts[it->pending].previousSpeed;
            impacts[it->pending] = contact;
        } else {
            if (impacts.size() == maxImpacts) return;
            it->pending = int(impacts.size());
            contact.previousSpeed = it->peak;
            impacts.push_back(contact);
        }
        it->peak = contact.speed;
    }

    void OnContactAdded(const J::Body &a, const J::Body &b, const J::ContactManifold &m,
                        J::ContactSettings &) override {
        if (m.mRelativeContactPointsOn1.empty()) return;
        const auto point = (m.GetWorldSpaceContactPointOn1(0) + m.GetWorldSpaceContactPointOn2(0)) * 0.5f;
        const float speed = (a.GetPointVelocity(point) - b.GetPointVelocity(point)).Dot(m.mWorldSpaceNormal);
        if (speed < 1.25f) return;
        const auto aTag = a.GetUserData(), bTag = b.GetUserData();
        const int object = isObject(aTag) && a.IsDynamic() ? tagIndex(aTag)
            : isObject(bTag) ? tagIndex(bTag) : isObject(aTag) ? tagIndex(aTag) : -1;
        const int other = isObject(aTag) && isObject(bTag) ?
            (object == tagIndex(aTag) ? tagIndex(bTag) : tagIndex(aTag)) : -1;
        const int employee = aTag && !isObject(aTag) ? tagIndex(aTag) :
            bTag && !isObject(bTag) ? tagIndex(bTag) : -1;
        const auto sign = isObject(aTag) && object == tagIndex(aTag) ? 1.f : -1.f;
        record(participant(a), participant(b),
               {ov(point), speed, object, other, employee, ov(m.mWorldSpaceNormal) * sign});
    }
};

struct PropBody {
    Pose rest{};
    J::BodyID id;
    float mass = 0;
    bool present = true;
};

struct WorkerBody {
    Skeleton animation{};
    std::array<V, BoneCount> sizes{};
    std::array<J::BodyID, BoneCount> ids;
    std::array<J::Ref<J::TwoBodyConstraint>, BoneCount - 1> joints;
    bool fallen = false;
};

struct HeldBody {
    J::BodyID id;
    V anchor{}, goal{};
    float mass = 0;
    std::optional<Q> orientation;
};

constexpr std::array<float, BoneCount> boneMass = {10, 18, 5, 2.7f, 1.7f, 2.7f, 1.7f, 6, 4, 6, 4};

struct Joint {
    Bone parent, child;
    float bend, side, twist;
};

constexpr Joint links[] = {
    {Hips, Chest, 0.35f, 0.35f, 0.3f}, {Chest, Head, 0.55f, 0.55f, 0.65f},
    {Chest, LArm, 1.3f, 1.3f, 0.85f}, {LArm, LForearm, 1.2f, 0.25f, 0.25f},
    {Chest, RArm, 1.3f, 1.3f, 0.85f}, {RArm, RForearm, 1.2f, 0.25f, 0.25f},
    {Hips, LThigh, 1.05f, 0.65f, 0.45f}, {LThigh, LShin, 1.05f, 0.15f, 0.18f},
    {Hips, RThigh, 1.05f, 0.65f, 0.45f}, {RThigh, RShin, 1.05f, 0.15f, 0.18f},
};

J::uint capacity(const Level &level) {
    // The local caretaker has a physical slot after the last workstation.
    constexpr size_t limit = 65536;
    if (level.solids.size() > limit || level.objects.size() > limit || level.stations.size() > limit)
        throw std::length_error("Office exceeds the physics body limit");
    const size_t count = level.solids.size() + level.objects.size() + (level.stations.size() + 1) * BoneCount;
    if (count > limit) throw std::length_error("Office exceeds the physics body limit");
    return static_cast<J::uint>(std::min(count + 1024, limit));
}

} // namespace

struct Physics::Impl {
    Layers layers;
    ImpactListener impacts;
    J::Ref<J::GroupFilterTable> selfFilter = new J::GroupFilterTable(1);
    J::TempAllocatorImpl scratch{16 * 1024 * 1024};
    J::JobSystemSingleThreaded jobs{maxJobs};
    J::PhysicsSystem world;
    vector<PropBody> props;
    vector<WorkerBody> workers;
    uint64_t falls = 0;
    HeldBody held;
    std::unique_ptr<J::CharacterVirtual> player;
    J::RefConst<J::Shape> requestedShape;
    float playerHeight = 0, playerRadius = 0, requestedHeight = 0, requestedRadius = 0;

    explicit Impl(const Level &level) {
        const auto count = capacity(level);
        world.Init(count, 1, count * 8, count * 4, layers, layers, layers);
        world.SetContactListener(&impacts);
        world.SetGravity({0, -9.81f, 0});
        for (const auto &solid : level.solids) {
            if (boxSize(solid.size)) create(solid.pose, box(solid.size), fixed, J::EMotionType::Static, 0, 0);
        }
        props.reserve(level.objects.size());
        for (const auto &entity : level.objects) add(entity);
        workers.resize(level.stations.size()+1);
        impacts.seats.resize(level.stations.size());
        for (size_t i = 0; i < level.stations.size(); ++i) {
            const int chair = level.stations[i].chair;
            if (inRange(chair, props.size())) impacts.seats[i] = {chair, props[chair].rest.pos};
        }
        world.OptimizeBroadPhase();
    }

    J::BodyInterface &bodies() { return world.GetBodyInterface(); }
    const J::BodyInterface &bodies() const { return world.GetBodyInterface(); }

    J::BodyID create(Pose pose, const J::Shape *shape, J::ObjectLayer layer, J::EMotionType motion,
                     float mass, J::uint64 tag, J::CollisionGroup group = {}) {
        if (!valid(pose)) throw std::invalid_argument("Invalid physics pose");
        J::BodyCreationSettings settings(shape, jv(pose.pos), jq(pose.rot), motion, layer);
        settings.mUserData = tag;
        settings.mCollisionGroup = group;
        settings.mFriction = 0.65f;
        settings.mRestitution = motion == J::EMotionType::Dynamic ? 0.12f : 0;
        if (motion == J::EMotionType::Dynamic && shape->GetType() == J::EShapeType::Compound) {
            // Merging wheel and rail contacts lets thin supports sink into the floor.
            settings.mUseManifoldReduction = false;
        }
        if (motion != J::EMotionType::Static) {
            settings.mOverrideMassProperties = J::EOverrideMassProperties::CalculateInertia;
            settings.mMassPropertiesOverride.mMass = mass;
            settings.mMotionQuality = J::EMotionQuality::LinearCast;
            settings.mMaxLinearVelocity = 65;
            settings.mAngularDamping = 0.15f;
        }
        auto id = bodies().CreateAndAddBody(settings, J::EActivation::DontActivate);
        if (id.IsInvalid()) throw std::runtime_error("Office physics body capacity exhausted");
        if (motion == J::EMotionType::Dynamic) bodies().ActivateBody(id);
        return id;
    }

    int add(const Entity &entity) {
        if (props.size() == size_t(std::numeric_limits<int>::max()))
            throw std::length_error("Office object index capacity exhausted");
        if (!valid(entity.bounds.pose) || !std::isfinite(entity.mass))
            throw std::invalid_argument("Invalid office object pose or mass");
        const int index = int(props.size());
        props.push_back({entity.bounds.pose, {}, std::max(entity.mass, 0.0f), true});
        auto &prop = props.back();
        if (!boxSize(entity.bounds.size)) return index;
        const bool dynamic = prop.mass > 0;
        const auto layer = entity.solid ? (dynamic ? moving : fixed) : pickOnly;
        const auto motion = dynamic ? J::EMotionType::Dynamic : J::EMotionType::Static;
        try {
            prop.id = create(entity.bounds.pose, propShape(entity, scratch), layer, motion, prop.mass, objectTag(index));
        } catch (...) {
            props.pop_back();
            throw;
        }
        return index;
    }

    void remove(J::BodyID id) {
        if (id.IsInvalid()) return;
        if (held.id == id) held = {};
        wakeNeighbours(id);
        bodies().RemoveBody(id);
        bodies().DestroyBody(id);
    }

    void wakeNeighbours(J::BodyID id) {
        J::AABox bounds;
        {
            const J::BodyLockRead lock(world.GetBodyLockInterface(), id);
            if (!lock.Succeeded() || lock.GetBody().GetObjectLayer() == pickOnly) return;
            bounds = lock.GetBody().GetWorldSpaceBounds();
        }
        // A sleeping prop needs to fall when its support is removed or moved.
        bounds.ExpandBy(J::Vec3::sReplicate(world.GetPhysicsSettings().mSpeculativeContactDistance));
        bodies().ActivateBodiesInAABox(bounds, J::SpecifiedBroadPhaseLayerFilter(J::BroadPhaseLayer(moving)),
                                      J::SpecifiedObjectLayerFilter(moving));
    }

    Pose transform(J::BodyID id) const {
        J::RVec3 pos;
        J::Quat rot;
        bodies().GetPositionAndRotation(id, pos, rot);
        return {ov(pos), oq(rot)};
    }

    bool makeFallen(int index) {
        if (!inRange(index, workers.size())) return false;
        auto &worker = workers[index];
        if (worker.ids[Hips].IsInvalid()) return false;
        if (worker.fallen) return true;

        auto &bodyInterface = world.GetBodyInterfaceNoLock();
        for (size_t i = 0; i < worker.joints.size(); ++i) {
            const auto link = links[i];
            const Pose child = worker.animation[link.child];
            // Animated limb poses point local +Y at the proximal joint.
            const float end = worker.sizes[link.child].y * (link.child >= LArm ? 0.5f : -0.5f);
            const auto rotation = jq(child.rot);
            J::SwingTwistConstraintSettings settings;
            settings.mPosition1 = settings.mPosition2 = jv(child.pos) + rotation * J::Vec3(0, end, 0);
            settings.mTwistAxis1 = settings.mTwistAxis2 = rotation * J::Vec3::sAxisY();
            settings.mPlaneAxis1 = settings.mPlaneAxis2 = rotation * J::Vec3::sAxisX();
            settings.mNormalHalfConeAngle = link.side;
            settings.mPlaneHalfConeAngle = link.bend;
            settings.mTwistMinAngle = -link.twist;
            settings.mTwistMaxAngle = link.twist;
            settings.mMaxFrictionTorque = 1.5f;
            worker.joints[i] = bodyInterface.CreateConstraint(&settings, worker.ids[link.parent], worker.ids[link.child]);
        }
        for (auto id : worker.ids)
            bodies().SetMotionType(id, J::EMotionType::Dynamic, J::EActivation::Activate);
        for (auto &joint : worker.joints) world.AddConstraint(joint);
        worker.fallen = true;
        ++falls;
        return true;
    }

    J::BodyID target(const Hit &hit, float &mass) const {
        if (hit.kind == HitKind::Object && inRange(hit.index, props.size())) {
            const auto &prop = props[hit.index];
            mass = prop.mass;
            if (prop.present) return prop.id;
        }
        if (hit.kind == HitKind::Person && inRange(hit.index, workers.size()) && inRange(hit.bone, BoneCount)) {
            mass = boneMass[hit.bone];
            return workers[hit.index].ids[hit.bone];
        }
        return {};
    }

    void pull() {
        if (held.id.IsInvalid()) return;
        const auto pose = transform(held.id);
        const auto point = jv(pose.point(held.anchor));
        if (held.orientation) {
            // Drive the load toward the chosen angle without teleporting it through a wall.
            Q difference = compose(*held.orientation, QuaternionInvert(pose.rot));
            if (difference.w < 0) difference = Vector4Negate(difference);
            V axis;
            float angle;
            QuaternionToAxisAngle(difference, &axis, &angle);
            bodies().SetAngularVelocity(held.id, jv(axis)*std::min(angle*17.f,9.f));
        }
        const auto velocity = bodies().GetPointVelocity(held.id, point);
        // Damping at the grab point lets an off-centre load swing without pumping energy into it.
        auto acceleration = (jv(held.goal) - point) * 105 - velocity * 18 - world.GetGravity();
        const float length = acceleration.Length();
        if (length > 120) acceleration *= 120 / length;
        bodies().AddForce(held.id, acceleration * held.mass, point);
    }
};

Physics::Physics() {
    static JoltRuntime runtime;
    impl = std::make_unique<Impl>(Level{});
}

Physics::~Physics() = default;

void Physics::reset(const Level &level) { impl = std::make_unique<Impl>(level); }
int Physics::addObject(const Entity &entity) { return impl->add(entity); }

void Physics::removeObject(int index) {
    if (!present(index)) return;
    auto &prop = impl->props[index];
    impl->remove(prop.id);
    prop.id = {};
    prop.present = false;
}

bool Physics::present(int index) const {
    return inRange(index, impl->props.size()) && impl->props[index].present;
}

Pose Physics::object(int index) const {
    if (!inRange(index, impl->props.size())) return {};
    const auto &prop = impl->props[index];
    return prop.id.IsInvalid() ? prop.rest : impl->transform(prop.id);
}

void Physics::nearby(V centre, V halfExtent, vector<int> &objects, vector<int> &fallen) const {
    objects.clear();
    fallen.clear();
    if (!finite(centre) || !boxSize(halfExtent)) return;
    struct Layers final : J::BroadPhaseLayerFilter {
        bool ShouldCollide(J::BroadPhaseLayer layer) const override {
            return layer != J::BroadPhaseLayer(fixed);
        }
    } layers;
    struct Bodies final : J::CollideShapeBodyCollector {
        const Impl &scene;
        const J::AABox &bounds;
        vector<int> &objects, &fallen;
        Bodies(const Impl &scene, const J::AABox &bounds, vector<int> &objects, vector<int> &fallen)
            : scene(scene), bounds(bounds), objects(objects), fallen(fallen) {}
        void AddHit(const J::BodyID &id) override {
            // The broad phase can retain the previous bounds until the next physics step.
            const J::BodyLockRead body(scene.world.GetBodyLockInterfaceNoLock(), id);
            if (!body.Succeeded() || !bounds.Overlaps(body.GetBody().GetWorldSpaceBounds())) return;
            const auto tag = body.GetBody().GetUserData();
            if (!tag) return;
            const int index = tagIndex(tag);
            if (isObject(tag)) {
                if (scene.props[index].mass > 0) objects.push_back(index);
            } else if (tag == personTag(index, Hips) && scene.workers[index].fallen) {
                fallen.push_back(index);
            }
        }
    };
    const J::AABox bounds(jv(centre-halfExtent), jv(centre+halfExtent));
    Bodies bodies(*impl, bounds, objects, fallen);
    impl->world.GetBroadPhaseQuery().CollideAABox(bounds, bodies, layers);
}

void Physics::moveObject(int index, Pose pose) {
    if (!present(index) || !valid(pose)) return;
    auto &prop = impl->props[index];
    prop.rest = pose;
    if (prop.id.IsInvalid()) return;
    auto &bodies = impl->bodies();
    impl->wakeNeighbours(prop.id);
    if (prop.mass > 0) {
        bodies.InvalidateContactCache(prop.id);
        bodies.SetPositionRotationAndVelocity(prop.id, jv(pose.pos), jq(pose.rot), J::Vec3::sZero(), J::Vec3::sZero());
        bodies.ActivateBody(prop.id);
    } else {
        bodies.SetPositionAndRotationWhenChanged(prop.id, jv(pose.pos), jq(pose.rot), J::EActivation::DontActivate);
    }
    impl->wakeNeighbours(prop.id);
}

bool Physics::canRestoreChair(int chair, int employee, Pose home) const {
    const auto &seats = impl->impacts.seats;
    if (!valid(home) || !present(chair) || !inRange(employee, seats.size()) ||
        seats[employee].chair != chair) return false;
    const auto id = impl->props[chair].id;
    if (id.IsInvalid() || id == impl->held.id) return false;

    struct Obstacles final : J::BodyFilter {
        J::BodyID chair, held;
        int employee;
        Obstacles(J::BodyID chair, J::BodyID held, int employee)
            : chair(chair), held(held), employee(employee) {}
        bool ShouldCollide(const J::BodyID &id) const override { return id != chair; }
        bool ShouldCollideLocked(const J::Body &body) const override {
            if (body.GetObjectLayer() == pickOnly && body.GetID() != held) return false;
            const auto tag = body.GetUserData();
            return !tag || isObject(tag) || tagIndex(tag) != employee;
        }
    } obstacles(id, impl->held.id, employee);

    const auto shape = impl->bodies().GetShape(id);
    const auto rotation = jq(home.rot);
    const auto centre = jv(home.pos) + rotation * shape->GetCenterOfMass();
    const auto transform = J::RMat44::sRotationTranslation(rotation, centre);
    const auto scale = J::Vec3::sReplicate(1);
    struct Overlap final : J::CollideShapeCollector {
        float bottom;
        bool stationary = false;
        explicit Overlap(float bottom) : bottom(bottom) {}
        void OnBody(const J::Body &body) override { stationary = body.IsStatic(); }
        void AddHit(const J::CollideShapeResult &hit) override {
            // The wheels can sit a few millimetres into their support.
            constexpr float tolerance = .003f;
            if (stationary && hit.mPenetrationDepth <= tolerance &&
                hit.mContactPointOn1.GetY() <= bottom + tolerance &&
                hit.mPenetrationAxis.GetY() < -.95f * hit.mPenetrationAxis.Length()) return;
            ForceEarlyOut();
        }
    } overlap(shape->GetWorldSpaceBounds(transform, scale).mMin.GetY() - centre.GetY());
    impl->world.GetNarrowPhaseQuery().CollideShape(shape, scale, transform, {}, centre, overlap, {}, {}, obstacles);
    return !overlap.ShouldEarlyOut();
}

void Physics::step(float dt) {
    if (!std::isfinite(dt) || dt <= 0) return;
    // The caller schedules fixed ticks. Bound even an accidental long tick.
    dt = std::min(dt, 4 * collisionStep);
    const int steps = static_cast<int>(std::ceil(dt / collisionStep));
    for (int i = 0; i < steps; ++i) {
        impl->impacts.advance(dt / steps);
        impl->pull();
        const auto error = impl->world.Update(dt / steps, 1, &impl->scratch, &impl->jobs);
        if (error != J::EPhysicsUpdateError::None)
            throw std::runtime_error("Office physics collision capacity exhausted");
    }
}

vector<Contact> Physics::contacts() { return impl->impacts.drain(); }

Hit Physics::pick(Ray ray, float reach) const {
    if (!finite(ray.position) || !finite(ray.direction) || !std::isfinite(reach) || reach <= 0) return {};
    const auto direction = jv(ray.direction);
    if (direction.IsNearZero()) return {};
    const J::RRayCast cast(jv(ray.position), direction.Normalized() * reach);
    J::RayCastResult result;
    if (!impl->world.GetNarrowPhaseQuery().CastRay(cast, result)) return {};
    const J::BodyLockRead lock(impl->world.GetBodyLockInterface(), result.mBodyID);
    if (!lock.Succeeded()) return {};
    const auto &body = lock.GetBody();
    const auto point = cast.GetPointOnRay(result.mFraction);
    const auto tag = body.GetUserData();
    const auto kind = tag == 0 ? HitKind::Wall : isObject(tag) ? HitKind::Object : HitKind::Person;
    const auto bone = kind == HitKind::Person ? Bone((tag & 255) - 1) : Chest;
    return {kind, tagIndex(tag), bone, ov(point), ov(body.GetWorldSpaceSurfaceNormal(result.mSubShapeID2, point)),
            result.mFraction * reach};
}

bool Physics::passage(int walker, V from, V to, float height, float radius) const {
    if (!finite(from) || !finite(to) || !std::isfinite(height) || !std::isfinite(radius)
        || radius <= 0 || height <= 2 * radius) return false;
    struct Others final : J::BodyFilter {
        int walker;
        explicit Others(int index): walker(index) {}
        bool ShouldCollideLocked(const J::Body &body) const override {
            const auto tag=body.GetUserData();
            return !tag || isObject(tag) || tagIndex(tag)!=walker;
        }
    } others(walker);
    const auto &query=impl->world.GetNarrowPhaseQuery();
    const J::CapsuleShape shape(height*.5f-radius,radius);
    const auto centre=jv(from+up*(height*.5f+.02f));
    const auto start=J::RMat44::sTranslation(centre);
    const auto scale=J::Vec3::sReplicate(1);
    const PlayerLayers layers;
    if (Vector3DistanceSqr(from,to)<1e-8f) {
        J::AnyHitCollisionCollector<J::CollideShapeCollector> overlap;
        query.CollideShape(&shape,scale,start,{},centre,overlap,{},layers,others);
        return !overlap.HadHit();
    }
    const J::RShapeCast cast(&shape,scale,start,jv(to-from));
    J::AnyHitCollisionCollector<J::CastShapeCollector> blocked;
    query.CastShape(cast,{},centre,blocked,{},layers,others);
    return !blocked.HadHit();
}

std::optional<V> Physics::standing(V feet, float height, float radius) const {
    if (!finite(feet) || !std::isfinite(height) || !std::isfinite(radius)
        || radius <= 0 || height <= 2 * radius) return {};

    const auto &query = impl->world.GetNarrowPhaseQuery();
    const J::SpecifiedBroadPhaseLayerFilter architecture{J::BroadPhaseLayer(fixed)};
    auto floor = [&](V point) -> std::optional<V> {
        const J::RRayCast ray(jv(point + up * 0.25f), {0, -0.5f, 0});
        J::RayCastResult hit;
        if (!query.CastRay(ray, hit, architecture) || hit.mFraction <= 0
            || impl->bodies().GetUserData(hit.mBodyID) != 0) return {};
        return ov(ray.GetPointOnRay(hit.mFraction));
    };
    const auto ground = floor(feet);
    if (!ground) return {};

    // Match CharacterVirtual's padding. Leave a millimetre above the supporting slab.
    const J::CapsuleShape shape(height * 0.5f - radius, radius + playerPadding);
    const auto centre = jv(*ground + up * (height * 0.5f + playerPadding + 0.001f));
    const auto start = J::RMat44::sTranslation(centre);
    const auto scale = J::Vec3::sReplicate(1);
    const PlayerLayers layers;
    J::AnyHitCollisionCollector<J::CollideShapeCollector> overlap;
    query.CollideShape(&shape, scale, start, {}, centre, overlap, {}, layers);
    if (overlap.HadHit()) return {};

    // A capsule can fit in a gap between desks with no way out.
    for (int i = 0; i < 8; ++i) {
        const float angle = i * PI / 4;
        const V step = V{std::cos(angle), 0, std::sin(angle)} * 0.45f;
        const J::RShapeCast cast(&shape, scale, start, jv(step));
        J::AnyHitCollisionCollector<J::CastShapeCollector> blocked;
        query.CastShape(cast, {}, centre, blocked, {}, layers);
        if (!blocked.HadHit() && floor(*ground + step)) return ground;
    }
    return {};
}

V Physics::move(V feet, V displacement, float height, float radius, bool &grounded) const {
    if (!finite(feet) || !finite(displacement) || !std::isfinite(height) || !std::isfinite(radius)
        || height <= 0 || radius <= 0) {
        grounded = false;
        return feet;
    }
    auto &state = *impl;
    radius = std::min(radius, height * 0.5f);
    const PlayerLayers layers;
    if (!state.player) {
        J::CharacterVirtualSettings settings;
        settings.mCharacterPadding = playerPadding;
        settings.mShape = capsule(height, radius);
        settings.mSupportingVolume = J::Plane(J::Vec3::sAxisY(), -radius);
        settings.mMaxSlopeAngle = J::DegreesToRadians(48);
        state.player = std::make_unique<J::CharacterVirtual>(&settings, jv(feet), J::Quat::sIdentity(), 0, &state.world);
        state.playerHeight = height;
        state.playerRadius = radius;
    }
    auto &player = *state.player;
    player.SetPosition(jv(feet));
    player.SetLinearVelocity(jv(displacement) / collisionStep);
    if (height != state.playerHeight || radius != state.playerRadius) {
        if (height != state.requestedHeight || radius != state.requestedRadius) {
            state.requestedShape = capsule(height, radius);
            state.requestedHeight = height;
            state.requestedRadius = radius;
        }
        if (player.SetShape(state.requestedShape, 0.025f, {}, layers, {}, {}, state.scratch)) {
            state.playerHeight = height;
            state.playerRadius = radius;
            player.SetSupportingVolume(J::Plane(J::Vec3::sAxisY(), -radius));
        }
    }

    player.RefreshContacts({}, layers, {}, {}, state.scratch);
    J::CharacterVirtual::ExtendedUpdateSettings settings;
    settings.mWalkStairsStepUp = {0, 0.24f, 0};
    settings.mStickToFloorStepDown = {0, grounded && displacement.y <= 0 ? -0.15f : 0, 0};
    // Displacement already includes the caller's gravity and jump integration.
    player.ExtendedUpdate(collisionStep, state.world.GetGravity(), settings, {}, layers, {}, {}, state.scratch);
    grounded = player.GetGroundState() == J::CharacterBase::EGroundState::OnGround;
    return ov(player.GetPosition());
}

void Physics::staff(int index, const Skeleton &pose, const std::array<V, BoneCount> &sizes) {
    if (!inRange(index, impl->workers.size())) return;
    for (int i = 0; i < BoneCount; ++i) {
        if (!valid(pose[i]) || !boxSize(sizes[i])) return;
    }
    auto &worker = impl->workers[index];
    worker.animation = pose;
    if (worker.fallen) return;
    if (worker.ids[Hips].IsInvalid()) {
        const J::CollisionGroup group(impl->selfFilter, static_cast<J::uint32>(index), 0);
        try {
            for (int i = 0; i < BoneCount; ++i) {
                worker.ids[i] = impl->create(pose[i], box(sizes[i]), moving, J::EMotionType::Kinematic,
                                             boneMass[i], personTag(index, Bone(i)), group);
            }
        } catch (...) {
            for (auto &id : worker.ids) {
                impl->remove(id);
                id = {};
            }
            throw;
        }
        worker.sizes = sizes;
        return;
    }
    auto &bodies = impl->bodies();
    for (int i = 0; i < BoneCount; ++i) {
        if (!sameSize(worker.sizes[i], sizes[i])) bodies.SetShape(worker.ids[i], box(sizes[i]), false, J::EActivation::DontActivate);
        bodies.SetPositionAndRotationWhenChanged(worker.ids[i], jv(pose[i].pos), jq(pose[i].rot), J::EActivation::DontActivate);
    }
    worker.sizes = sizes;
}

uint64_t Physics::fallCount() const { return impl->falls; }

bool Physics::fallen(int index) const {
    return inRange(index, impl->workers.size()) && impl->workers[index].fallen;
}

Skeleton Physics::pose(int index) const {
    if (!inRange(index, impl->workers.size())) return {};
    const auto &worker = impl->workers[index];
    if (!worker.fallen) return worker.animation;
    Skeleton result;
    for (int i = 0; i < BoneCount; ++i) result[i] = impl->transform(worker.ids[i]);
    return result;
}

void Physics::topple(int index, Bone hit, V impulse) {
    if (!inRange(hit, BoneCount) || !finite(impulse) || !impl->makeFallen(index)) return;
    impl->bodies().AddImpulse(impl->workers[index].ids[hit], jv(impulse));
}

void Physics::recover(int index) {
    if (!fallen(index)) return;
    auto &worker = impl->workers[index];
    for (auto &joint : worker.joints) {
        impl->world.RemoveConstraint(joint);
        joint = nullptr;
    }
    auto &bodies = impl->bodies();
    for (int i = 0; i < BoneCount; ++i) {
        const auto id = worker.ids[i];
        if (impl->held.id == id) impl->held = {};
        bodies.DeactivateBody(id);
        bodies.SetMotionType(id, J::EMotionType::Kinematic, J::EActivation::DontActivate);
        bodies.SetPositionRotationAndVelocity(id, jv(worker.animation[i].pos), jq(worker.animation[i].rot),
                                             J::Vec3::sZero(), J::Vec3::sZero());
    }
    worker.fallen = false;
}

void Physics::push(const Hit &hit, V impulse) {
    if (!finite(impulse) || !finite(hit.point)) return;
    float mass = 0;
    const auto id = impl->target(hit, mass);
    if (id.IsInvalid() || mass <= 0) return;
    if (hit.kind == HitKind::Person && !impl->makeFallen(hit.index)) return;
    impl->bodies().AddImpulse(id, jv(impulse), jv(hit.point));
}

bool Physics::grab(const Hit &hit) {
    if (holding() || !finite(hit.point)) return false;
    float mass = 0;
    const auto id = impl->target(hit, mass);
    if (id.IsInvalid() || mass <= 0) return false;
    if (hit.kind == HitKind::Person && !impl->makeFallen(hit.index)) return false;
    impl->held = {id, impl->transform(id).local(hit.point), hit.point, mass};
    impl->bodies().ActivateBody(id);
    return true;
}

void Physics::drag(V goal) {
    if (holding() && finite(goal)) impl->held.goal = goal;
}

void Physics::turnLoad(Q change) {
    if (!holding() || !valid(Pose{{},change})) return;
    auto &held = impl->held;
    if (!held.orientation) held.orientation = impl->transform(held.id).rot;
    held.orientation = QuaternionNormalize(compose(change,*held.orientation));
}

void Physics::release(V impulse) {
    if (!holding()) return;
    const auto held = std::exchange(impl->held, {});
    if (!finite(impulse) || Vector3LengthSqr(impulse) == 0) return;
    const auto point = impl->transform(held.id).point(held.anchor);
    impl->bodies().AddImpulse(held.id, jv(impulse), jv(point));
}

bool Physics::holding() const { return !impl->held.id.IsInvalid(); }

} // namespace office
