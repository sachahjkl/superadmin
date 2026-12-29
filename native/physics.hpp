#pragma once
#include "scene.hpp"
#include <optional>

namespace office {

enum class HitKind { Miss, Wall, Object, Person };
struct Hit {
    HitKind kind = HitKind::Miss;
    int index = -1;
    Bone bone = Chest;
    V point{}, normal{};
    float distance = 0;
    // The solid index ties a temporary opening to one structural box, never to a movable object.
    int solid = -1;
};
struct Contact {
    V point;
    float speed;
    int object;
    int other = -1;
    int employee = -1;
    V normal{};
    // A stronger contact in the same impact can cross a new gameplay threshold.
    float previousSpeed = 0;
};

// Indices remain those of the source level, even when a pane breaks or a prop is removed.
class Physics {
public:
    Physics();
    ~Physics();
    Physics(const Physics &) = delete;
    Physics &operator=(const Physics &) = delete;
    void reset(const Level &level);
    int addObject(const Entity &entity);
    void removeObject(int index);
    bool present(int index) const;
    Pose object(int index) const;
    V pointVelocity(int index,V point) const;
    const vector<int> &activeMugs() const;
    void nearby(V centre, V halfExtent, vector<int> &objects, vector<int> &people) const;
    void moveObject(int index, Pose pose);
    void translateObject(int index, V delta);
    void transfer(int index,Pose target,Q turn);
    void translatePerson(int index, V delta);
    void field(V centre, V halfExtent, float gravity, V magnet, float pull);
    void driveChair(int index, V velocity, float yaw, float dt);
    void driveCart(int index, V velocity, float yaw, float dt);
    bool onCart(int employee) const;
    struct Occupant {
        HitKind kind;
        int index;
        V low, high;
    };
    void occupants(V centre, V halfExtent, vector<Occupant> &out) const;
    bool occupied(V centre,V halfExtent) const;
    bool fixedOccupied(V centre,V halfExtent,Q rotation=identity,int skipWall=-1) const;
    bool canRestoreChair(int chair, int employee, Pose home) const;
    bool clearChair(int chair, Pose home, int employee = -1) const;
    bool slideChair(int chair, int employee, Pose pose);
    void step(float dt);
    vector<Contact> contacts();
    Hit pick(Ray ray, float reach, int skipObject=-1) const;
    int wall(Ray ray,float reach) const;
    bool passage(int walker, V from, V to, float height, float radius, int chair = -1) const;
    std::optional<V> ground(V feet) const;
    std::optional<V> standing(V feet, float height, float radius) const;
    V move(V feet, V displacement, float height, float radius, bool &grounded,int skipWall=-1) const;
    void staff(int index, const Skeleton &pose, const std::array<V,BoneCount> &sizes);
    bool fallen(int index) const;
    uint64_t fallCount() const;
    void topple(int index, Bone hit, V impulse);
    Skeleton pose(int index) const;
    bool recover(int index);
    void push(const Hit &hit, V impulse);
    bool grab(const Hit &hit);
    void drag(V goal);
    void turnLoad(Q change);
    void release(V impulse);
    bool holding() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace office
