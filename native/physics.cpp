#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>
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
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

#include "physics.hpp"
#include "cart.hpp"
#include "monitor_arm.hpp"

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

J::RefConst<J::Shape> box(V size,J::uint64 solid=0) {
    // Thin glass needs a smaller convex radius than Jolt's default.
    const float radius = std::min(0.02f, 0.125f * std::min({size.x, size.y, size.z}));
    auto *shape=new J::BoxShape(jv(size)*.5f,radius);
    shape->SetUserData(solid);
    return shape;
}

// Structural boxes use small, one-based indices. Only cart wheels request rolling friction.
constexpr J::uint64 wheelTag=J::uint64{1}<<63;

J::RefConst<J::Shape> cartShape(J::TempAllocator &scratch) {
    J::StaticCompoundShapeSettings frame;
    const auto straight = J::Quat::sIdentity();
    frame.AddShape({0,cart::deck-.049f,0},straight,box({cart::size.x,.098f,cart::size.z}));
    frame.AddShape({0,cart::deck+.045f,cart::handle.z},straight,box({.736f,.09f,.07f}));
    const float height = cart::handle.y-cart::deck;
    J::Ref<J::SphereShape> wheel = new J::SphereShape(cart::wheelRadius);
    wheel->SetUserData(wheelTag);
    for (float side : {-1.f,1.f}) {
        const float x = side*cart::rail;
        frame.AddShape({x,cart::deck+.035f,0},straight,box({.05f,.07f,1.289f}));
        frame.AddShape({side*.365f,cart::deck+height*.5f,cart::handle.z},straight,box({.048f,height,.048f}));
        for (float end : {-1.f,1.f})
            frame.AddShape({side*cart::wheel.x,cart::wheel.y,end*cart::wheel.z},straight,wheel);
    }
    frame.AddShape(jv(cart::handle),straight,box({.79f,.058f,.058f}));
    frame.AddShape(jv(cart::handle-up*.166f),straight,box({.746f,.162f,.048f}));
    frame.AddShape(jv(cart::bell),straight,new J::SphereShape(.055f));
    const auto result = frame.Create(scratch);
    if (result.HasError()) throw std::runtime_error("Cannot build the cart collider");
    return result.Get();
}

