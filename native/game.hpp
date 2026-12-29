#pragma once
#include "renderer.hpp"
#include "player.hpp"
#include "audio.hpp"
#include "benchmark.hpp"
#include "gamepad.hpp"
#include "wheel.hpp"
#include "touch.hpp"
#include "menus/core.hpp"
#include "chase.hpp"
#include "coffee.hpp"
#include "sandbox.hpp"
#include "hit_marker.hpp"
#include "freight.hpp"
#include "race.hpp"
#include "portals.hpp"
#ifdef SA_PORTABLE_LINUX
#include "update_view_linux.hpp"
#endif
#include <deque>

namespace office {
namespace device { struct Mouse; }

struct ReturnPoint {
    string session, key;
    Pose eye;
    bool flying = false;
};

enum class Arrival { Place, Teleport };

struct Travel {
    Arrival arrival=Arrival::Place;
    double teleportStart=-1;
    std::optional<ReturnPoint> returning;
    string destination, awaitingVisit;
    bool arriving=false, preparing=false, pendingLayout=false;
    uint64_t ticket=0;

    void cancelTravel() {
        ++ticket;
        arrival=Arrival::Place;
        teleportStart=-1;
        destination.clear();
        awaitingVisit.clear();
        returning.reset();
        arriving=preparing=pendingLayout=false;
    }

    bool changeConnection(const Snapshot &before,const Snapshot &after) {
        if (before.epoch==after.epoch && before.serverKey==after.serverKey && before.online==after.online)
            return false;
        cancelTravel();
        return true;
    }
};

struct Lock {
    string id;
    int64_t epoch = 0, run = 0;
    bool interrupted = false;
    void track(Tool tool,const Snapshot &snapshot,const Person *person) {
        if (tool==Tool::Pistol && id.empty() && snapshot.online && person && person->running && !person->archived)
            *this={person->id,snapshot.epoch,person->run};
    }
    bool matches(const Snapshot &snapshot,const Person &p) const {
        return !interrupted && snapshot.online && snapshot.epoch==epoch && p.run==run && p.id==id && !p.archived;
    }
};

enum class Moment {
    Rest, Welcome, Watch, Aim, Recoil, Jab, Overhand, Slap, Raise, Sip, Lower, Spill,
    Profile, Turn, Carry, Laugh, Bending, Reach, Touch, Chair, Chase, CommandPage,
    Stamp, Damage, Repair, Shock, HipFire, OutsideFire, Spall, LcdOff, LcdColour, LcdMotion, LcdSettings, LcdTouch,
    TeleportFirst, TeleportThird, Cabin, Ride, ExpressClosed, ExpressOpening, ExpressOpen,
    Lean, PushOff, Present, Pump, Charging, Wave, Mixer, MixerTouch,
    Peripherals, Typing, Pour, BodyHit, HeadHit, Brace, Plant, Stand,
    PushCart, PushTouch, PushChase, Delivery, Loaded, Cargo, Ready, Guard, Catch,
    Laboratory, Print, Printed, PortalGuide, PortalFirst, PortalLink, PortalTouch, PortalArrival,
    Race, RaceTouch, Launch, TouchMenu, Compare, PadHud, PadDesk, PadPortal,
    WheelTools, WheelWarning, WheelProps, WheelMore, WheelShortcuts, WheelMouse
};
struct Shot {
    string name;
    Pose eye;
    float fov;
    Tool tool;
    bool hands = true;
    bool overlay = false;
    Page menu = Page::Closed;
    string id;
    Moment moment=Moment::Rest;
    Settings::Preset preset=Settings::Preset::High;
    bool occlusion=true;
};
vector<Shot> tour(const Level &level,bool panorama);

class Game : private Travel {
public:
    Game(Runtime &service,const Options &options);
    ~Game();
#if defined(__EMSCRIPTEN__)
    int browserFrame(bool controls);
    int frameRate() const { return prefs.frameLimit; }
#else
    int loop();
#endif

private:
    Options options;
    Runtime *service;
    std::unique_ptr<Runtime> practice;
    std::shared_ptr<const Snapshot> state;
    Builder builder;
    Audio audio;
#ifdef SA_PORTABLE_LINUX
    UpdateNotice updateNotice;
#endif
    Effects effects;
    Menu menu;
    Settings prefs;
    Gamepad gamepads;
    PadFrame pad;
    Wheel wheel;
    bool padHints=false, centreLook=false;
    TouchControls touch;
    menus::Touch trainingTap;
    menus::Touch deskTap;
    DeskPad deskPad;
    int selectedMount=-1, selectedAssignment=-1;
    bool arranging=false, deskMoving=false, readingMonitor=false;
    double seatRepeat=0;
    TouchFrame fingers;
    Player player;
    Chase chase;
    SandboxShot pressureWave;
    Toys toys;
    double nextSpray=0;
    HitMarker hitMarker;
    Coffee cup;
    std::unique_ptr<Signs> signs;
    std::unique_ptr<Renderer> renderer;
    std::unique_ptr<Floor> floor;
    lift::Car car;
    lift::Freight freight;
    race::Lap lap;
    research::Portals portals;
    bool portalMode=false;
    const vector<string> printModels=printNames();
    std::unique_ptr<Floor> landing;
    string liftSession;
    std::unordered_map<string,Entity> catalog;
    std::deque<std::unique_ptr<Floor>> cache;
    std::deque<ReturnPoint> history;
    std::deque<Toast> notifications;
    string focus, loadedNote, doorTarget, lastRequest, inspected;
    struct Passage {
        int index=-1, slot=-1;
        string id, project, root, request;
        float distance=0;
        int desk=-1;
        double deadline=0;
        bool matches(const Person *p) const {
            return p && p->id==id && p->projectID==project && p->root==root && p->slot==slot &&
                   (desk<0 || p->desk==desk);
        }
    } passage;
    uint64_t passageSerial=0;
    string buildingKey;
    bool quit=false, captured=false, blockClick=true, changed=false, aligning=false, seated=false;
    bool fullscreen=false, opened=false, flightBeforeSeat=false;
    bool usingTouch=false;
    bool thirdPerson=false, approved=false;
    int repairTarget=-1;
    float repairTime=0;
    Photo strikePhoto=Photo::Fist;
    unsigned combo=0;
    bool startAtDesk=false, lastOnline=false;
    bool backPressed=false;
    int targetFps=Settings::defaultFrameLimit;
    int result=0, frames=0, propSerial=0, slotHeld=-1, seatIndex=-1;
    uint64_t revision=0;
    double time=0, clock=0, nextSave=0, nextLayout=0, nextInspect=0, lastTravel=0;
    double nextContact=0, nextStamp=0;
    float accumulator=0, equipTime=0, attack=0, muzzle=0, zoom=0, alarm=0, recoil=0;
    float mouseX=0,mouseY=0, reach=0, cooldown=0, coffee=0;
    float swing=0, wrist=0;
    Pose standUp;
    V heldPoint{};
    Hit hit,held;
    Tool tool=Tool::Hands;
    Lock aim;
    Frame frame;
    vector<Shot> shots;
    size_t shotIndex=0;
    size_t pendingCount=0;
    int scenarioStep=0;
    string scenarioID;
    Pose scenarioOrigin;
    double scenarioDeadline=0;
    std::optional<Benchmark> benchmark;

