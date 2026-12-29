#pragma once
#include "physics.hpp"
#include "balance.hpp"
#include "detour.hpp"
#include "keyboard.hpp"
#include "avatar.hpp"
#include "menu.hpp"
#include "hands.hpp"
#include "lighting.hpp"
#include "grumbo.hpp"
#include "research.hpp"
#include "skinning.hpp"
#include "robot.hpp"
#include "visibility.hpp"
#include <optional>
#include <unordered_set>

namespace office {

struct Change {
    string key, prop, target;
    Pose pose;
    bool removed = false, switched = false;
};
struct SavedFloor {
    string key;
    vector<Change> changes;
    int incidents = 0;
    bool lights = true;
};

struct Safety {
    static constexpr int64_t day = 86400;
    string building;
    int64_t since = 0;
    int days(int64_t now) const {
        return since > 0 && now > since ? int(std::min<int64_t>((now - since) / day, 999999999)) : 0;
    }
    void incident(int64_t now) { since = now; }
};

// Only the building worker uses this class. The store contains no messages or credentials.
class Store {
public:
    explicit Store(bool ephemeral = false);
    ~Store();
    Settings settings() const;
    void saveSettings(const Settings &settings);
    SavedFloor read(const string &key) const;
    void save(const SavedFloor &floor);
    void saveAll(const std::unordered_map<string,SavedFloor> &floors);
    Safety safety(const string &building, int64_t now, bool training) const;
    void saveSafety(const Safety &record);
    string lastError() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

struct PropState {
    string prop, target;
    bool switched = false, changed = false;
    Pose home;
    float time = 0;
    float fill = .042f;
};
inline const Person *shortcutDestination(const Snapshot &state,const string &id) {
    const auto *p=state.find(id);
    return state.online && p && !p->archived && p->slot>=0 && !p->root.empty() ? p : nullptr;
}

enum class WalkPhase { Desk, Leave, Aisle, Pause, Back, Sit };
struct Recovery {
    Skeleton fallen;
    float progress = 0;
};

struct Employee {
    std::array<V,BoneCount> sizes;
    Skeleton bones;
    std::unique_ptr<Balance> balance;
    RobotDamage damage;
    std::optional<Recovery> recovery;
    std::optional<Detour> detour;
    float stand = 0, flinch = 0, down = 0;
    float chairOffset = 0, gesture = 1;
    std::array<Q,6> previousGesture{};
    float turn = 0, walk = 0, look = 0, signal = 0, timer = 0;
    WalkPhase route = WalkPhase::Desk;
    float breakIn = -1, side = 0, pause = 0, greeting = 0, stride = 0;
    bool greeted = false;
    V offset{}, goal{};
    float probe = 0, lookUp = 0;
    int64_t epoch = 0;
    Duty last = Duty::Standby;
    bool initialized = false;
    bool chairHome = true, seesPlayer = false, wasFallen = false, resting = false;
    bool repairChair = false;
    bool observed = false, connected = false, wasRunning = false, delegated = false;

    bool typing() const {
        return initialized && connected && last==Duty::Working && !wasFallen && !recovery && !balance &&
               stand==0 && gesture==1 && flinch==0;
    }