J::RefConst<J::Shape> propShape(const Entity &entity, J::TempAllocator &scratch) {
    if (entity.use == Use::Cart) return cartShape(scratch);
    if (entity.model == cableDrum) {
        const V size = entity.bounds.size;
        return new J::RotatedTranslatedShape(J::Vec3::sZero(),jq(rz(PI/2)),
            new J::CylinderShape(size.x*.5f,size.y*.5f,.012f));
    }
    if (entity.model == springDuck) {
        // A flat foot keeps the spring upright. Round shoulders let a sideways impact tumble.
        J::StaticCompoundShapeSettings duck;
        const auto straight = J::Quat::sIdentity();
        duck.AddShape({0,-.238f,0},straight,new J::CylinderShape(.082f,.184f,.016f));
        duck.AddShape({0,-.044f,-.044f},straight,new J::CylinderShape(.128f,.227f,.085f));
        duck.AddShape({0,.165f,.102f},straight,new J::SphereShape(.155f));
        return duck.Create(scratch).Get();
    }
    if (entity.use==Use::Throne) {
        J::StaticCompoundShapeSettings throne;
        throne.AddShape(J::Vec3::sZero(),J::Quat::sIdentity(),box(entity.bounds.size));
        throne.AddShape({0,1.04f,.36f},J::Quat::sIdentity(),box({1.05f,1.16f,.176f}));
        return throne.Create(scratch).Get();
    }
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
    vector<J::BodyID> drivers;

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

    void OnContactPersisted(const J::Body &a, const J::Body &b, const J::ContactManifold &m,
                            J::ContactSettings &settings) override {
        // The casters roll freely. The mat and rails retain the usual grip.
        if (a.GetShape()->GetSubShapeUserData(m.mSubShapeID1) == wheelTag ||
            b.GetShape()->GetSubShapeUserData(m.mSubShapeID2) == wheelTag)
            settings.mCombinedFriction = .025f;
        // A driven chair rolls on the floor but still grips walls and obstacles.
        for (auto id : drivers)
            if ((a.GetID() == id && m.mWorldSpaceNormal.GetY() < -.85f) ||
                (b.GetID() == id && m.mWorldSpaceNormal.GetY() > .85f))
                settings.mCombinedFriction = .035f;
    }

    void OnContactAdded(const J::Body &a, const J::Body &b, const J::ContactManifold &m,
                        J::ContactSettings &settings) override {
        OnContactPersisted(a,b,m,settings);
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
    bool monitor = false;
    bool mug = false;
    bool cart = false;
    bool chair = false;
    bool magnetic = false;
    size_t slot = 0;
};

struct WorkerBody {
    Skeleton animation{};
    std::array<V, BoneCount> sizes{};
    std::array<J::BodyID, BoneCount> ids;
    std::array<J::Ref<J::TwoBodyConstraint>, BoneCount - 1> joints;
    bool fallen = false;
    float tension = 0;
};

struct HeldBody {
    J::BodyID id;
    V anchor{}, goal{};
    float mass = 0;
    std::optional<Q> orientation;
};

constexpr std::array<float, BoneCount> boneMass = {10, 18, 5, 2.7f, 1.7f, 2.7f, 1.7f, 6, 4, 6, 4};

struct JointProfile {
    // Degrees about local X. A zero side range selects a hinge.
    float rest, centre, bend, side, twist;
    float stiffness, damping, torque;

    void tune(J::MotorSettings &motor,float pull,float fraction,float scale=1) const {
        const float edge=std::clamp((fraction-.60f)/.40f,0.f,1.f);
        const float brake=edge*edge;
        // Give the damper enough torque to brake before Jolt reaches the hard stop.
        motor.mSpringSettings={J::ESpringMode::StiffnessAndDamping,
                               stiffness*scale*pull,damping*scale*(1+18*brake)};
        motor.SetTorqueLimit(torque*scale*(1+1.5f*brake));
    }
};

struct Joint : JointProfile {
    Bone parent, child;
};

constexpr JointProfile spine{-7, -10, 42, 30, 38, 120, 10.6f, 122};
constexpr JointProfile neck{-6, 0, 60, 42, 85, 15, 1.30f, 26};
constexpr JointProfile shoulder{18, 35, 95, 105, 115, 20, 2.0f, 37};
constexpr JointProfile elbow{38, 0, 150, 0, 0, 13, .86f, 22};
constexpr JointProfile hip{24, 50, 72, 48, 42, 48, 5.3f, 82};
constexpr JointProfile knee{32, 0, 140, 0, 0, 36, 2.8f, 60};
constexpr Joint links[] = {
    {spine, Hips, Chest}, {neck, Chest, Head},
    {shoulder, Chest, LArm}, {elbow, LArm, LForearm},
    {shoulder, Chest, RArm}, {elbow, RArm, RForearm},
    {hip, Hips, LThigh}, {knee, LThigh, LShin},
    {hip, Hips, RThigh}, {knee, RThigh, RShin},
};
static_assert(std::size(links) == BoneCount - 1);

J::TwoBodyConstraint *connect(J::BodyInterface &bodies, const WorkerBody &worker, const Joint &link) {
    const auto parent = worker.ids[link.parent], child = worker.ids[link.child];
    const auto upper = jq(worker.animation[link.parent].rot);
    const auto lower = jq(worker.animation[link.child].rot);
    const auto axis = lower * J::Vec3::sAxisY();
    const float end = worker.sizes[link.child].y * (link.child >= LArm ? .5f : -.5f);
    const auto anchor = jv(worker.animation[link.child].pos) + end * axis;
    if (!link.side) {
        J::HingeConstraintSettings settings;
        settings.mPoint1 = settings.mPoint2 = anchor;
        // The animation solves two segments with independent roll. Their common
        // normal preserves both rotations without a corrective impulse.
        const auto proximal = upper * J::Vec3::sAxisY();
        const auto normal = proximal.Cross(axis);
        const auto straight = upper * J::Vec3::sAxisX() * (link.child >= LShin ? -1.f : 1.f);
        settings.mHingeAxis1 = settings.mHingeAxis2 = normal.LengthSq() < 1.e-8f ? straight : normal.Normalized();
        settings.mNormalAxis1 = proximal;
        settings.mNormalAxis2 = axis;
        settings.mLimitsMin = 0;
        settings.mLimitsMax = link.bend * DEG2RAD;
        auto joint = static_cast<J::HingeConstraint *>(bodies.CreateConstraint(&settings, parent, child));
        joint->SetTargetAngle(link.rest * DEG2RAD);
        joint->SetMotorState(J::EMotorState::Position);
        return joint;
    }

    J::SwingTwistConstraintSettings settings;
    settings.mPosition1 = settings.mPosition2 = anchor;
    auto centre = upper * J::Quat::sRotation(J::Vec3::sAxisX(), link.centre * DEG2RAD);
    // Leave room for the raised hand without allowing an equal swing across the chest.
    if (link.child == LArm || link.child == RArm)
        centre = centre * J::Quat::sRotation(J::Vec3::sAxisZ(), (link.child == LArm ? -30 : 30) * DEG2RAD);
    settings.mTwistAxis1 = centre * J::Vec3::sAxisY();
    settings.mTwistAxis2 = axis;
    settings.mPlaneAxis1 = centre * J::Vec3::sAxisX();
    settings.mPlaneAxis2 = lower * J::Vec3::sAxisX();
    settings.mNormalHalfConeAngle = link.bend * DEG2RAD;
    settings.mPlaneHalfConeAngle = link.side * DEG2RAD;
    settings.mTwistMinAngle = -link.twist * DEG2RAD;
    settings.mTwistMaxAngle = link.twist * DEG2RAD;
    auto joint = static_cast<J::SwingTwistConstraint *>(bodies.CreateConstraint(&settings, parent, child));
    joint->SetTargetOrientationBS(J::Quat::sRotation(J::Vec3::sAxisX(), link.rest * DEG2RAD));
    joint->SetSwingMotorState(J::EMotorState::Position);
    joint->SetTwistMotorState(J::EMotorState::Position);
    return joint;
}

void resist(WorkerBody &worker,float dt) {
    // A hit can wake a single limb before Jolt activates the whole island.
    const auto *hips = worker.joints.front()->GetBody1();
    if (!hips->IsActive() && std::none_of(worker.joints.begin(), worker.joints.end(),
            [](const auto &joint) { return joint->GetBody2()->IsActive(); })) return;

    auto fastBody = [](const J::Body *body) {
        return body->GetLinearVelocity().LengthSq() > 7*7 || body->GetAngularVelocity().LengthSq() > 20*20;
    };
    // Let the joints take the load before pulling a raised arm or seated legs into repose.
    const float pull=.10f+.90f*worker.tension;
    worker.tension=std::min(1.f,worker.tension+dt*17.f);
    bool fast = fastBody(hips);
    for (size_t i = 0; i < worker.joints.size(); ++i) {
        const auto &link = links[i];
        auto joint = worker.joints[i].GetPtr();
        fast = fast || fastBody(joint->GetBody2());
        if (!link.side) {
            auto hinge = static_cast<J::HingeConstraint *>(joint);
            const float edge = 2*hinge->GetCurrentAngle()/(link.bend*DEG2RAD)-1;
            const auto upper=joint->GetBody1(), lower=joint->GetBody2();
            const auto axis=upper->GetRotation()*hinge->GetLocalSpaceHingeAxis1();
            const float speed=(lower->GetAngularVelocity()-upper->GetAngularVelocity()).Dot(axis);
            // Release the extra damping on the return stroke.
            const float braking=std::clamp(1+.11f*edge*speed,0.f,1.f);
            link.tune(hinge->GetMotorSettings(),pull,std::abs(edge)*braking);
        } else {
            auto ball = static_cast<J::SwingTwistConstraint *>(joint);
            J::Quat swing, twist;
            ball->GetRotationInConstraintSpace().GetSwingTwist(swing, twist);
            // Jolt clips the swing quaternion to an ellipse in half-angle space.
            const float y = swing.GetY() / std::sin(.5f * ball->GetPlaneHalfConeAngle());
            const float z = swing.GetZ() / std::sin(.5f * ball->GetNormalHalfConeAngle());
            const float roll = std::abs(twist.GetX()) / std::sin(.5f * ball->GetTwistMaxAngle());
            link.tune(ball->GetSwingMotorSettings(),pull,std::sqrt(y*y + z*z));
            link.tune(ball->GetTwistMotorSettings(),pull,roll,.5f);
        }
    }
    // Jolt takes the maximum across the island. Only fast impacts need
    // extra iterations to keep the anchors together.
    worker.joints.front()->SetNumPositionStepsOverride(fast ? 18 : 4);
    worker.joints.front()->SetNumVelocityStepsOverride(fast ? 16 : 0);
}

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

struct Physics::Impl final : J::BodyActivationListener {
    Layers layers;
    ImpactListener impacts;
    J::Ref<J::GroupFilterTable> selfFilter = new J::GroupFilterTable(1);
    J::TempAllocatorImpl scratch{16 * 1024 * 1024};
    J::JobSystemSingleThreaded jobs{maxJobs};
    vector<PropBody> props;
    vector<J::BodyID> walls;
    vector<int> mugs;
    J::PhysicsSystem world;
    vector<WorkerBody> workers;
    vector<int> ragdolls;
    struct Field {
        J::AABox bounds;
        float gravity;
        V magnet;
        float pull;
    };
    vector<Field> fields, previousFields;
    uint64_t falls = 0;
    HeldBody held;
    std::unique_ptr<J::CharacterVirtual> player;
    J::RefConst<J::Shape> requestedShape;
    float playerHeight = 0, playerRadius = 0, requestedHeight = 0, requestedRadius = 0;

    explicit Impl(const Level &level) {
        const auto count = capacity(level);
        world.Init(count, 1, count * 8, count * 4, layers, layers, layers);
        world.SetContactListener(&impacts);
        world.SetBodyActivationListener(this);
        world.SetGravity({0, -9.81f, 0});
        walls.resize(level.solids.size());
        for (size_t i=0;i<level.solids.size();++i) {
            const auto &solid=level.solids[i];
            if (boxSize(solid.size))
                walls[i]=create(solid.pose,box(solid.size,i+1),fixed,J::EMotionType::Static,0,0);
        }
        props.reserve(level.objects.size());
        for (const auto &entity : level.objects) add(entity);
        workers.resize(level.stations.size()+1);
        ragdolls.reserve(workers.size());
        impacts.seats.resize(level.stations.size());
        for (size_t i = 0; i < level.stations.size(); ++i) {
            const int chair = level.stations[i].chair;
            if (inRange(chair, props.size())) impacts.seats[i] = {chair, props[chair].rest.pos};
        }
        world.OptimizeBroadPhase();
    }

    // The single-threaded physics world owns this list. A free mug can pour before it hits anything.
    void OnBodyActivated(const J::BodyID &,J::uint64 tag) override {
        if (!isObject(tag)) return;
        const int index=tagIndex(tag);
        auto &prop=props[index];
        if (!prop.mug) return;
        prop.slot=mugs.size();
        mugs.push_back(index);
    }

    void OnBodyDeactivated(const J::BodyID &,J::uint64 tag) override {
        if (!isObject(tag)) return;
        const auto &prop=props[tagIndex(tag)];
        if (!prop.mug) return;
        mugs[prop.slot]=mugs.back();
        props[mugs.back()].slot=prop.slot;
        mugs.pop_back();
    }

    J::BodyID wall(int index) const { return inRange(index,walls.size()) ? walls[index] : J::BodyID{}; }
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
        prop.monitor=entity.use==Use::Command;
        prop.mug=entity.use==Use::Coffee && prop.mass>0;
        prop.cart=entity.use==Use::Cart && prop.mass>0;
        prop.chair=rollingChair(entity);
        // The default seat impact sound is metallic even for a fabric sofa.
        const auto finish = entity.use == Use::Seat && !prop.chair ? entity.material : entity.contactFinish();
        prop.magnetic = entity.model == springDuck || finish == Finish::Metal || finish == Finish::Gunmetal ||
            finish == Finish::Brushed || finish == Finish::Chrome || finish == Finish::Patina;
        if (!boxSize(entity.bounds.size)) return index;
        const bool dynamic = prop.mass > 0;
        const auto layer = entity.solid ? (dynamic ? moving : fixed) : pickOnly;
        const auto motion = dynamic ? J::EMotionType::Dynamic : J::EMotionType::Static;
        try {
            prop.id = create(entity.bounds.pose, propShape(entity, scratch), layer, motion, prop.mass, objectTag(index));
            if (entity.model == springDuck) bodies().SetRestitution(prop.id,.78f);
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

    J::AABox bodyBounds(J::BodyID id) const {
        const J::BodyLockRead lock(world.GetBodyLockInterfaceNoLock(),id);
        return lock.GetBody().GetWorldSpaceBounds();
    }

    template<class Visit>
    void visitMobile(const J::AABox &bounds, Visit visit) const {
        struct Layers final : J::BroadPhaseLayerFilter {
            bool ShouldCollide(J::BroadPhaseLayer layer) const override {
                return layer != J::BroadPhaseLayer(fixed);
            }
        } layers;
        struct Bodies final : J::CollideShapeBodyCollector {
            const Impl &scene;
            const J::AABox &bounds;
            Visit &visit;
            Bodies(const Impl &s, const J::AABox &b, Visit &v) : scene(s), bounds(b), visit(v) {}
            void AddHit(const J::BodyID &id) override {
                // The broad phase can retain the previous bounds until the next physics step.
                const J::BodyLockRead lock(scene.world.GetBodyLockInterfaceNoLock(),id);
                if (!lock.Succeeded() || !bounds.Overlaps(lock.GetBody().GetWorldSpaceBounds())) return;
                const auto tag = lock.GetBody().GetUserData();
                if (tag && (!isObject(tag) || scene.props[tagIndex(tag)].mass > 0)) visit(lock.GetBody());
            }
        } bodies(*this,bounds,visit);
        world.GetBroadPhaseQuery().CollideAABox(bounds,bodies,layers);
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

    void translate(J::BodyID id, V delta) {
        wakeNeighbours(id);
        bodies().InvalidateContactCache(id);
        bodies().SetPosition(id,bodies().GetPosition(id)+jv(delta),J::EActivation::Activate);
        if (held.id == id) held.goal += delta;
        wakeNeighbours(id);
    }

    void wakeField(const J::AABox &bounds) {
        visitMobile(bounds,[&](const J::Body &body) {
            // Reset the sleep timer even if the body has not gone to sleep yet.
            if (body.IsDynamic() && bounds.Contains(body.GetCenterOfMassPosition()))
                bodies().ActivateBody(body.GetID());
        });
    }

    void wakeOnGravityChange() {
        // Only a previous gravity field can leave bodies asleep in midair.
        for (const auto &before : previousFields) {
            if (before.gravity != 1 && std::ranges::none_of(fields,[&](const Field &after) {
                return after.bounds == before.bounds && after.gravity == before.gravity;
            })) wakeField(before.bounds);
        }
    }

    void applyField(const Field &field) {
        visitMobile(field.bounds,[&](const J::Body &body) {
            if (!body.IsDynamic() || !field.bounds.Contains(body.GetCenterOfMassPosition())) return;
            const auto tag = body.GetUserData();
            const int index = tagIndex(tag);
            // The final worker slot belongs to Grumbo. Only the other workers are robots.
            const bool magnetic = isObject(tag) ? props[index].magnetic : size_t(index) < workers.size()-1;
            const bool magnetized = magnetic && field.pull != 0;
            if (!magnetized && (!body.IsActive() || field.gravity == 1)) return;
            V acceleration = ov(world.GetGravity())*(field.gravity-1);
            if (magnetized) {
                const V offset = field.magnet-ov(body.GetCenterOfMassPosition());
                const V direction = Vector3Normalize(offset);
                if (field.pull > 0) {
                    // Brake before the pole. Bound both attraction and braking by the same acceleration.
                    const float distance = Vector3Length(offset);
                    const float speed = std::min(std::sqrt(distance*field.pull),distance*4);
                    const V change = direction*speed-ov(body.GetLinearVelocity());
                    acceleration += Vector3ClampValue(change*8,0,field.pull);
                } else {
                    acceleration += direction*field.pull;
                }
            }
            const float mass = 1.f/body.GetMotionProperties()->GetInverseMass();
            // Gravity correction must not reset the sleep timer every tick.
            bodies().AddForce(body.GetID(),jv(acceleration)*mass,
                              magnetized ? J::EActivation::Activate : J::EActivation::DontActivate);
        });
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
        for (size_t i = 0; i < worker.joints.size(); ++i)
            worker.joints[i] = connect(bodyInterface, worker, links[i]);
        for (auto id : worker.ids)
            bodies().SetMotionType(id, J::EMotionType::Dynamic, J::EActivation::Activate);
        for (auto &joint : worker.joints) world.AddConstraint(joint);
        worker.fallen = true;
        worker.tension = 0;
        ragdolls.push_back(index);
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
        const bool person=!isObject(bodies().GetUserData(held.id));
        // A forearm alone cannot supply enough force to lift the linked bodies. Support
        // part of their weight while retaining a soft tether at the actual grip point.
        const float mass=person ? std::max(held.mass,8.f) : held.mass;
        const float support=person ? 40.f/mass : 1.f;
        auto acceleration = (jv(held.goal) - point) * 105 - velocity * 18 - world.GetGravity()*support;
        const float length = acceleration.Length();
        if (length > 120) acceleration *= 120 / length;
        bodies().AddForce(held.id, acceleration * mass, point);
    }
};

Physics::Physics() {
    static JoltRuntime runtime;
    impl = std::make_unique<Impl>(Level{});
}

Physics::~Physics() = default;

void Physics::reset(const Level &level) { impl = std::make_unique<Impl>(level); }
int Physics::addObject(const Entity &entity) { return impl->add(entity); }
const vector<int> &Physics::activeMugs() const { return impl->mugs; }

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

V Physics::pointVelocity(int index,V point) const {
    if (!present(index) || !finite(point)) return {};
    const auto id=impl->props[index].id;
    return id.IsInvalid() ? V{} : ov(impl->bodies().GetPointVelocity(id,jv(point)));
}

void Physics::nearby(V centre, V halfExtent, vector<int> &objects, vector<int> &people) const {
    objects.clear();
    people.clear();
    if (!finite(centre) || !boxSize(halfExtent)) return;
    impl->visitMobile({jv(centre-halfExtent),jv(centre+halfExtent)},[&](const J::Body &body) {
        const auto tag = body.GetUserData();
        const int index = tagIndex(tag);
        if (isObject(tag)) objects.push_back(index);
        else if (tag == personTag(index,Hips)) people.push_back(index);
    });
}

void Physics::occupants(V centre, V halfExtent, vector<Occupant> &out) const {
    out.clear();
    if (!finite(centre) || !boxSize(halfExtent)) return;
    impl->visitMobile({jv(centre-halfExtent),jv(centre+halfExtent)},[&](const J::Body &body) {
        const auto tag = body.GetUserData();
        const int index = tagIndex(tag);
        if (isObject(tag)) {
            const auto &bounds = body.GetWorldSpaceBounds();
            out.push_back({HitKind::Object,index,ov(bounds.mMin),ov(bounds.mMax)});
            return;
        }
        // Even a single hand in the doorway requires clearance for the entire passenger.
        for (const auto &entry : out)
            if (entry.kind == HitKind::Person && entry.index == index) return;
        J::AABox bounds;
        for (auto id : impl->workers[index].ids) bounds.Encapsulate(impl->bodyBounds(id));
        out.push_back({HitKind::Person,index,ov(bounds.mMin),ov(bounds.mMax)});
    });
}

bool Physics::onCart(int employee) const {
    if (!fallen(employee)) return false;
    const auto &ids = impl->workers[employee].ids;
    J::AABox torso = impl->bodyBounds(ids[Hips]);
    torso.Encapsulate(impl->bodyBounds(ids[Chest]));
    torso.ExpandBy(J::Vec3::sReplicate(.04f));
    bool supported = false;
    impl->visitMobile(torso,[&](const J::Body &body) {
        const auto tag = body.GetUserData();
        if (supported || !isObject(tag) || !impl->props[tagIndex(tag)].cart) return;
        if (!cart::upright({{},oq(body.GetRotation())})) return;
        const auto local = body.GetWorldTransform().InversedRotationTranslation();
        // A dangling hand or a worker beside the wheels does not make a passenger.
        for (Bone bone : {Hips,Chest}) {
            const J::BodyLockRead lock(impl->world.GetBodyLockInterfaceNoLock(),ids[bone]);
            const auto &part = lock.GetBody();
            const auto bounds = part.GetShape()->GetWorldSpaceBounds(
                local * part.GetCenterOfMassTransform(),J::Vec3::sReplicate(1));
            const V centre = ov(bounds.GetCenter());
            if (std::abs(centre.x) < cart::rail && std::abs(centre.z) < cart::size.z*.5f &&
                std::abs(bounds.mMin.GetY()-cart::deck) < .04f) {
                supported = true;
                return;
            }
        }
    });
    return supported;
}

void Physics::translateObject(int index, V delta) {
    if (!present(index) || !finite(delta)) return;
    const auto &prop = impl->props[index];
    if (prop.mass > 0 && !prop.id.IsInvalid()) impl->translate(prop.id,delta);
}

void Physics::transfer(int index,Pose target,Q turn) {
    if (!present(index) || !valid(target) || !valid({{},turn})) return;
    const auto &prop=impl->props[index];
    const auto id=prop.id;
    if (prop.mass<=0 || id.IsInvalid() || id==impl->held.id) return;
    auto &bodies=impl->bodies();
    impl->wakeNeighbours(id);
    J::Vec3 linear,angular;
    bodies.GetLinearAndAngularVelocity(id,linear,angular);
    bodies.InvalidateContactCache(id);
    const auto rotation=jq(turn);
    bodies.SetPositionRotationAndVelocity(id,jv(target.pos),jq(target.rot),rotation*linear,rotation*angular);
    bodies.ActivateBody(id);
    impl->wakeNeighbours(id);
}

void Physics::translatePerson(int index, V delta) {
    if (!fallen(index) || !finite(delta)) return;
    // Joint anchors are local. Move every body before the next constraint solve.
    for (auto id : impl->workers[index].ids) impl->translate(id,delta);
}

void Physics::field(V centre, V halfExtent, float gravity, V magnet, float pull) {
    if (!finite(centre) || !boxSize(halfExtent) || !finite(magnet) ||
        !std::isfinite(gravity) || gravity < 0 || !std::isfinite(pull)) return;
    if (gravity != 1 || pull != 0)
        impl->fields.push_back({{jv(centre-halfExtent),jv(centre+halfExtent)},gravity,magnet,pull});
}

void Physics::driveChair(int index, V velocity, float yaw, float dt) {
    if (!present(index) || !finite(velocity) || !std::isfinite(yaw) || !std::isfinite(dt) || dt <= 0) return;
    const auto &prop = impl->props[index];
    if (!prop.chair || prop.id.IsInvalid() || prop.id == impl->held.id) return;
    const Pose pose = object(index);
    const V vertical = rotate(pose.rot,up);
    if (vertical.y < .5f) return;
    dt = std::min(dt,4*collisionStep);
    impl->impacts.drivers.push_back(prop.id);
    auto &bodies = impl->bodies();
    J::Vec3 linear, angular;
    bodies.GetLinearAndAngularVelocity(prop.id,linear,angular);
    // Limit the change of direction as well as acceleration so fast turns carry momentum.
    velocity.y = 0;
    const V target = Vector3ClampValue(velocity,0,6.5f);
    V current = ov(linear);
    current.y = 0;
    const float acceleration = Vector3LengthSqr(target) < .01f ? 10.f : 8.f;
    const V change = Vector3ClampValue(target-current,0,acceleration*dt);
    const V next = Vector3ClampValue(current+change,0,6.5f);

    const V nose = rotate(pose.rot,front);
    const float error = std::remainder(yaw-std::atan2(-nose.x,-nose.z),2*PI);
    const float turn = std::clamp(error*9.f,-4.f,4.f);
    // A damped restoring torque lets the chair lean under an impact.
    V balance = Vector3CrossProduct(vertical,up)*16.f-ov(angular);
    balance.y = 0;
    V spin = Vector3ClampValue(balance,0,55.f*dt);
    spin.y = std::clamp(turn-angular.GetY(),-22.f*dt,22.f*dt);
    bodies.AddLinearAndAngularVelocity(prop.id,jv(next-current),jv(spin));
}

void Physics::driveCart(int index, V velocity, float yaw, float dt) {
    if (!present(index) || !finite(velocity) || !std::isfinite(yaw) || !std::isfinite(dt) || dt <= 0) return;
    const auto &prop = impl->props[index];
    if (!prop.cart || prop.id.IsInvalid() || prop.id == impl->held.id) return;
    const Pose pose = object(index);
    if (!cart::upright(pose)) return;
    dt = std::min(dt,4*collisionStep);
    auto &bodies = impl->bodies();
    J::Vec3 linear, angular;
    bodies.GetLinearAndAngularVelocity(prop.id,linear,angular);
    // Limit the push at the centre of mass. Contacts transfer it to the load.
    V delta = velocity-ov(linear);
    delta.y = 0;
    delta = Vector3ClampValue(delta,0,4.f*dt);
    bodies.AddImpulse(prop.id,jv(delta)*prop.mass);

    const float error = std::remainder(yaw-cart::yaw(pose),2*PI);
    const float target = std::clamp(5.f*error,-1.6f,1.6f);
    const float change = std::clamp(target-angular.GetY(),-5.f*dt,5.f*dt);
    const float inverse = bodies.GetInverseInertia(prop.id).GetAxisY().GetY();
    bodies.AddAngularImpulse(prop.id,{0,change/inverse,0});
}

bool Physics::occupied(V centre,V halfExtent) const {
    const J::AABox bounds(jv(centre-halfExtent),jv(centre+halfExtent));
    struct Sensor final : J::CollideShapeBodyCollector {
        const Impl &scene;
        const J::AABox &bounds;
        bool blocked=false;
        Sensor(const Impl &s,const J::AABox &b):scene(s),bounds(b) {}
        void AddHit(const J::BodyID &id) override {
            const J::BodyLockRead body(scene.world.GetBodyLockInterfaceNoLock(),id);
            if (body.Succeeded() && bounds.Overlaps(body.GetBody().GetWorldSpaceBounds())) {
                blocked=true;
                ForceEarlyOut();
            }
        }
    } sensor(*impl,bounds);
    impl->world.GetBroadPhaseQuery().CollideAABox(bounds,sensor,
        J::SpecifiedBroadPhaseLayerFilter(J::BroadPhaseLayer(moving)));
    return sensor.blocked;
}

bool Physics::fixedOccupied(V centre,V halfExtent,Q rotation,int skipWall) const {
    if (!valid({centre,rotation}) || !boxSize(halfExtent)) return true;
    const J::BoxShape box(jv(halfExtent),0);
    const auto at = jv(centre);
    J::AnyHitCollisionCollector<J::CollideShapeCollector> overlap;
    const J::SpecifiedBroadPhaseLayerFilter architecture{J::BroadPhaseLayer(fixed)};
    const J::IgnoreSingleBodyFilter filter(impl->wall(skipWall));
    impl->world.GetNarrowPhaseQuery().CollideShape(&box,J::Vec3::sReplicate(1),
        J::RMat44::sRotationTranslation(jq(rotation),at),{},at,overlap,architecture,{},filter);
    return overlap.HadHit();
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

bool Physics::slideChair(int chair, int employee, Pose pose) {
    if (!canRestoreChair(chair,employee,pose)) return false;
    impl->impacts.seats[employee].home = pose.pos;
    moveObject(chair,pose);
    return true;
}

bool Physics::canRestoreChair(int chair, int employee, Pose home) const {
    const auto &seats = impl->impacts.seats;
    if (!inRange(employee, seats.size()) || seats[employee].chair != chair) return false;
    return clearChair(chair,home,employee);
}

bool Physics::clearChair(int chair, Pose home, int employee) const {
    if (!valid(home) || !present(chair) || (employee<0 && !impl->props[chair].chair)) return false;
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
            // Limbs can rest on the armrests. Keep the backrest clear of the upper body.
            return employee<0 || !tag || isObject(tag) || tagIndex(tag) != employee ||
                   tag == personTag(employee,Chest) || tag == personTag(employee,Head);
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
    impl->wakeOnGravityChange();
    for (int i = 0; i < steps; ++i) {
        impl->impacts.advance(dt / steps);
        for (const auto &field : impl->fields) impl->applyField(field);
        impl->pull();
        for (int index : impl->ragdolls) resist(impl->workers[index],dt/steps);
        const auto error = impl->world.Update(dt / steps, 1, &impl->scratch, &impl->jobs);
        if (error != J::EPhysicsUpdateError::None)
            throw std::runtime_error("Office physics collision capacity exhausted");
    }
    impl->fields.swap(impl->previousFields);
    impl->fields.clear();
    impl->impacts.drivers.clear();
}

vector<Contact> Physics::contacts() { return impl->impacts.drain(); }

Hit Physics::pick(Ray ray, float reach, int skipObject) const {
    if (!finite(ray.position) || !finite(ray.direction) || !std::isfinite(reach) || reach <= 0) return {};
    const auto direction = jv(ray.direction);
    if (direction.IsNearZero()) return {};
    const J::RRayCast cast(jv(ray.position), direction.Normalized() * reach);
    J::RayCastResult result;
    const J::IgnoreSingleBodyFilter filter(present(skipObject) ? impl->props[skipObject].id : J::BodyID{});
    if (!impl->world.GetNarrowPhaseQuery().CastRay(cast,result,{},{},filter)) return {};
    const J::BodyLockRead lock(impl->world.GetBodyLockInterface(), result.mBodyID);
    if (!lock.Succeeded()) return {};
    const auto &body = lock.GetBody();
    const auto point = cast.GetPointOnRay(result.mFraction);
    const auto tag = body.GetUserData();
    auto kind = tag == 0 ? HitKind::Wall : isObject(tag) ? HitKind::Object : HitKind::Person;
    if (kind==HitKind::Object && impl->props[tagIndex(tag)].monitor) {
        // The entire moving case blocks rays. Only the exposed pixels select a feed.
        const auto &pose=impl->props[tagIndex(tag)].rest;
        const V local=pose.local(ov(point));
        if (local.z<caseDepth*.5f-.0002f || std::abs(local.x)>monitorSize.x*.5f ||
            std::abs(local.y)>monitorSize.y*.5f || Vector3DotProduct(rotate(pose.rot,front),ray.direction)<=0)
            kind=HitKind::Wall;
    }
    const auto bone = kind == HitKind::Person ? Bone((tag & 255) - 1) : Chest;
    return {kind, tagIndex(tag), bone, ov(point), ov(body.GetWorldSpaceSurfaceNormal(result.mSubShapeID2, point)),
            result.mFraction * reach,tag ? -1 : int(body.GetShape()->GetUserData())-1};
}

int Physics::wall(Ray ray,float reach) const {
    if (!finite(ray.position) || !finite(ray.direction) || !std::isfinite(reach) || reach<=0) return -1;
    const auto direction=jv(ray.direction);
    if (direction.IsNearZero()) return -1;
    struct Structure final : J::BodyFilter {
        bool ShouldCollideLocked(const J::Body &body) const override { return !body.GetUserData(); }
    } walls;
    J::RayCastResult result;
    const J::SpecifiedBroadPhaseLayerFilter architecture{J::BroadPhaseLayer(fixed)};
    const J::RRayCast cast(jv(ray.position),direction.Normalized()*reach);
    if (!impl->world.GetNarrowPhaseQuery().CastRay(cast,result,architecture,{},walls)) return -1;
    const J::BodyLockRead lock(impl->world.GetBodyLockInterface(),result.mBodyID);
    return lock.Succeeded() ? int(lock.GetBody().GetShape()->GetUserData())-1 : -1;
}

bool Physics::passage(int walker, V from, V to, float height, float radius, int chair) const {
    if (!finite(from) || !finite(to) || !std::isfinite(height) || !std::isfinite(radius)
        || radius <= 0 || height <= 2 * radius) return false;
    struct Others final : J::BodyFilter {
        int walker, chair;
        Others(int index, int seat): walker(index), chair(seat) {}
        bool ShouldCollideLocked(const J::Body &body) const override {
            const auto tag=body.GetUserData();
            return !tag || tagIndex(tag)!=(isObject(tag) ? chair : walker);
        }
    } others(walker,chair);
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

std::optional<V> Physics::ground(V feet) const {
    if (!finite(feet)) return {};
    const J::SpecifiedBroadPhaseLayerFilter architecture{J::BroadPhaseLayer(fixed)};
    const J::RRayCast ray(jv(feet + up * 0.25f), {0, -0.5f, 0});
    J::RayCastResult hit;
    if (!impl->world.GetNarrowPhaseQuery().CastRay(ray, hit, architecture) || hit.mFraction <= 0
        || impl->bodies().GetUserData(hit.mBodyID) != 0) return {};
    return ov(ray.GetPointOnRay(hit.mFraction));
}

std::optional<V> Physics::standing(V feet, float height, float radius) const {
    if (!std::isfinite(height) || !std::isfinite(radius) || radius <= 0 || height <= 2 * radius) return {};
    const auto floor = ground(feet);
    if (!floor) return {};
    const auto &query = impl->world.GetNarrowPhaseQuery();

    // Match CharacterVirtual's padding. Leave a millimetre above the supporting slab.
    const J::CapsuleShape shape(height * 0.5f - radius, radius + playerPadding);
    const auto centre = jv(*floor + up * (height * 0.5f + playerPadding + 0.001f));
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
        if (!blocked.HadHit() && ground(*floor + step)) return floor;
    }
    return {};
}

V Physics::move(V feet, V displacement, float height, float radius, bool &grounded,int skipWall) const {
    if (!finite(feet) || !finite(displacement) || !std::isfinite(height) || !std::isfinite(radius)
        || height <= 0 || radius <= 0) {
        grounded = false;
        return feet;
    }
    auto &state = *impl;
    radius = std::min(radius, height * 0.5f);
    const PlayerLayers layers;
    const J::IgnoreSingleBodyFilter support(state.wall(skipWall));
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
        if (player.SetShape(state.requestedShape, 0.025f, {}, layers, support, {}, state.scratch)) {
            state.playerHeight = height;
            state.playerRadius = radius;
            player.SetSupportingVolume(J::Plane(J::Vec3::sAxisY(), -radius));
        }
    }

    player.RefreshContacts({}, layers, support, {}, state.scratch);
    J::CharacterVirtual::ExtendedUpdateSettings settings;
    settings.mWalkStairsStepUp = {0, 0.24f, 0};
    settings.mStickToFloorStepDown = {0, grounded && displacement.y <= 0 ? -0.15f : 0, 0};
    // Displacement already includes the caller's gravity and jump integration.
    player.ExtendedUpdate(collisionStep, state.world.GetGravity(), settings, {}, layers, support, {}, state.scratch);
    grounded = player.GetGroundState() == J::CharacterBase::EGroundState::OnGround;
    return ov(player.GetPosition());
}

void Physics::staff(int index, const Skeleton &pose, const std::array<V, BoneCount> &sizes) {
    if (!inRange(index, impl->workers.size())) return;
    for (int i = 0; i < BoneCount; ++i) {
        if (!valid(pose[i]) || !boxSize(sizes[i])) return;
    }
    auto &worker = impl->workers[index];
    if (worker.fallen) return;
    worker.animation = pose;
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

bool Physics::recover(int index) {
    if (!fallen(index)) return false;
    auto &worker = impl->workers[index];
    if (holding() && std::ranges::find(worker.ids,impl->held.id)!=worker.ids.end()) return false;
    // Keep every solved transform. The first animation sample starts here, even after a throw.
    worker.animation = pose(index);
    for (auto &joint : worker.joints) {
        impl->world.RemoveConstraint(joint);
        joint = nullptr;
    }
    auto &bodies = impl->bodies();
    for (auto id : worker.ids) {
        bodies.DeactivateBody(id);
        bodies.SetMotionType(id, J::EMotionType::Kinematic, J::EActivation::DontActivate);
        bodies.SetLinearAndAngularVelocity(id, J::Vec3::sZero(), J::Vec3::sZero());
        bodies.InvalidateContactCache(id);
    }
    worker.fallen = false;
    std::erase(impl->ragdolls, index);
    return true;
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