    bool runFrame(bool controls);
    void finish();
    void notify(string text,bool error=false);
    void observe();
    void requestFloor(string target,bool force,Arrival mode=Arrival::Place);
    void receive(std::unique_ptr<Prepared> built);
    void retire(std::unique_ptr<Floor> old);
    void activate(std::unique_ptr<Floor> next,bool keepPose=false);
    void save();
    void discard();
    void arrive();
    void go(const string &id,bool remember=true);
    void visit(const string &id,const string &request={});
    void closePassage();
    void landmark(int index,Arrival mode=Arrival::Teleport);
    void back();
    void remember();
    void jump(Pose pose,bool flying=false,Arrival mode=Arrival::Teleport);
    void attention();
    void practiceOffice();
    void reset();
    void cursor(bool enabled);
    void resetInput(bool resetPad=true);
    void readController(const PadSamples &samples,bool enabled);
    bool wheelInput(const device::Mouse &mouse);
    void choose(const WheelChoice &choice);
    bool atExecutiveOffice() const;
    void open(Page page,string id={});
    void decide(const Decision &decision);
    void input(float dt);
    void simulate(float dt);
    void step(Motion motion,float dt);
    void look();
    void inspectNearby();
    TouchTarget interaction() const;
    TouchTarget touchTarget() const;
    void touchAction();
    void turnPage(int delta);
    void executive(bool enter);
    void recall();
    void pickUp();
    void use();
    void equip(Tool value);
    void primary();
    void secondary();
    void release(bool launch);
    V weaponPoint(V point) const;
    void shoot();
    void impactAudio(const Hit &contact);
    void launchToy();
    void toyImpact(const ToyImpact &impact);
    void stepToys(float dt);
    void fireSandbox();
    void advanceSandbox(float dt,float previousAttack);
    void sandboxImpact(const Hit &contact,V direction,bool pressure);
    void strike();
    void placeDoor();
    void placePortal(int side);
    void clearPortals();
    void remove(int i);
    void breakGlass(int i,V point,V normal);
    void spawn(const string &name,std::optional<Pose> at={});
    void insert(Entity e,PropState prop);
    void tickObjects(float dt);
    void useLift(const Entity &button);
    void cancelLift();
    void tickLift(float dt);
    void slideLift();
    void unseat();
    bool drivingChair() const;
    void drive(Motion &motion,float dt);
    void followVehicle(V before,float dt);
    void ringBell(int index);
    void takeHandle(int index);
    void letGo();
    void raceHud(const Type &type) const;
    void experiment(int control);
    void stepExperiments(float dt);
    bool clearBed() const;
    bool onThrone() const;
    void adjustSeat(int delta);
    void moveDesk(float dt,bool snap=false);
    void arrange(bool active);
    void deskInput(float dt);
    void deskController(float dt);
    void deskAction();
    void deskControl(DeskControl control);
    bool deskPainted(int slot) const;
    void deskSelect(int slot);
    void clearDeskSelection();
    void deskHud() const;
    void disturbance(int i);
    bool targetingGrumbo() const;
    void inspectCurrent();
    const Person *target() const;
    const Person *current() const;
    void prepareFrame(float dt);
    void hud();
    bool trainingShortcut();
    void welcome();
    void overlay();
    bool prepareComparison(const string &id);
    void capture();
    void scenario();
    void testController();
    void testLaboratory();
    void measure();
};

} // namespace office