    std::optional<V> keyPress(Bone hand, const Pose &previous, float seatY) const {
        if (!typing()) return {};
        // Roll determines which pad lands first. Sample the 78% sections in staff_hand.hpp.
        const V size = sizes[hand];
        const float width = (hand==LForearm ? -size.x : size.x)/.083f;
        const float wrist = -size.y*.5f;
        auto pad = [&](const Pose &pose) {
            const V little = pose.point({width*.02337f,wrist-.06652f,-.006356f});
            const V edge = pose.point({width*.02690808f,wrist-.06652f,-.00765632f});
            const V ring = pose.point({width*.00792f,wrist-.07676f,-.005668f});
            const V lowest = little.y < edge.y ? little : edge;
            return ring.y < lowest.y ? ring : lowest;
        };
        const float top = seatY+keyTop;
        const V point = pad(bones[hand]);
        if (point.y <= top && pad(previous).y > top) return point;
        return {};
    }
};
struct Block {
    V centre;
    float radius;
    Geometry mesh;
};
struct DeskGroup {
    size_t first, end;
    V low, high;
    float sleep = 0, elapsed = 0;
    bool near(V eye, float range) const {
        return eye.x >= low.x-range && eye.x <= high.x+range &&
               eye.z >= low.z-range && eye.z <= high.z+range;
    }
};
struct Floor {
    Level level;
    uint64_t signature = 0;
    vector<PropState> objects;
    vector<int> movable, activeObjects, shortcuts;
    Visibility visibility;
    vector<Employee> staff;
    vector<DeskGroup> deskGroups;
    std::unordered_map<string,size_t> stationIndex;
    const Station *station(const string &id) const {
        const auto found=stationIndex.find(id);
        return found==stationIndex.end() ? nullptr : &level.stations[found->second];
    }
    uint64_t staffRevision = 0, staffFalls = 0;
    bool chairRestored = false;
    int64_t staffEpoch = 0;
    bool staffOnline = false;
    void indexDesks();
    Grumbo grumbo;
    int pushing = -1, incoming = -1, raceChair = -1;
    research::Bench bench;
    vector<string> guests;
    void resumeVisit(Floor &previous);
    std::shared_ptr<Safety> safety;
    int incidents = 0;
    bool lights = true;
    Physics physics;
    void track(int index);
    SavedFloor save() const;
};
struct Prepared {
    std::unique_ptr<Floor> floor;
    uint64_t ticket = 0;
    uint64_t revision = 0;
    vector<Block> fixed;
    vector<Geometry> objects;
    vector<SkinMesh> staff;
    Lighting lighting;
};

struct Equipment {
    std::array<Geometry,int(Tool::Count)> tools;
    std::array<Geometry,avatar::Count> avatar;
    std::array<Geometry,2> paddles;
    Geometry approved, liquid;
    std::array<Geometry,2> slides;
    std::array<Geometry,2> staffProps;
    SkinMesh grumbo;
    std::array<Geometry,4> burdens;
    std::array<V,BoneCount> grumboSizes;
    std::unordered_map<string,Geometry> props;
    Geometry door, fold, lever, pendulum, arm, column;
    std::array<Geometry,2> stands;
};

struct Typeface {
    Font font{};
    ::Image atlas{};
    ~Typeface();
};

inline constexpr std::array pictureFiles{
    "badges.png","copies.png","coffee.png","meeting.png","rug.png","founder.jpg","landscape.png","portrait.png",
    "courtyard.png","curves.png","hilbert.png","syntax.png","dijkstra.png"
};
static_assert(pictureFiles.size()==9+posterCount);

struct Artwork {
    std::array<Typeface,3> fonts;
    Image froment, neon, icon, panorama, actions, models;
    std::array<Image,pictureFiles.size()> pictures;
};

struct Resources {
    std::array<Image,2> surfaces;
    std::array<Image,handFiles.size()> hands;
    std::unordered_map<string,Entity> catalog;
    Settings settings;
    Equipment equipment;
};

struct Delivery {
    vector<Change> cargo;
    vector<string> guests;
};

struct Job {
    std::shared_ptr<const Snapshot> state;
    string target;
    bool force = false;
    uint64_t signature = 0;
    uint64_t ticket = 0;
    Delivery delivery{};
};

struct Capture {
    string path;
    int w, h;
    vector<unsigned char> rgba;
};

struct WallTime {
    int seconds = 0;
    short weekday = 0, day = 1;
};
WallTime localClock();

class Builder {
public:
    explicit Builder(bool ephemeral);
    ~Builder();
    WallTime wallTime() const;
    int64_t unixSeconds() const;
    void incident(Floor &floor);
    std::unique_ptr<Artwork> artwork();
    std::unique_ptr<Resources> resources();
    void prepare(Job job);
    std::unique_ptr<Prepared> ready();
    void save(SavedFloor floor, std::optional<SavedFloor> landing = {});
    void save(Settings settings);
    void capture(Capture image);
    void discard(std::unique_ptr<Floor> floor);
    string error();
    bool flushed() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

Entity shortcut(Pose pose, const string &key, const string &id);
} // namespace office
