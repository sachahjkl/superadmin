#include "game.hpp"
#include "cart.hpp"
#include "life.hpp"
#include "monitor_arm.hpp"
#include "sip.hpp"
#include <rlgl.h>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace office {
namespace {
Pose lookAt(V pos,V target) {
    auto v=Vector3Normalize(target-pos);
    return {pos,compose(ry(std::atan2(-v.x,-v.z)),rx(std::asin(std::clamp(v.y,-1.f,1.f))))};
}

const Pose atriumPrint=lookAt({2.87f,1.62f,8.61f},{2.87f,1.35f,12});
const Pose labPrint=lookAt({-4.05f,1.62f,81.6f},{-4.05f,1.35f,84.88f});

Pose gaze(Pose origin,V position,V target) {
    return origin*lookAt(position,target);
}

int pourSample(Floor &floor,Pose seat,Coffee &cup,Effects &effects,Audio &audio) {
    auto &physics=floor.physics;
    const auto mug=std::ranges::find_if(floor.movable,[&](int i) {
        return floor.level.objects[i].use==Use::Coffee && physics.present(i) &&
               Vector3DistanceSqr(physics.object(i).pos,seat.pos)<2;
    });
    if (mug==floor.movable.end()) throw std::runtime_error("Missing desk mug.");
    // Leave the first splash on the desk while the rest pours from the rim.
    for (int tick=0;tick<88;++tick) {
        physics.moveObject(*mug,seat.at({.36f,1.03f,-.655f},compose(rz(.013f*tick),ry(.36f))));
        cup.step(floor,effects,audio,1.f/120);
    }
    if (cup.drops().empty() || !effects.count()) throw std::runtime_error("Missing spray or coffee stains.");
    return *mug;
}
}

vector<Shot> tour(const Level &level,bool panorama) {
    auto suite=std::ranges::find(level.suites,"ses_training01",&Suite::id);
    auto employee=std::ranges::find(level.stations,"ses_training01",&Station::id);
    auto station=std::ranges::find(level.stations,"ses_training12",&Station::id);
    if (suite==level.suites.end() || employee==level.stations.end() || station==level.stations.end())
        throw std::runtime_error("The training tour cannot find all four night-shift desks.");
    auto room=suite->entry;
    if (panorama) {
        vector<Shot> views;
        const auto centre=room.at({.14f,1.52f,-4.41f});
        for (int i=0;i<4;++i)
            views.push_back({"office-"+std::to_string(i),centre*Pose{{},ry(-i*PI*.5f)},90,Tool::Hands,false});
        return views;
    }
    Pose office=gaze(room,{-.75f,1.65f,-1.02f},{1.55f,1.27f,-6.f});
    Pose atrium=lookAt({1.08f,1.66f,10.05f},{-1.6f,2.52f,-4.f});
    Pose close=gaze(employee->seat,{.51f,1.38f,-.21f},{0,1.02f,-.88f});
    Pose computer=gaze(employee->seat,{.099f,1.137f,-.626f},{.012f,1.09f,-.986f});
    Pose person=gaze(station->seat,{1.44f,1.49f,-1.035f},{.01f,1.25f,-.17f});
    Pose transfer=gaze(station->seat,{1.43f,.92f,.24f},{0,.83f,-.11f});
    const Pose wall=lookAt({0,1.39f,37},{0,1.76f,35.11f});
    const Pose damage=gaze(employee->seat,{.72f,1.29f,.48f},{0,.97f,-.06f});
    const Pose ink=gaze(room,{-5.12f,1.62f,-6.12f},{-5.97f,1.59f,-6.12f});
    vector<Shot> shots{
        {"00-welcome",office,63,Tool::Hands,false,false,Page::Closed,{},Moment::Welcome},
        {"01-office",office,63,Tool::Grab,true,true},
        {"02-atrium",atrium,73,Tool::Hands,true,true},
        {"wheel-tools",atrium,73,Tool::Grab,true,false,Page::Closed,{},Moment::WheelTools},
        {"wheel-warning",office,63,Tool::Hands,true,false,Page::Closed,{},Moment::WheelWarning},
        {"wheel-props",atrium,73,Tool::Grab,true,false,Page::Closed,{},Moment::WheelProps},
        {"wheel-more",atrium,73,Tool::Grab,true,false,Page::Closed,{},Moment::WheelMore},
        {"wheel-shortcuts",atrium,73,Tool::Grab,true,false,Page::Closed,{},Moment::WheelShortcuts},
        {"wheel-mouse",office,63,Tool::Coffee,true,false,Page::Closed,{},Moment::WheelMouse},
        {"03-desk",close,61,Tool::Pistol,false},
        {"04-lcd",computer,54,Tool::Hands,false},
        {"04-lcd-off",computer,54,Tool::Hands,false,false,Page::Closed,{},Moment::LcdOff},
        {"04-lcd-colour",computer,54,Tool::Hands,false,false,Page::Closed,{},Moment::LcdColour},
        {"04-lcd-motion",computer,54,Tool::Hands,false,false,Page::Closed,{},Moment::LcdMotion},
        {"desk-keyboard",gaze(employee->seat,{.16f,1.106f,-.242f},{.11f,.767f,-.49f}),47,Tool::Hands,false,false,Page::Closed,employee->id,Moment::Peripherals},
        {"desk-mouse",gaze(employee->seat,{.187f,.829f,-.414f},{.27f,.786f,-.49f}),44,Tool::Hands,false,false,Page::Closed,employee->id,Moment::Peripherals},
        {"desk-typing",gaze(employee->seat,{-.38f,.877f,-.54f},{0,.81f,-.462f}),47,Tool::Hands,false,false,Page::Closed,employee->id,Moment::Typing},
        {"desk-pour",gaze(employee->seat,{.72f,1.39f,-.19f},{.265f,.93f,-.63f}),53,Tool::Grab,false,false,Page::Closed,employee->id,Moment::Pour},
        {"05-employee",person,54,Tool::Coffee,true},
        {"target-label",person,64,Tool::Hands,true,true},
        {"gamepad-target",person,64,Tool::Hands,true,true,Page::Closed,{},Moment::PadHud},
        {"target-touch",person,64,Tool::Hands,true,true,Page::Closed,{},Moment::Touch},
        {"06-entrance",gaze(room,{1.54f,1.68f,5.25f},{-.82f,1.56f,-1.38f}),67,Tool::Door},
        {"07-directory",lookAt({-2.85f,1.59f,7.01f},{-3.63f,1.31f,5.58f}),62,Tool::Hands,false},
        {"08-workshop",lookAt({-8.51f,1.62f,13.43f},{-9.14f,1.27f,19.f}),74,Tool::Pistol},
        {"08-safety",lookAt({-8.89f,1.85f,15.87f},{-11.58f,2.08f,16.49f}),41,Tool::Hands,false},
        {"09-break",lookAt({2.95f,1.65f,13.76f},{.08f,1.14f,18.16f}),68,Tool::Coffee},
        {"10-washroom",lookAt({9.82f,1.64f,13.64f},{6.8f,1.28f,19.51f}),72,Tool::Hands},
        {"11-stall",lookAt({8.55f,1.39f,19.62f},{8.27f,.47f,21.25f}),63,Tool::Hands,false},
        {"12-dispatch",office,64,Tool::Hands,false,false,Page::Dispatch,"ses_training01"},
        {"13-inspector",close,62,Tool::Hands,false,false,Page::Inspect,"ses_training01"},
        {"14-request",person,60,Tool::Hands,false,false,Page::Inspect,"ses_training12"},
        {"15-tools",office,65,Tool::Hands,false,false,Page::Tools,"ses_training01"},
        {"16-settings",office,65,Tool::Hands,false,false,Page::Settings},
        {"16-lcd",office,65,Tool::Hands,false,false,Page::Settings,{},Moment::LcdSettings},
        {"16-lcd-touch",office,65,Tool::Hands,false,false,Page::Settings,{},Moment::LcdTouch},
        {"16-audio",office,65,Tool::Hands,false,false,Page::Settings,{},Moment::Mixer},
        {"16-audio-touch",office,65,Tool::Hands,false,false,Page::Settings,{},Moment::MixerTouch},
        {"17-casio",office,59,Tool::Hands,true,false,Page::Closed,{},Moment::Watch},
        {"18-work",gaze(employee->seat,{.274f,1.15f,-.511f},{.545f,1.09f,-.958f}),50,Tool::Hands,false},
        {"19-pair",gaze(employee->seat,{.25f,1.29f,-.26f},{.263f,1.067f,-.987f}),56,Tool::Hands,false},
        {"20-reception",lookAt({-8.99f,1.59f,15.18f},{-6.16f,1.64f,16.76f}),59,Tool::Hands},
        {"21-court",lookAt({.52f,1.66f,5.75f},{-.35f,2.77f,-5.95f}),61,Tool::Coffee},
        {"22-portrait",gaze(station->seat,{.53f,1.43f,-.77f},{.01f,1.24f,-.14f}),49,Tool::Hands,false},
        {"23-sights",office,48,Tool::Pistol,true,false,Page::Closed,{},Moment::Aim},
        {"24-recoil",office,48,Tool::Pistol,true,false,Page::Closed,{},Moment::Recoil},
        {"25-jab",office,67,Tool::Hands,true,false,Page::Closed,{},Moment::Jab},
        {"26-sip",office,67,Tool::Coffee,true,false,Page::Closed,{},Moment::Sip},
        {"27-economy",close,61,Tool::Hands,false,false,Page::Closed,{},Moment::Rest,Settings::Preset::Economy},
        {"28-balanced",close,61,Tool::Hands,false,false,Page::Closed,{},Moment::Rest,Settings::Preset::Balanced},
        {"29-no-ao",close,61,Tool::Hands,false,false,Page::Closed,{},Moment::Rest,Settings::Preset::High,false},
        {"30-lift",lookAt({-4.01f,1.55f,11.44f},{-4.31f,1.53f,14.46f}),68,Tool::Hands},
        {"31-arrival",room.at({-.5f,1.62f,-.89f},compose(ry(-.12f),rx(-.046f))),69,Tool::Hands,true,true},
        {"32-grumbo",lookAt({.34f,1.36f,9.23f},{1.40f,.69f,7.27f}),48,Tool::Hands,false},
        {"33-grin",lookAt({1.02f,1.22f,7.99f},{1.35f,1.14f,7.36f}),37,Tool::Hands,false},
        {"34-entrance",level.spawn,69,Tool::Hands},
        {"35-profile",{},35,Tool::Hands,false,false,Page::Closed,{},Moment::Profile},
        {"36-turn",{},38,Tool::Hands,false,false,Page::Closed,{},Moment::Turn},
        {"37-carry",{},54,Tool::Hands,false,false,Page::Closed,{},Moment::Carry},
        {"38-laugh",{},38,Tool::Hands,false,false,Page::Closed,{},Moment::Laugh},
        {"39-touch",atrium,73,Tool::Hands,true,true,Page::Closed,{},Moment::Touch},
        {"40-bend",{},53,Tool::Hands,false,false,Page::Closed,{},Moment::Bending},
        {"41-reach",{},46,Tool::Hands,false,false,Page::Closed,{},Moment::Reach},
        {"42-sleeve",gaze(station->seat,{.87f,1.08f,-.21f},{.16f,1.07f,-.15f}),49,Tool::Hands,false},
        {"43-seated",gaze(employee->seat,{.594f,.399f,-.21f},{.08f,.524f,-.27f}),65,Tool::Hands,false},
        {"staff-typing",gaze(employee->seat,{.356f,1.083f,-.22f},{0,.786f,-.46f}),48,Tool::Hands,false},
        {"staff-lean",transfer,68,Tool::Hands,false,false,Page::Closed,station->id,Moment::Lean},
        {"staff-push",transfer,68,Tool::Hands,false,false,Page::Closed,station->id,Moment::PushOff},
        {"staff-present",transfer,68,Tool::Hands,false,false,Page::Closed,station->id,Moment::Present},
        {"44-executive",lookAt({-6.3f,2.1f,42.85f},{.65f,2.26f,32.2f}),61,Tool::Hands,false},
        {"45-throne",lookAt({3.31f,1.32f,36.16f},{0,1.66f,37}),61,Tool::Hands,false},
        {"46-command",wall,82,Tool::Hands,false},
        {"46-arms",lookAt({2.58f,1.97f,33.15f},{.34f,1.56f,35.15f}),49,Tool::Hands,false},
        {"46-adjust",lookAt({0,2.21f,37},{0,1.76f,35.11f}),86,Tool::Hands,false},
        {"gamepad-desk",lookAt({0,2.21f,37},{0,1.76f,35.11f}),86,Tool::Hands,false,false,Page::Closed,{},Moment::PadDesk},
        {"46-read",lookAt({0,2.21f,37},{0,1.76f,35.11f}),25,Tool::Hands,false},
        {"47-page",wall,82,Tool::Hands,false,true,Page::Closed,{},Moment::CommandPage},
        {"48-controls",lookAt({0,1.39f,37},{0,.85f,35.63f}),60,Tool::Hands,false},
        {"49-carpet",lookAt({4.31f,5.83f,40.5f},{-.2f,.47f,35.88f}),74,Tool::Hands,false},
        {"50-relief",lookAt({-4.92f,4.35f,.86f},{-.76f,5.02f,-5.66f}),46,Tool::Hands,false},
        {"50-neon",lookAt({.25f,3.8f,1.52f},{0,5.04f,-5.66f}),51,Tool::Hands,false,false,Page::Closed,{},Moment::Rest,Settings::Preset::Balanced},
        {"51-signs",lookAt({0,1.65f,12.15f},{0,2.55f,7.5f}),62,Tool::Hands,false},
        {"52-poster",gaze(room,{-4.21f,1.81f,-9.87f},{-5.72f,1.84f,-10.16f}),51,Tool::Hands,false},
        {"53-overhand",office,67,Tool::Hands,true,false,Page::Closed,{},Moment::Overhand},
        {"54-slap",office,67,Tool::Hands,true,false,Page::Closed,{},Moment::Slap},
        {"55-raise",office,67,Tool::Coffee,true,false,Page::Closed,{},Moment::Raise},
        {"56-lower",office,67,Tool::Coffee,true,false,Page::Closed,{},Moment::Lower},
        {"57-spill",office,67,Tool::Coffee,true,false,Page::Closed,{},Moment::Spill},
        {"58-third",lookAt({-1.6f,1.62f,4.63f},{.53f,1.04f,-4.68f}),69,Tool::Grab,true,false,Page::Closed,{},Moment::Chase},
        {"teleport-first",atrium,73,Tool::Hands,true,true,Page::Closed,{},Moment::TeleportFirst},
        {"teleport-third",lookAt({-1.6f,1.62f,4.63f},{.53f,1.04f,-4.68f}),69,Tool::Grab,true,false,Page::Closed,{},Moment::TeleportThird},
        {"59-ink",ink,53,Tool::Baton,true,true,Page::Closed,{},Moment::Stamp},
        {"pistol-fire",ink.at({0,0,1.2f}),69,Tool::Pistol,true,false,Page::Closed,{},Moment::HipFire},
        {"pistol-outside",ink.at({0,0,1.2f}),69,Tool::Pistol,true,false,Page::Closed,{},Moment::OutsideFire},
        {"pistol-impact",ink,51,Tool::Pistol,true,false,Page::Closed,{},Moment::Spall},
        {"60-chair",lookAt({1.57f,1.62f,10.02f},{.44f,.56f,8.33f}),68,Tool::Hands,true,true,Page::Closed,{},Moment::Chair},
        {"61-damage",damage,49,Tool::Pistol,false,true,Page::Closed,{},Moment::Damage},
        {"62-paddles",damage,65,Tool::Pistol,true,false,Page::Closed,{},Moment::Repair},
        {"63-charge",damage,65,Tool::Pistol,true,false,Page::Closed,{},Moment::Shock},
        {"64-founder",lookAt({4.12f,2.94f,33.725f},{9.72f,3.50f,33.725f}),45,Tool::Hands,false},
        {"65-archives",lookAt({-5.86f,2.62f,42.825f},{-9.76f,3.35f,42.825f}),58,Tool::Hands,false},
        {"66-onyx",lookAt({7.16f,1.37f,41.49f},{6.95f,.02f,40.5f}),65,Tool::Hands,false},
        {"67-gallery",lookAt({2.25f,1.55f,43.32f},{8.66f,2.28f,34.4f}),67,Tool::Hands,false},
        {"68-clock",lookAt({4.97f,2.34f,37.46f},{9.62f,2.61f,wingCentre}),64,Tool::Hands,false},
        {"69-bunker",lookAt({10.71f,1.65f,38.52f},{17,1.46f,wingCentre}),64,Tool::Hands,false},
        {"70-trophies",lookAt({-11.79f,1.61f,38.43f},{-17.4f,1.74f,wingCentre}),58,Tool::Hands,false},
        {"lift-cabin",gaze({lift::sill(lift::Deck::Staff)},{0,1.47f,-1.34f},{0,1.22f,1.5f}),82,Tool::Hands,false,false,Page::Closed,{},Moment::Cabin},
        {"lift-travel",gaze({lift::sill(lift::Deck::Staff)},{.06f,1.6f,.46f},{0,1.36f,2.18f}),65,Tool::Hands,false,false,Page::Closed,{},Moment::Ride},
        {"shotgun-pump",office,65,Tool::Shotgun,true,false,Page::Closed,{},Moment::Pump},
        {"shotgun-sights",office,48,Tool::Shotgun,true,false,Page::Closed,{},Moment::Aim},
        {"cannon-third",lookAt({-1.6f,1.62f,4.63f},{.53f,1.04f,-4.68f}),69,Tool::Cannon,true,false,Page::Closed,{},Moment::Chase},
        {"cannon-charge",atrium,65,Tool::Cannon,true,false,Page::Closed,{},Moment::Charging},
        {"cannon-wave",atrium,65,Tool::Cannon,true,false,Page::Closed,{},Moment::Wave},
    };
    for (int i=0;i<int(Tool::Count);++i)
        shots.push_back({"equipment-"+std::to_string(i+1),gaze(room,{-.02f,1.62f,-3.04f},{.46f,1.21f,-8.6f}),65,Tool(i)});
    auto door=gaze(room,{-3.42f,1.56f,-5.93f},{-5.97f,1.32f,-6.12f});
    shots.push_back({"express-closed",door,67,Tool::Hands,false,false,Page::Closed,{},Moment::ExpressClosed});
    shots.push_back({"express-opening",door,67,Tool::Hands,false,false,Page::Closed,{},Moment::ExpressOpening});
    shots.push_back({"express-open",door,67,Tool::Hands,false,false,Page::Closed,{},Moment::ExpressOpen});
    std::array<bool,posterCount> displayed{};
    for (const auto &office:level.suites) {
        for (int i=0;i<2;++i) {
            const int design=(stableHash(office.address)%posterCount+i)%posterCount;
            if (std::exchange(displayed[design],true)) continue;
            const auto eye=gaze(posterPose(office.entry,i),{-.15f,-.062f,1.51f},{0,0,.04f});
            shots.push_back({"poster-"+std::to_string(design),eye,52,Tool::Hands,false});
        }
    }
    if (std::ranges::find(displayed,false)!=displayed.end()) throw std::runtime_error("Missing technical poster.");
    for (auto [name,moment]:{std::pair{"hit-body",Moment::BodyHit},{"hit-head",Moment::HeadHit}})
        shots.push_back({name,employee->seat,65,Tool::Pistol,true,true,Page::Closed,station->id,moment});
    for (auto [name,moment]:{std::pair{"rise-brace",Moment::Brace},{"rise-plant",Moment::Plant},{"rise-stand",Moment::Stand}})
        shots.push_back({name,employee->seat,52,Tool::Hands,false,false,Page::Closed,station->id,moment});
    const auto trolley=std::ranges::find(level.objects,"amenities.cart",&Entity::key);
    if (trolley==level.objects.end()) throw std::runtime_error("The tour cannot find Grumbo's cart.");
    const auto at=trolley->bounds.pose;
    const auto drive=gaze(at,{0,1.09f,1.14f},{0,.37f,.16f});
    const auto hall=lookAt({1.34f,1.88f,81},{-.22f,1.91f,70.2f});
    const auto screen=lookAt({-23.55f,2.1f,74.5f},{-29.46f,2.325f,74.5f});
    const auto booth=lookAt({-2.95f,1.68f,77.59f},{-2.95f,1.64f,75.4f});
    const auto printer=lookAt({4.77f,1.53f,69.57f},{5.11f,1.43f,66.1f});
    const auto chair=lookAt({14.1f,1.24f,77.5f},{14.1f,1.45f,67});
    const auto wallTest=lookAt({-3.49f,1.62f,66.15f},{-4.39f,1.31f,62.2f});
    const auto floorShot=[&](string name,Pose eye,float lens,Moment moment=Moment::Rest,
                             Tool tool=Tool::Hands,bool hud=false,bool hands=false) {
        shots.push_back({std::move(name),eye,lens,tool,hands,hud,Page::Closed,{},moment});
    };
    floorShot("cart-bell",gaze(at,{.31f,1.10f,1.29f},cart::bell),59,Moment::Rest,Tool::Hands,true);
    floorShot("cart-handle",drive,74,Moment::PushCart,Tool::Hands,true,true);
    floorShot("cart-touch",drive,74,Moment::PushTouch,Tool::Hands,true,true);
    floorShot("cart-steer",gaze(at,{0,1.09f,1.14f},{-.42f,.37f,.16f}),79,Moment::PushCart,Tool::Hands,false,true);
    floorShot("cart-down",gaze(at,{0,1.09f,1.14f},{0,.27f,.77f}),69,Moment::PushCart,Tool::Hands,false,true);
    floorShot("cart-driver",gaze(at,{0,1.09f,1.14f},{0,.4f,-1.92f}),57,Moment::PushChase,Tool::Hands,false,true);
    floorShot("cart-grumbo",gaze(at,{-1.87f,1.02f,-1.47f},{0,.21f,.31f}),48,Moment::Delivery);
    floorShot("cart-load",gaze(at,{1.27f,1.29f,-1.42f},{0,.17f,.33f}),54,Moment::Loaded);
    floorShot("lift-cargo",gaze({lift::sill(lift::Deck::Staff)},{.36f,1.26f,-1.13f},{0,.88f,1.3f}),62,Moment::Cargo);
    floorShot("balance-ready",{},49,Moment::Ready);
    floorShot("balance-guard",{},49,Moment::Guard);
    floorShot("balance-step",{},49,Moment::Catch);
    floorShot("lab-entrance",hall,71,Moment::Laboratory);
    floorShot("lab-controls",booth,54,Moment::Rest,Tool::Hands,true);
    floorShot("lab-portals",lookAt({-5.8f,1.72f,72.23f},{-10.83f,1.38f,69}),61);
    floorShot("lab-magnet",lookAt({-2,1.71f,74.1f},{0,2.92f,71}),58);
    floorShot("lab-printer",printer,59,Moment::Print);
    floorShot("lab-duck",lookAt({7.43f,1.16f,67.64f},{6.5f,.98f,66}),43,Moment::Printed);
    floorShot("lab-drum",lookAt({6.28f,.61f,70.26f},{5.5f,.29f,68.65f}),44);
    floorShot("portal-guide",atriumPrint,69,Moment::PortalGuide,Tool::Door,true,true);
    floorShot("portal-first",atriumPrint,69,Moment::PortalFirst,Tool::Door,true,true);
    floorShot("portal-link",labPrint,62,Moment::PortalLink,Tool::Door,true,true);
    floorShot("gamepad-portals",labPrint,62,Moment::PadPortal,Tool::Door,true,true);
    floorShot("portal-touch",labPrint,65,Moment::PortalTouch,Tool::Door,true,true);
    floorShot("portal-atrium",lookAt({2.14f,1.56f,8.71f},{2.91f,1.34f,11.88f}),66);
    floorShot("portal-lab",lookAt({-3.59f,1.57f,81.79f},{-4.1f,1.35f,84.76f}),59);
    floorShot("portal-edge",lookAt({-3.26f,1.6f,84.43f},{-4.06f,1.45f,84.94f}),69);
    floorShot("portal-threshold",{{-4.05f,1.62f,84.753f},ry(PI)},69);
    floorShot("portal-arrival",{{2.87f,1.62f,11.851f}},69,Moment::PortalArrival);
    floorShot("race-grid",lookAt({12.22f,1.39f,80},{14.48f,1.08f,75.04f}),63);
    floorShot("race-start",chair,72,Moment::Race,Tool::Hands,true,true);
    floorShot("race-gate",lookAt({17.6f,1.235f,65.1f},{22,1.6f,65.1f}),74,Moment::RaceTouch,Tool::Hands,true,true);
    floorShot("race-pit",lookAt({27.8f,2.9f,83.8f},{18,1.32f,80}),68);
    floorShot("race-reset",lookAt({13.44f,1.62f,80.82f},{11.76f,.86f,80.6f}),62,Moment::Rest,Tool::Hands,true);
    floorShot("games-fold",hall,67,Moment::Rest,Tool::Plane,true,true);
    floorShot("games-plane",hall,57,Moment::Launch,Tool::Plane,true,true);
    floorShot("games-foam",wallTest,65,Moment::Launch,Tool::Extinguisher,true,true);
    floorShot("games-band",wallTest,65,Moment::Launch,Tool::Band,true,true);
    floorShot("games-stapler",wallTest,65,Moment::Launch,Tool::Stapler,true,true);
    for (auto [name,page]:{std::pair{"dispatch-touch",Page::Dispatch},{"inspector-touch",Page::Inspect},
                           {"tools-touch",Page::Tools},{"help-touch",Page::Help},{"copier-touch",Page::Copy}})
        shots.push_back({name,office,65,Tool::Hands,false,false,page,employee->id,Moment::TouchMenu});
    shots.push_back({"help",office,65,Tool::Hands,false,false,Page::Help});
    shots.push_back({"copier",office,65,Tool::Hands,false,false,Page::Copy,employee->id});
    shots.push_back({"forks-source",screen,65,Tool::Hands,false,false,Page::ChooseSource,"ses_training02",Moment::TouchMenu});
    shots.push_back({"forks-empty",screen,65,Tool::Hands,false,false,Page::Forks,"ses_training02"});
    shots.push_back({"forks-compare",screen,65,Tool::Hands,false,false,Page::Forks,"ses_training02",Moment::Compare});
    shots.push_back({"forks-touch",screen,65,Tool::Hands,false,false,Page::Forks,"ses_training02",Moment::TouchMenu});
    floorShot("forks-screen",screen,45);
    floorShot("forks-room",lookAt({-16.2f,1.78f,78.5f},{-29.46f,1.98f,74.5f}),62,Moment::Rest,Tool::Hands,true,true);
    return shots;
}

bool Game::prepareComparison(const string &id) {
    // Capture only synthetic replies. Wait for the worker after each creation and each pair of prompts.
    if (!state->training || !options.training || options.capture.empty()) return false;
    const auto *source=state->find(id);
    if (!source || clock>nextStamp+8)
        throw std::runtime_error("The training comparison did not finish at step "+std::to_string(scenarioStep));
    const auto group=state->forks.find(id);
    const size_t count=group==state->forks.end() ? 0 : group->second.size();
    if (scenarioStep<2) {
        if (count!=size_t(scenarioStep)) return false;
        auto create=Command::forPerson("fork",*state,*source,{},"compare");
        create.option="capture"+std::to_string(++scenarioStep);
        service->submit(std::move(create));
        service->advanceWorkday(.2);
        return false;
    }
    if (count!=2) return false;
    constexpr const char *tasks[]{"Estimate the stopping distance of a loaded cart.","Design a brake for Grumbo’s cart."};
    for (int i:{0,1}) {
        const auto *p=state->find(group->second[i]);
        if (!p || p->id==id || p->fork.source!=id) throw std::runtime_error("Wrong training fork.");
        if (scenarioStep==2) service->submit(Command::forPerson("queue",*state,*p,tasks[i]));
        else if (!p->answer || p->answer->prompt!=tasks[i] || p->answer->text.empty() || p->running) return false;
    }
    if (scenarioStep==2) {
        ++scenarioStep;
        service->advanceWorkday(30);
        return false;
    }
    return true;
}

void Game::capture() {
    if (!options.training || !state->training) throw std::runtime_error("Only training rooms can be captured.");
    if (shotIndex>=shots.size()) {
        if (builder.flushed()) {
            std::printf("Captured %zu training views.\n",shotIndex);
            quit=true;
        }
        return;
    }
    const auto &s=shots[shotIndex];
    padHints=s.moment==Moment::PadHud || s.moment==Moment::PadDesk || s.moment==Moment::PadPortal;
    const bool adjusting=s.name=="46-adjust" || s.name=="46-read" || s.moment==Moment::PadDesk;
    arranging=adjusting;
    selectedMount=adjusting ? 2 : -1;
    readingMonitor=s.name=="46-read";
    prefs.desk={};
    if (adjusting || s.name=="45-throne" || s.name=="46-arms") {
        prefs.desk.height=Desk::rise;
        prefs.desk.adjust(2,1,-1,Desk::travel);
        std::swap(prefs.desk.mounts[7].feed,prefs.desk.mounts[2].feed);
    }
    moveDesk(0,true);
    if (s.moment==Moment::Compare && !prepareComparison(s.id)) return;
    if (menu.page()!=s.menu) {
        if (s.moment==Moment::Compare) menu.clearForks();
        menu.close();
        if (s.menu!=Page::Closed) menu.open(s.menu,*state,s.id);
    }
    Pose eye=s.eye;
    if (s.moment==Moment::BodyHit || s.moment==Moment::HeadHit) {
        const auto i=floor->stationIndex.at(s.id);
        auto &worker=floor->staff[i];
        if (s.moment==Moment::BodyHit) {
            worker.bones=standingPose(*state->find(s.id),s.eye.at({.62f,0,1.42f},ry(PI)),.5);
            floor->physics.staff(i,worker.bones,worker.sizes);
        }
        const Bone part=s.moment==Moment::BodyHit ? Chest : Head;
        eye=lookAt(s.eye.point({.43f,1.61f,3.98f}),worker.bones[part].pos);
    } else if (s.moment>=Moment::Brace && s.moment<=Moment::Stand) {
        const int index=int(floor->stationIndex.at(s.id));
        auto &worker=floor->staff[index];
        constexpr float tick=1.f/120;
        if (s.moment==Moment::Brace) {
            for (int i=0;i<240;++i) floor->physics.step(tick);
            if (!recoverEmployee(*floor,index,floor->level.spawn.pos,-1))
                throw std::runtime_error("Employee could not stand up after the shots.");
        }
        const float phase=s.moment==Moment::Brace ? .4f : s.moment==Moment::Plant ? .66f : .985f;
        const auto feet=floor->level.stations[index].seat.at(worker.offset,ry(worker.turn));
        const auto upright=standingPose(*state->find(s.id),feet,1.46);
        for (int i=0;i<190 && worker.recovery && worker.recovery->progress<phase;++i)
            advanceRecovery(*floor,index,upright,tick,audio);
        if (!worker.recovery || worker.recovery->progress<phase) throw std::runtime_error("Missing recovery pose.");
        eye=gaze(feet,{-1.85f,1.24f,-1.69f},{0,.78f,-.19f});
    }
    const bool pushing=s.moment==Moment::PushCart || s.moment==Moment::PushTouch || s.moment==Moment::PushChase;
    const bool delivery=s.moment==Moment::Delivery || s.moment==Moment::Loaded;
    const bool racing=s.moment==Moment::Race || s.moment==Moment::RaceTouch;
    auto &physics=floor->physics;
    Pose trolley;
    if (s.moment==Moment::Cargo) {
        trolley={lift::sill(lift::Deck::Staff)+V{0,-cart::floor,1.31f},ry(PI)};
        spawn(cart::name,trolley);
        spawn("Cardboard box",trolley.at({0,cart::deck+.174f,.17f}));
        spawn(string(springDuck),trolley.at({0,cart::deck+.666f,.17f},ry(.36f)));
        lift::Freight cargo;
        if (!cargo.board(*floor,lift::Deck::Staff) || cargo.load.objects.size()!=3)
            throw std::runtime_error("The training load cannot board the lift.");
    } else if (pushing || delivery) {
        const auto &objects=floor->level.objects;
        const int i=int(std::ranges::find(objects,"amenities.cart",&Entity::key)-objects.begin());
        if (!physics.present(i)) throw std::runtime_error("Missing tour cart.");
        trolley=physics.object(i);
        if (pushing) floor->pushing=i;
        if (s.moment==Moment::Loaded) {
            for (float z:{-.31f,.14f}) spawn("Cardboard box",trolley.at({0,cart::deck+.174f,z}));
            spawn(string(springDuck),trolley.at({0,cart::deck+.665f,-.08f},ry(1.84f)));
        }
    }
    if (s.moment>=Moment::Ready && s.moment<=Moment::Catch) {
        constexpr float tick=1.f/120;
        const string id="ses_training14";
        const int i=int(floor->stationIndex.at(id));
        auto &body=floor->staff[i];
        const Pose feet{{.24f,0,9.11f},ry(.12f)};
        eye=gaze(feet,{-1.44f,1.32f,-2.16f},{0,.92f,0});
        body.bones=standingPose(*state->find(id),feet,.66);
        Balance balance;
        balance.start=body.bones;
        balance.hit(Head,rotate(feet.rot,{91,47,73}));
        const int ticks=s.moment==Moment::Ready ? 0 : s.moment==Moment::Guard ? 21 : 47;
        for (int n=0;n<ticks;++n)
            balance.advance(physics,i,eye.pos,feet,1,body.sizes,body.bones,tick);
        physics.staff(i,body.bones,body.sizes);
    }
    auto &bench=floor->bench;
    if (s.moment==Moment::Laboratory) {
        bench.cycleGravity();
        bench.cycleMagnet();
        bench.toggle();
        portals.gates.laboratory(floor->physics,bench.portals);
        spawn(string(cableDrum),Pose{{5.5f,.33f,68.65f}});
        spawn(string(cableDrum),Pose{{.12f,2.4f,71.5f},rz(.61f)});
        spawn("Soda can",Pose{{-.64f,2.79f,71.2f},rz(-.46f)});
        spawn("Office chair",Pose{{1.82f,1.52f,70.22f},rz(.75f)});
    } else if (s.moment==Moment::Print) {
        bench.progress=.62f;
        ++bench.revision;
    } else if (s.moment==Moment::Printed) {
        bench.progress=-1;
        ++bench.revision;
        spawn(bench.name,Pose{research::bed+up*(bench.size.y*.5f+.01f),ry(-.25f)});
    }
    if (racing) {
        seatIndex=floor->raceChair;
        seated=true;
        physics.moveObject(seatIndex,{{eye.pos.x,.515f,eye.pos.z},ry(s.moment==Moment::Race ? 0.f : -PI*.5f)});
        if (s.moment==Moment::RaceTouch) {
            lap.running=true;
            lap.next=1;
            lap.elapsed=3.12f;
        }
    }
    player.warp(eye);
    const bool cabin=s.moment==Moment::Cabin || s.moment==Moment::Ride || s.moment==Moment::Cargo;
    if (cabin) {
        car.selected={floor->level.projectID,floor->level.floor};
        car.open();
        car.step(1,true);
        if (s.moment==Moment::Ride) {
            car.close(lift::index(state->landings,car.selected),int(state->landings.size()),lift::Deck::Executive);
            car.step(1,true);
            car.step(.41f*car.duration,true);
        }
        slideLift();
    }
    tool=s.tool;
    if (s.moment==Moment::Chair) spawn("Office chair",Pose{{.44f,.535f,8.33f},ry(-.42f)});
    look();
    portalMode=(s.moment>=Moment::PortalGuide && s.moment<=Moment::PortalTouch) || s.moment==Moment::PadPortal;
    if (s.moment==Moment::PortalFirst || s.moment==Moment::PortalLink) {
        const int side=s.moment==Moment::PortalLink;
        placePortal(side);
        if (!portals.gates.ends[side].placed())
            throw std::runtime_error("Cannot print a portal for "+s.name);
    }
    if (s.moment==Moment::PortalArrival) portals.gates.clear();
    frame={};
    effects.reset();
    hitMarker={};
    cup.reset();
    cup.refill();
    const int mug=s.moment==Moment::Pour ? pourSample(*floor,floor->station(s.id)->seat,cup,effects,audio) : -1;
    frame.wall.update(*state,s.moment==Moment::CommandPage ? 1 : 0,prefs.desk);
    wrist=s.moment==Moment::Watch ? 1.f : 0.f;
    zoom=s.moment==Moment::Aim || s.moment==Moment::Recoil ? 1.f : 0.f;
    strikePhoto=s.moment==Moment::Overhand ? Photo::Overhand : s.moment==Moment::Slap ? Photo::Slap : Photo::Fist;
    attack=s.moment==Moment::Recoil ? .22f : 0.f;
    if (s.moment==Moment::Pump) attack=.338f;
    if (s.moment==Moment::Charging) attack=.425f;
    if (s.moment==Moment::Wave) attack=.22f;
    if (s.moment>=Moment::Jab && s.moment<=Moment::Slap)
        attack=strikeDuration(strikePhoto)*(strikePhoto==Photo::Slap ? .51f : .62f);
    if (s.moment>=Moment::Raise && s.moment<=Moment::Lower) {
        const float elapsed=s.moment==Moment::Raise ? .48f : s.moment==Moment::Lower ? 1.48f : sipSwallow;
        attack=sipDuration-elapsed;
        if (elapsed>=sipSwallow) cup.drink();
    }
    if (s.moment==Moment::Spill) cup.jolt(1);
    muzzle=s.moment==Moment::Recoil ? .96f : 0.f;
    thirdPerson=s.moment==Moment::Chase || s.moment==Moment::PushChase ||
                s.moment==Moment::OutsideFire || s.moment==Moment::TeleportThird;
    const bool personHit=s.moment==Moment::BodyHit || s.moment==Moment::HeadHit;
    if (personHit || s.moment==Moment::HipFire || s.moment==Moment::OutsideFire || s.moment==Moment::Spall) {
        if (!personHit && hit.kind!=HitKind::Wall) throw std::runtime_error("Missing surface for a pistol shot.");
        prepareFrame(0);
        frame.fov=s.fov;
        shoot();
        if (personHit && (hitMarker.opacity(clock)!=1 || hitMarker.head!=(s.moment==Moment::HeadHit)))
            throw std::runtime_error("Wrong hit marker.");
        const float elapsed=personHit ? .042f : s.moment==Moment::Spall ? .102f : .012f;
        effects.update(elapsed);
        muzzle=std::max(0.f,muzzle-elapsed*17);
        attack-=elapsed;
        recoil=0;
        player.warp(eye);
    }
    approved=s.moment==Moment::Stamp;
    if (approved) {
        if (hit.kind!=HitKind::Wall) throw std::runtime_error("No wall for the ink samples.");
        const V right=rotate(s.eye.rot,{1,0,0});
        for (bool ink:{false,true}) {
            auto mark=hit;
            mark.point+=right*(ink ? .2f : -.2f);
            effects.stamp(mark,*floor,ink,right);
        }
    }
    if (s.moment==Moment::Damage) {
        if (hit.kind!=HitKind::Person || targetingGrumbo()) throw std::runtime_error("Missing employee for repair.");
        auto &employee=floor->staff[hit.index];
        const auto &bones=employee.bones;
        for (V target:{bones[Chest].point({0,-.09f,.07f}),bones[RArm].point({0,-.06f,0})}) {
            const auto prior=floor->physics.pick({s.eye.pos,Vector3Normalize(target-s.eye.pos)},3);
            if (prior.kind!=HitKind::Person || prior.index!=hit.index)
                throw std::runtime_error("Missing employee for an earlier shot.");
            employee.damage.hit(prior.bone,bones,prior.point,prior.normal);
            employee.damage.update(.34f);
        }
        employee.damage.hit(hit.bone,employee.bones,hit.point,hit.normal);
        if (employee.damage.openings().size()<3) throw std::runtime_error("Missing separate robot openings.");
        employee.damage.update(.13f);
        floor->physics.topple(hit.index,hit.bone,front);
    }
    if (s.moment==Moment::Repair || s.moment==Moment::Shock) {
        if (!interaction().revive) throw std::runtime_error("No defibrillator action.");
        use();
        repairTime=s.moment==Moment::Shock ? defibrillatorShock : .29f;
    }
    if (s.moment==Moment::Chair && !(interaction().pickup && interaction().sit))
        throw std::runtime_error("The visitor chair needs both actions.");
    if (s.moment==Moment::ExpressClosed) {
        doorTarget="ses_training30";
        placeDoor();
        look();
    }
    if (s.moment>=Moment::ExpressClosed && s.moment<=Moment::ExpressOpen) {
        if (!interaction().use || floor->level.objects[hit.index].use!=Use::Shortcut)
            throw std::runtime_error("Missing express door.");
        if (s.moment==Moment::ExpressOpening) { use(); tickObjects(.34f); }
        if (s.moment==Moment::ExpressOpen) tickObjects(.3f);
    }
    toys.clear();
    if (s.moment==Moment::Launch) {
        constexpr float tick=1.f/120;
        prepareFrame(0);
        const int ticks=tool==Tool::Extinguisher ? 57 : tool==Tool::Plane ? 11 : 8;
        for (int n=0;n<ticks;++n) {
            if (!n || (tool==Tool::Extinguisher && n%8==0)) launchToy();
            stepToys(tick);
            effects.update(tick);
            attack=std::max(0.f,attack-tick);
        }
    }
    prepareFrame(tool==Tool::Coffee ? 1.f/60.f : 0.f);
    if (thirdPerson && !frame.avatar) throw std::runtime_error("No room for the chase camera.");
    if (!frame.avatar && !adjusting) frame.eye=eye;
    if (!adjusting) frame.fov=s.fov;
    if (s.moment==Moment::Wave) {
        frame.pressure={frame.muzzlePoint(),s.eye.rot};
        frame.pressureDistance=3.42f;
    }
    frame.time=1.46;
    if (s.moment==Moment::TeleportFirst) frame.teleport={.24f};
    if (s.moment==Moment::TeleportThird) frame.teleport={.745f};
    frame.highlight=-1;
    frame.showWeapon=s.hands && !frame.avatar;
    frame.instant=true;
    if (tool==Tool::Clipboard) frame.subject="ses_training01";
    auto &g=floor->grumbo;
    auto &bones=floor->staff[g.index].bones;
    const auto previousJob=g.job;
    const auto previousBones=bones;
    if (delivery) {
        g.pushingCart=true;
        const Pose feet=trolley.at({0,cart::floor,cart::handle.z+.43f});
        bones=animateGrumbo(feet,.47f,.18f,1,g.job,0,.32f,0,&trolley);
    }
    if (s.moment>=Moment::Profile && s.moment<=Moment::Reach) {
        const bool carry=s.moment==Moment::Carry, turn=s.moment==Moment::Turn, laugh=s.moment==Moment::Laugh;
        const bool bend=s.moment==Moment::Bending, reach=s.moment==Moment::Reach;
        g.job=carry ? Errand::Deliver : bend ? Errand::Mop : reach ? Errand::Collect : Errand::Coffee;
        bones=animateGrumbo({g.feet,ry(g.yaw)},.64f,.34f,carry || bend ? 1.f : 0.f,g.job,
                            turn || bend || reach ? 1.f : 0.f,turn ? -.92f : 0.f,laugh ? 1.f : 0.f);
        const auto &head=bones[Head];
        if (carry) frame.eye=gaze({g.feet,ry(g.yaw)},{-.76f,1.45f,-1.84f},{0,.83f,-.21f});
        else if (bend) frame.eye=gaze({g.feet,ry(g.yaw)},{1.43f,.62f,.22f},{0,.68f,-.16f});
        else if (reach) frame.eye=gaze({g.feet,ry(g.yaw)},{-.87f,.52f,-.45f},{0,.94f,-.14f});
        else frame.eye=gaze(head,turn ? V{-.54f,.087f,.35f} : laugh ? V{.48f,.05f,-.33f} : V{.62f,-.025f,0},
                            {0,-.045f,0});
    }
    if (tool==Tool::Door && !portalMode) frame.subject="ses_training07";
    auto settings=prefs;
    settings.applyPreset(s.preset);
    settings.occlusion=s.occlusion;
    if (s.moment==Moment::LcdOff || s.moment==Moment::LcdColour || s.moment==Moment::LcdMotion) {
        settings.aberration={s.moment==Moment::LcdColour,100};
        settings.vibration={s.moment==Moment::LcdMotion,100};
    }
    if (s.moment==Moment::Welcome) welcome();
    else if (s.moment==Moment::Peripherals || s.moment==Moment::Typing) {
        const auto index=floor->stationIndex.at(s.id);
        const auto seat=floor->level.stations[index].seat;
        auto &pose=floor->staff[index].bones;
        const auto original=pose;
        pose=s.moment==Moment::Peripherals ? standingPose(*state->find(s.id),seat.at({-1.6f,0,1.6f}),frame.time)
                                           : animate(*state->find(s.id),seat,.84,0,0,0);
        renderer->draw(frame,settings,*floor,*state,effects);
        pose=original;
    } else if (s.moment>=Moment::Lean && s.moment<=Moment::Present) {
        const auto index=floor->stationIndex.at(s.id);
        const auto &station=floor->level.stations[index];
        auto &pose=floor->staff[index].bones;
        const auto original=pose;
        const auto chair=floor->physics.object(station.chair);
        const float phase=s.moment==Moment::Lean ? .33f : s.moment==Moment::PushOff ? .59f : 1.f;
        pose=animate(*state->find(s.id),station.seat,frame.time,phase,0,0);
        floor->physics.moveObject(station.chair,chair.at({0,0,chairTravel(phase)}));
        renderer->draw(frame,settings,*floor,*state,effects);
        floor->physics.moveObject(station.chair,chair);
        pose=original;
    } else renderer->draw(frame,settings,*floor,*state,effects);
    if (mug>=0) {
        floor->physics.moveObject(mug,floor->objects[mug].home);
        floor->objects[mug].fill=PropState{}.fill;
    }
    if (cabin) {
        car={};
        slideLift();
    }
    bones=previousBones;
    g.job=previousJob;
    repairTarget=-1;
    g.pushingCart=false;
    if (s.moment==Moment::PushTouch || s.moment==Moment::RaceTouch || s.moment==Moment::PortalTouch ||
        s.moment==Moment::Touch || s.moment==Moment::Chair || s.moment==Moment::Damage ||
        s.moment==Moment::CommandPage || s.moment==Moment::Stamp) {
        const auto original=prefs.layout;
        prefs.layout=Settings::Layout::Touch;
        touch.update({float(GetScreenWidth()),float(GetScreenHeight())},
                     {.tool=tool,.approved=approved,.throne=s.moment==Moment::CommandPage,.pushing=pushing,
                      .portalMode=portalMode,.hasPortals=portals.gates.labelled()},{});
        hud();
        touch.draw(renderer->type());
        prefs.layout=original;
        touch.cancel();
    } else if (s.moment>=Moment::WheelTools && s.moment<=Moment::WheelMouse) {
        wheel.begin(s.moment!=Moment::WheelMouse);
        if (s.moment==Moment::WheelProps) wheel.page(1);
        if (s.moment==Moment::WheelMore) { wheel.page(1); wheel.page(1); }
        if (s.moment==Moment::WheelShortcuts) wheel.page(-1);
        if (s.moment==Moment::WheelMouse) wheel.move({-320,90},std::min(GetScreenWidth(),GetScreenHeight()));
        else if (s.moment==Moment::WheelWarning) wheel.point({.46f,-.89f});
        else if (s.moment==Moment::WheelShortcuts) wheel.point({.71f,.71f});
        else wheel.point({1,0});
        wheel.draw(renderer->type(),tool,atExecutiveOffice());
        wheel.cancel();
    } else if (adjusting) {
        deskHud();
        arrange(false);
    } else if (s.overlay) hud();
    floor->pushing=-1;
    if (racing) {
        seatIndex=-1;
        seated=false;
        lap.cancel();
    }
    if (s.menu!=Page::Closed) {
        if (s.moment==Moment::LcdTouch || s.moment==Moment::MixerTouch || s.moment==Moment::TouchMenu)
            settings.layout=Settings::Layout::Touch;
        if (s.moment==Moment::LcdSettings || s.moment==Moment::LcdTouch) menu.showLcdSettings(settings.layout);
        if (s.moment==Moment::Mixer || s.moment==Moment::MixerTouch) {
            settings.ambienceVolume=.72f;
            settings.radioVolume=.47f;
            menu.showAudioSettings(settings.layout);
        }
        menu.draw(renderer->type(),*service,state,&floor->level,s.id,settings);
        if (!menu.ready()) {
            if (clock>nextStamp+8) throw std::runtime_error("The training panel did not finish loading.");
            return;
        }
        menu.close();
    }
    rlDrawRenderBatchActive();
    ::Image screen=LoadImageFromScreen();
    if (!screen.data || screen.width<=0 || screen.height<=0) throw std::runtime_error("No image from the training display.");
    ImageFormat(&screen,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    auto *start=static_cast<unsigned char*>(screen.data);
    Capture capture{options.capture+"/"+s.name+".png",screen.width,screen.height,
                    {start,start+size_t(screen.width)*screen.height*4}};
    UnloadImage(screen);
    builder.capture(std::move(capture));
    ++shotIndex;
    nextStamp=clock;
}

// This scenario uses the same actions as the player. It can only target the in-process training service.
void Game::testLaboratory() {
    auto &physics=floor->physics;
    auto &bench=floor->bench;
    auto &level=floor->level;
    constexpr float tick=1.f/120;
    const auto require=[](bool pass,const char *reason) {
        if (!pass) throw std::runtime_error(string("Laboratory: ")+reason);
    };
    const auto run=[&](Motion motion={}) {
        time+=tick;
        step(motion,tick);
    };
    const auto operate=[&](const char *name) {
        const auto button=std::ranges::find(level.objects,name,&Entity::key);
        require(button!=level.objects.end(),"no control on the test stand");
        const auto at=button->bounds.pose;
        player.warp(lookAt(at.point({0,.42f,1.42f}),at.pos));
        look();
        const auto target=touchTarget();
        require(target.use && target.object==button-level.objects.begin(),"cannot reach a test control");
        fingers.actionTarget=target;
        fingers.buttons[int(TouchAction::Use)].pressed=true;
        touchAction();
        fingers={};
    };

    operate("research.gravity");
    require(bench.gravity==.16f,"missing lunar gravity");
    operate("research.gravity");
    player.warp({{0,1.62f,76}});
    for (int n=0;n<100 && player.eye().pos.y<2.35f;++n) run({.jump=true});
    require(bench.gravity==0 && player.eye().pos.y>=2.35f,"cannot rise in zero gravity");
    for (int n=0;n<160 && player.eye().pos.y>1.76f;++n) run({.crouch=true});
    require(player.eye().pos.y<=1.76f,"cannot descend in zero gravity");
    operate("research.gravity");
    require(bench.gravity==1.8f,"missing heavy gravity");
    operate("research.gravity");
    require(bench.gravity==1,"cannot restore normal gravity");

    require(bench.name==springDuck,"the printer did not start with the spring duck");
    operate("research.print");
    require(bench.printing(),"cannot start printing");
    operate("research.next");
    require(bench.name==springDuck,"the model changed during printing");
    operate("research.print");
    require(!bench.printing(),"cannot cancel a print");
    operate("research.next");
    require(bench.name==cableDrum,"the cable drum is missing");
    const int drum=int(level.objects.size());
    operate("research.print");
    for (int n=0;n<480 && bench.printing();++n) run();
    require(level.objects.size()==size_t(drum+1) && level.objects[drum].model==cableDrum &&
            physics.present(drum),"no physical drum on the bed");
    operate("research.print");
    require(!bench.printing(),"printer accepted an occupied bed");
    physics.moveObject(drum,{{2,1.2f,71}});
    operate("research.magnet");
    for (int n=0;n<100 && physics.object(drum).pos.y<1.6f;++n) run();
    require(bench.pull>0 && physics.object(drum).pos.x<1.8f && physics.object(drum).pos.y>=1.6f,
            "magnet did not lift the drum");
    operate("research.magnet");
    require(bench.pull<0,"the magnet did not reverse");
    operate("research.magnet");
    require(bench.pull==0,"cannot switch off the magnet");
    operate("research.portals");
    require(bench.portals,"the portals are off");
    physics.moveObject(drum,{research::west+V{1.25f,0,0}});
    physics.push({HitKind::Object,drum,{},physics.object(drum).pos},{-100,0,0});
    for (int n=0;n<80 && physics.object(drum).pos.x<0;++n) run();
    require(physics.object(drum).pos.x>6 && physics.object(drum).pos.z>72,
            "the printed drum did not cross the portal");
    remove(drum);
    player.warp({{research::west.x+1.6f,1.62f,research::west.z},ry(PI/2)});
    for (int n=0;n<140 && player.eye().pos.x<0;++n) run({.forward=1});
    require(player.eye().pos.x>9 && player.eye().pos.z>72,"the player did not cross the portal");
    operate("research.portals");
    require(!bench.portals,"the portals did not switch off");

    const auto forkRoom=std::ranges::find(level.landmarks,"Fork room",&Destination::title);
    require(forkRoom!=level.landmarks.end(),"the fork room is missing");
    player.warp(forkRoom->eye);
    look();
    require(hit.kind==HitKind::Object && level.objects[hit.index].use==Use::Forks,
            "the comparison screen is out of reach");
    use();
    require(menu.page()==Page::Forks && menu.forks(*state).source==focus,"screen did not open the active session");
    menu.close();

    const string note="Keep this note in my pocket.";
    loadedNote=note;
    for (auto item:{Tool::Stapler,Tool::Band,Tool::Plane,Tool::Extinguisher}) {
        equip(Tool::Pistol);
        aim.track(tool,*state,state->find("ses_training14"));
        equip(item);
        require(aim.id.empty() && !aligning,"a toy kept the pistol lock");
        player.warp(lookAt({-6,1.62f,65.4f},{-6,1.35f,62.2f}));
        look();
        cooldown=equipTime=0;
        primary();
        require(!toys.flying().empty() && cooldown>0,"the office toy did not fire");
        bool impact=false;
        for (int n=0;n<460 && !toys.flying().empty();++n) {
            run();
            impact|=!toys.impacts().empty();
        }
        require(impact && toys.flying().empty() && loadedNote==note && menu.page()==Page::Closed,
                "a toy lost its impact or delivered a note");
    }
    loadedNote.clear();
    equip(Tool::Hands);

    const int chair=floor->raceChair;
    require(chair>=0 && physics.present(chair),"missing race chair");
    const auto at=physics.object(chair);
    player.warp(lookAt(at.pos+V{1.27f,1.1f,0},at.pos+up*.07f));
    look();
    use();
    require(drivingChair() && seatIndex==chair,"cannot sit on the race chair");
    equip(Tool::Grab);
    cooldown=equipTime=0;
    const auto view=player.eye();
    player.warp(lookAt(view.pos,physics.object(chair).pos));
    look();
    require(hit.kind==HitKind::Object && hit.index==chair,"cannot aim down at the occupied chair");
    primary();
    require(!physics.holding() && drivingChair(),"the winch lifted its driver");
    secondary();
    require(!physics.holding() && drivingChair(),"the winch launched its driver");
    player.warp(view);
    equip(Tool::Hands);
    const auto laps=[&](V target) {
        for (int n=0;n<540;++n) {
            V to=target-physics.object(chair).pos;
            to.y=0;
            if (Vector3LengthSqr(to)<.86f) return;
            const float turn=std::remainder(std::atan2(-to.x,-to.z)-player.heading(),2*PI);
            run({.forward=std::abs(turn)>.85f ? 0.f : 1.f,.right=-std::clamp(turn*4,-1.f,1.f)});
        }
        throw std::runtime_error("Laboratory: missed a turn on the chair circuit");
    };
    for (auto corner:{V{14.1f,0,66.1f},V{28.8f,0,65.1f},V{29.9f,0,80.8f},V{15.1f,0,81.9f},V{14.1f,0,72}})
        laps(corner);
    require(lap.finished && lap.best>0 && lap.best==lap.elapsed,"lap did not finish in gate order");
    std::printf("Caster Cup: %.2f seconds.\n",lap.best);
    run({.jump=true});
    require(!seated && lap.best>0 && !lap.running,"leaving the chair lost the best time");
    operate("race.reset");
    require(Vector3Distance(physics.object(chair).pos,floor->objects[chair].home.pos)<.01f,
            "the chair did not return to the grid");

    operate("research.previous");
    operate("research.print");
    const int duck=int(level.objects.size());
    for (int n=0;n<480 && bench.printing();++n) run();
    require(physics.present(duck) && level.objects[duck].model==springDuck,"the spring duck did not print");
    player.warp(lookAt(research::bed+V{0,.92f,2},physics.object(duck).pos));
    equip(Tool::Grab);
    cooldown=equipTime=0;
    look();
    primary();
    require(physics.holding() && held.kind==HitKind::Object && held.index==duck,"winch missed the printed duck");
    release(false);
    equip(Tool::Hands);
    const int trolley=int(std::ranges::find(level.objects,"amenities.cart",&Entity::key)-level.objects.begin());
    require(physics.present(trolley),"cart vanished during the lap");
    physics.moveObject(duck,physics.object(trolley).at({0,cart::deck+bench.size.y*.5f+.01f,0}));
    for (int n=0;n<160;++n) run();
    scenarioID=level.objects[duck].key;
}

void Game::testController() {
    using B=PadButton;
    constexpr auto lb=padBit(B::LeftBumper), rb=padBit(B::RightBumper);
    constexpr auto east=padBit(B::East), left=padBit(B::Left);
    const auto require=[](bool pass,const char *reason) {
        if (!pass) throw std::runtime_error(string("Training controller: ")+reason);
    };
    const auto *person=target();
    require(state->training && person && person->running,"need a running training session");
    const auto original=player.eye();
    const auto before=floor->level.objects.size();
    PadSamples samples{{{.id=2},{.id=3}}};
    auto sample=[&](unsigned buttons=0,Vector2 stick={},float aimPressure=0,float firePressure=0) {
        samples[0]={.id=2,.right=stick,.lt=aimPressure,.rt=firePressure,.buttons=buttons};
        readController(samples,true);
        input(1.f/60);
    };

    cooldown=0;
    sample(0,{},1,1);
    require(aim.id.empty() && !attack,"held triggers fired on connection");
    sample();
    sample(0,{},1);
    require(padHints && aim.matches(*state,*person) && aligning,"LT failed to acquire the execution");
    samples[1].rt=1;
    sample(0,{},1);
    require(!attack && !aim.interrupted,"another controller fired through a locked sight");
    samples[1].rt=0;
    fingers.buttons[int(TouchAction::Primary)].pressed=true;
    sample(0,{},1);
    require(!attack && !aligning && aim.id.empty(),"touch fired through a controller sight");
    fingers={};
    sample(0,{},1,1);
    require(!attack && aim.id.empty(),"mixed input kept the triggers armed");
    sample();
    sample(0,{},1);
    require(aim.matches(*state,*person),"neutral did not restore aiming");
    sample(lb,{1,0},1,1);
    require(wheel.open() && !aligning && aim.id.empty() && !attack,"wheel failed to cancel a pending shot");
    sample(lb|rb,{1,0},1,1);
    sample(lb,{1,0},1,1);
    sample(0,{1,0},1,1);
    sample(0,{1,0},1,1);
    require(tool==Tool::Pistol && !wheel.open() && !attack && aim.id.empty() &&
            floor->level.objects.size()==before,"a held selection crossed a page or fired");
    sample();
    sample(lb,{1,0});
    sample(lb|east,{1,0});
    sample();
    require(!wheel.open() && tool==Tool::Pistol,"B committed the wheel");
    sample(lb,{1,0});
    readController({},true);
    require(pad.cancelled && !wheel.open() && tool==Tool::Pistol,"disconnect committed the wheel");
    sample();
    sample(lb,{1,0});
    readController(samples,false);
    sample(lb,{1,0},1,1);
    sample();
    require(!wheel.open() && tool==Tool::Pistol && !attack,"focus change leaked a held input");
    sample(lb,{1,0});
    sample(0,{0,-1});
    require(tool==Tool::Door,"release changed the visible choice");
    sample(0,{0,-1});
    require(std::abs(Vector4DotProduct(original.rot,player.eye().rot))>.99999f,"wheel moved the camera");
    sample();
    sample(rb);
    require(portalMode,"RB did not select portals");
    sample();
    sample(rb);
    require(!portalMode,"RB did not restore doors");
    sample();
    sample(lb|left);
    sample(lb,{1,-1});
    sample();
    sample();
    require(thirdPerson,"the camera shortcut did not apply exactly once");
    choose({WheelAction::Camera});
    sample(padBit(B::View));
    require(menu.page()==Page::Dispatch,"View did not open Dispatch");
    menu.close();
    resetInput();
    sample();
    sample(padBit(B::Start));
    require(menu.page()==Page::Settings,"Start did not open Settings");
    menu.close();
    resetInput();
    sample();
    sample(lb,{.46f,-.89f});
    sample();
    require(tool==Tool::Pistol && !aim.interrupted && !attack,"equipping the pistol fired it");
    sample();
    cooldown=0;
    sample(0,{},1);
    require(target()==person && aim.matches(*state,*person) && aligning,"fresh LT acquired the wrong execution");
    prepareFrame(0);
    sample(0,{},1,1);
    require(aim.interrupted,"RT did not interrupt the aimed training execution");
}

void Game::scenario() {
    if (!state->training || !options.training || options.scenario!="workday")
        throw std::runtime_error("Unknown training scenario. Use --scenario=workday.");
    if (scenarioDeadline==0) scenarioDeadline=clock+12;
    if (clock>scenarioDeadline) throw std::runtime_error("Training scenario stalled at action "+std::to_string(scenarioStep));
    auto advance=[&] { ++scenarioStep; scenarioDeadline=clock+12; };
    auto press=[&](int key) {
        // raylib's replay format uses 2 for key down and 1 for key up.
        PlayAutomationEvent({0,2,{key}});
        input(0);
        PlayAutomationEvent({0,1,{key}});
    };
    auto expect=[](bool pass,const char *reason) {
        if (!pass) throw std::runtime_error(string("Training scenario: ")+reason);
    };
    auto &level=floor->level;
    auto leader=std::ranges::find(level.stations,"ses_training01",&Station::id);
    constexpr float tick=1.f/120;
    auto tickGame=[&] {
        clock+=tick;
        simulate(tick);
    };
    auto confirmHit=[&](int index) {
        const auto &damage=floor->staff[index].damage;
        expect(floor->physics.fallen(index) && damage.active(),"person contact did not topple and damage the employee");
        expect(hitMarker.started==clock && hitMarker.opacity(clock)==1 &&
               hitMarker.head==std::ranges::any_of(damage.openings(),[](const auto &hole) { return hole.bone==Head; }),
               "hit confirmation did not match the contact");
    };
    auto returnToDesk=[&](int index) {
        const auto &employee=floor->staff[index];
        player.warp(level.spawn);
        for (int i=0;i<720 && floor->physics.fallen(index);++i) tickGame();
        expect(employee.recovery.has_value(),"employee did not start getting up");
        for (int i=0;i<240 && employee.recovery;++i) tickGame();
        expect(!employee.recovery && employee.stand==1 &&
               employee.bones[Head].pos.y>level.stations[index].seat.pos.y+1.25f,
               "employee did not stand up");
        auto seatedAtDesk=[&] {
            return employee.route==WalkPhase::Desk && employee.chairHome && employee.typing();
        };
        for (int i=0;i<1200 && !seatedAtDesk();++i) tickGame();
        expect(seatedAtDesk() && !floor->physics.fallen(index) && !employee.damage.active(),
               "employee did not return to work");
        expect(hitMarker.opacity(clock)==0,"hit confirmation stayed visible");
    };
    auto aimAt=[&](int i) {
        const auto &station=level.stations[i];
        auto point=floor->staff[i].bones[Chest].pos;
        for (V local: {V{.73f,1.37f,.54f},V{-.84f,1.41f,.47f},V{0,1.43f,.89f}}) {
            player.warp(lookAt(station.seat.point(local),point));
            look();
            if (hit.kind==HitKind::Person && hit.index==i) return true;
        }
        return false;
    };
    if (arriving) return;
    auto liftButton=[&](string key) {
        const auto id=lift::prefix(car.deck)+key;
        auto button=std::ranges::find(level.objects,id,&Entity::key);
        expect(button!=level.objects.end(),"missing cabin control");
        player.warp(lookAt(player.eye().pos,button->bounds.pose.pos));
        look();
        const auto target=touchTarget();
        expect(target.use && target.object==button-level.objects.begin(),"cannot reach cabin control");
        fingers.actionTarget=target;
        fingers.buttons[int(TouchAction::Use)].pressed=true;
        touchAction();
        fingers={};
    };
    switch (scenarioStep) {
        case 0: {
            expect(leader!=level.stations.end(),"missing initial office");
            expect(teleportStart<0,"training started with a teleport");
            const auto &g=floor->grumbo;
            expect(g.index==int(level.stations.size()),"Grumbo replaced a workstation");
            player.warp(lookAt(g.feet+V{-.55f,1.37f,1.26f},floor->staff[g.index].bones[Chest].pos));
            look();
            expect(targetingGrumbo() && !target() && !current(),"Grumbo selected a session");
            use();
            expect(g.pranks==1 && menu.page()==Page::Closed,"Grumbo did not answer back");
            const int walker=int(floor->stationIndex.at("ses_training14"));
            const auto &desk=level.stations[walker];
            const auto *person=state->find(desk.id);
            auto &worker=floor->staff[walker];
            auto seatedWorker=std::move(worker);
            worker={};
            worker.sizes=seatedWorker.sizes;
            worker.route=WalkPhase::Aisle;
            worker.offset={.79f,0,1.42f};
            worker.bones=animate(*person,desk.seat.at(worker.offset,ry(PI)),time,1,0,0,.24f,1);
            floor->physics.staff(walker,worker.bones,worker.sizes);
            player.warp(lookAt(desk.seat.point({.79f,1.58f,2.52f}),worker.bones[Chest].pos));
            look();
            const auto walkerTarget=touchTarget();
            expect(target()==person && walkerTarget.person==walker && walkerTarget.use &&
                   walkerTarget.session==person->id,"lost the walking employee");
            fingers.actionTarget=walkerTarget;
            fingers.prompt=PromptAction::Inspect;
            ++fingers.actionTarget.run;
            touchAction();
            expect(menu.page()==Page::Closed && worker.greeting==0,"accepted a stale greeting");
            fingers.actionTarget=walkerTarget;
            touchAction();
            fingers={};
            expect(menu.page()==Page::Inspect && worker.greeting>0,"walking employee did not greet the player");
            menu.close();
            worker=std::move(seatedWorker);
            floor->physics.staff(walker,worker.bones,worker.sizes);
            player.warp(lookAt(g.feet+V{-.55f,1.37f,1.26f},floor->staff[g.index].bones[Chest].pos));
            look();
            loadedNote="Keep this note.";
            expect(floor->safety->days(builder.unixSeconds())==127,"missing training safety record");
            strike();
            expect(floor->safety->days(builder.unixSeconds())==0,"strike did not reset the safety board");
            expect(floor->physics.fallen(g.index) && loadedNote=="Keep this note.","Grumbo took a prepared note");
            equip(Tool::Coffee);
            cooldown=0;
            primary();
            expect(g.hurry>10 && menu.page()==Page::Closed,"coffee started a session");
            auto count=level.objects.size();
            spawn("Cardboard box",level.spawn.at({0,-.34f,-1.92f}));
            expect(level.objects.size()==count+1,"cannot place a prop");
            scenarioID=level.objects.back().key;
            player.warp(lookAt(level.spawn.pos,level.objects.back().bounds.pose.pos));
            look();
            expect(hit.kind==HitKind::Object && size_t(hit.index)==count,"prop is not under the crosshair");
            equip(Tool::Cannon);
            cooldown=0;
            prepareFrame(0);
            primary();
            const auto before=attack;
            attack=.26f;
            const auto priorHit=hitMarker.started;
            clock+=.47;
            advanceSandbox(.47f,before);
            expect(hitMarker.started==priorHit,"box contact confirmed a person hit");
            const auto box=floor->physics.object(count);
            floor->physics.step(1.f/120);
            const float movement=Vector3Distance(box.pos,floor->physics.object(count).pos);
            expect(movement>.06f && movement<.16f,"pressure wave missed the box or stacked impulses");
            pressureWave={};
            floor->physics.moveObject(count,box);
            player.warp(lookAt(level.spawn.pos,box.pos));
            look();
            equip(Tool::Grab);
            cooldown=0;
            primary();
            expect(floor->physics.holding(),"physics gun did not pick up a box");
            release(true);
            expect(!floor->physics.holding(),"physics gun did not release a box");
            expect(aimAt(int(leader-level.stations.begin())),"cannot select seated employee");
            equip(Tool::Hands);
            loadedNote="Check the east wing as well.";
            strike();
            expect(loadedNote.empty(),"note was not delivered");
            service->advanceWorkday(1);
            advance();
            break;
        }
        case 1: {
            auto p=state->find("ses_training01");
            if (!p || p->transcript.find("east wing")==string::npos) return;
            expect(leader!=level.stations.end() && aimAt(int(leader-level.stations.begin())),"employee left before the shot");
            loadedNote="Keep the sandbox local.";
            const int worker=hit.index;
            for (Tool weapon:{Tool::Shotgun,Tool::Cannon}) {
                equip(weapon);
                cooldown=0;
                aligning=true;
                aim={p->id,state->epoch,p->run};
                prepareFrame(0);
                expect(hitMarker.opacity(clock)==0,"previous hit still visible before firing");
                primary();
                if (weapon==Tool::Cannon) {
                    expect(!pressureWave.active && !floor->physics.fallen(worker) && hitMarker.opacity(clock)==0,
                           "cannon skipped its charge or confirmed a hit before firing");
                    for (int i=0;i<120 && !floor->physics.fallen(worker);++i) {
                        tickGame();
                        if (!floor->physics.fallen(worker))
                            expect(hitMarker.opacity(clock)==0,"pressure wave confirmed a hit before contact");
                    }
                    expect(pressureWave.swept>0,"cannon hit the employee before the wave arrived");
                }
                confirmHit(worker);
                for (int i=0;i<18;++i) tickGame();
                expect(hitMarker.opacity(clock)>0 && hitMarker.opacity(clock)<1,"hit confirmation did not fade");
                for (int i=0;i<12;++i) tickGame();
                expect(hitMarker.opacity(clock)==0,"hit confirmation did not expire");
                expect(!aim.interrupted && p->running && loadedNote=="Keep the sandbox local.",
                       "sandbox trigger used a session action");
                returnToDesk(worker);
                expect(aimAt(worker),"lost the employee after a sandbox hit");
            }
            loadedNote.clear();
            equip(Tool::Pistol);
            prepareFrame(0);
            shoot();
            confirmHit(worker);
            expect(!aim.interrupted && p->running,"a cosmetic impact interrupted work");
            const int index=hit.index;
            auto &physics=floor->physics;
            auto &employee=floor->staff[index];
            equip(Tool::Grab);
            cooldown=0;
            primary();
            expect(physics.holding() && slotHeld==index,"cannot grab fallen employee");
            use();
            expect(repairTarget<0 && !interaction().revive,"repair accepted a held employee");
            release(false);
            expect(interaction().revive,"missing repair action after release");
            use();
            expect(repairTarget==index && repairTime==0,"paddles did not start charging");

            const int chair=leader->chair;
            expect(chair>=0 && physics.present(chair),"missing task chair");
            const Pose home=floor->objects[chair].home;
            physics.moveObject(chair,home.at({0,.12f,1.35f},rz(.42f)));
            player.warp(level.spawn);
            look();
            for (int i=0;i<120 && repairTime+tick<defibrillatorShock;++i) step({},tick);
            expect(repairTarget==index && repairTime<defibrillatorShock && physics.fallen(index) &&
                   employee.damage.active() && Vector3Distance(physics.object(chair).pos,home.pos)>.5f,
                   "employee or chair recovered before contact");
            const auto fallen=physics.pose(index);
            step({},tick);
            expect(repairTarget==index && repairTime>=defibrillatorShock && !physics.fallen(index) &&
                   employee.recovery && !employee.damage.active(),"shock did not repair the original employee");
            for (int bone=0;bone<BoneCount;++bone) {
                const auto &start=employee.recovery->fallen[bone];
                expect(Vector3Distance(start.pos,fallen[bone].pos)<.0001f &&
                       std::abs(Vector4DotProduct(start.rot,fallen[bone].rot))>.99999f,
                       "shock lost a physical bone transform");
            }
            returnToDesk(index);
            const Pose restored=physics.object(chair);
            expect(floor->objects[chair].changed && Vector3Distance(restored.pos,home.pos)<.01f &&
                   std::abs(Vector4DotProduct(restored.rot,home.rot))>.9999f,"recovery did not restore the task chair");
            expect(focus==p->id && menu.page()==Page::Closed,"repair changed the selection");
            advance();
            break;
        }
        case 2: {
            if (repairTarget>=0) return;
            expect(repairTime>=defibrillatorDuration,"paddles disappeared during recovery");
            equip(Tool::Pistol);
            expect(leader!=level.stations.end() && aimAt(int(leader-level.stations.begin())),"cannot select recovered employee");
            auto p=target();
            expect(p && p->running,"wrong execution selected");
            testController();
            confirmHit(hit.index);
            expect(aim.interrupted,"aimed pistol contact did not request an interruption");
            advance();
            break;
        }
        case 3: {
            auto p=state->find("ses_training01");
            if (!p || p->running) return;
            expect(p->duty==Duty::Interrupted,"interruption did not reach the training service");
            expect(leader!=level.stations.end() && aimAt(int(leader-level.stations.begin())),"lost fallen employee");
            use();
            expect(repairTarget==hit.index,"cannot start repair before travel");
            visit("ses_training07");
            advance();
            break;
        }
        case 4:
            if (focus!="ses_training07") return;
            expect(level.floor==1,"elevator took the player to the wrong floor");
            expect(floor->safety->days(builder.unixSeconds())==0,"floor change lost the safety record");
            expect(repairTarget<0,"repair followed the player to another floor");
            back();
            advance();
            break;
        case 5: {
            if (focus!="ses_training01") return;
            expect(std::ranges::find(level.objects,scenarioID,&Entity::key)!=level.objects.end(),"return lost the prop");
            const auto pane=std::ranges::find(level.objects,Use::Glass,&Entity::use);
            expect(pane!=level.objects.end(),"no breakable glass");
            auto index=int(pane-level.objects.begin());
            breakGlass(index,pane->bounds.pose.pos,up);
            expect(!floor->physics.present(index),"glass remained solid");
            auto door=std::ranges::find(level.objects,Use::Door,&Entity::use);
            expect(door!=level.objects.end(),"missing stall door");
            auto pose=door->bounds.pose;
            player.warp(gaze(pose,{0,0,-.81f},{}));
            look();
            expect(hit.kind==HitKind::Object && hit.index==door-level.objects.begin(),"stall door is not usable");
            use();
            expect(floor->objects[hit.index].switched,"stall door did not open");
            save();
            advance();
            break;
        }
        case 6: {
            int screens=0;
            for (const auto &panel:level.screens) {
                if (panel.person!="ses_training01" || (panel.content!=Display::Desk && panel.content!=Display::Work)) continue;
                player.warp(panel.pose.at({0,0,.32f}));
                look();
                expect(hit.kind==HitKind::Object && level.objects[hit.index].use==Use::Screen &&
                       target()==state->find(panel.person),"screen belongs to the wrong employee");
                use();
                expect(menu.page()==Page::Inspect,"screen did not open its inspector");
                menu.close();
                ++screens;
            }
            expect(screens==2,"workstation must have two usable screens");
            auto suite=std::ranges::find(level.suites,"ses_training01",&Suite::id);
            expect(suite!=level.suites.end(),"missing the lead's suite");
            player.warp(gaze(suite->entry,{-3.85f,1.62f,-6.12f},{-5.97f,1.22f,-6.12f}));
            look();
            expect(hit.kind==HitKind::Wall,"cannot select the office wall");
            equip(Tool::Baton);
            expect(!approved && hit.distance<2.2f,"cannot reach wall with refusal stamp");
            auto marks=effects.count();
            strike();
            expect(effects.count()==marks+1 && menu.page()==Page::Closed,"missing refusal mark");
            secondary();
            expect(!approved,"stamp changed during a strike");
            for (int i=0;i<60 && attack>0;++i) simulate(1.f/120.f);
            secondary();
            expect(approved,"stamp did not switch to approval");
            look();
            marks=effects.count();
            strike();
            expect(effects.count()==marks+1 && approved && menu.page()==Page::Closed,"missing approval mark");
            const auto *remote=state->find("ses_training30");
            expect(remote && remote->projectID!=level.projectID,"missing the remote department");
            service->submit(Command::forPerson("pin",*state,*remote,"2"));
            equip(Tool::Door);
            doorTarget=remote->id;
            size_t before=level.objects.size();
            cooldown=0;
            primary();
            expect(level.objects.size()==before+1 && level.objects.back().use==Use::Shortcut,"door gun failed");
            press(KEY_P);
            expect(portalMode,"P did not select portal printing");
            player.warp(atriumPrint);
            look();
            primary();
            expect(portals.gates.ends[0].placed() && !portals.gates.active(),"the first label needs a partner");
            player.warp(labPrint);
            look();
            secondary();
            expect(portals.gates.linked(0) && doorTarget==remote->id,"B changed the express door destination");
            const auto prior=portals.gates.ends[0].pose.pos;
            primary();
            expect(Vector3Distance(prior,portals.gates.ends[0].pose.pos)<.001f,"overlap moved A");
            const auto count=level.objects.size();
            press(KEY_P);
            primary();
            expect(!portalMode && level.objects.size()==count,"an express door covered a portal");
            save();
            requestFloor("ses_training01",true);
            advance();
            break;
        }
        case 7: {
            if (clock==lastTravel || arriving || state->pins[1]!="ses_training30") return;
            expect(teleportStart<0,"the floor rebuild started a teleport");
            expect(portals.gates.linked(0),"the same visit lost its portal pair");
            const auto entry=portals.gates.ends[0],exit=portals.gates.ends[1];
            player.warp(entry.pose.at({0,.4f,1.35f}));
            equip(Tool::Hands);
            for (int n=0;n<115 && player.eye().pos.z<30;++n) step({.forward=1},1.f/120);
            expect(player.eye().pos.z>84 && exit.distance(player.eye().pos)>=0 && player.speed()>1,
                   "the printed opening did not carry the walker into the lab");
            equip(Tool::Door);
            press(KEY_P);
            press(KEY_X);
            expect(portals.gates.active(),"the pair closed on a player in the threshold");
            for (int n=0;n<30 && exit.distance(player.eye().pos)<.41f;++n) step({.forward=1},1.f/120);
            press(KEY_X);
            expect(!portals.gates.labelled(),"X did not clear the pair");
            player.warp(labPrint);
            look();
            cooldown=0;
            primary();
            expect(portals.gates.labelled(),"the maker could not print a replacement");
            press(KEY_P);
            auto door=std::ranges::find(level.objects,Use::Shortcut,&Entity::use);
            expect(door!=level.objects.end() && door->person==state->pins[1],"rebuilding the floor lost the express door");
            auto box=std::ranges::find(level.objects,scenarioID,&Entity::key);
            expect(box!=level.objects.end() && floor->physics.present(int(box-level.objects.begin())),"rebuilding lost the box");
            auto pane=std::ranges::find(level.objects,Use::Glass,&Entity::use);
            expect(pane!=level.objects.end() && !floor->physics.present(int(pane-level.objects.begin())),"broken pane came back");
            auto pos=door->bounds.pose;
            auto near=gaze(pos,{.102f,.418f,.43f},{0,.28f,0});
            auto far=gaze(pos,{.102f,.418f,1.18f},{0,.28f,0});
            player.warp(near);
            look();
            expect(hit.kind==HitKind::Object && hit.index==door-level.objects.begin(),"cannot aim at the express door");
            auto &prop=floor->objects[hit.index];
            tickObjects(.01f);
            expect(!prop.switched && passage.index<0,"closed door activated");
            fingers.actionTarget=touchTarget();
            fingers.buttons[unsigned(TouchAction::Use)].pressed=true;
            touchAction();
            fingers={};
            tickObjects(.25f);
            expect(prop.switched && prop.time>0 && prop.time<1,"door did not fold");
            use();
            tickObjects(.3f);
            expect(!prop.switched && !prop.time && passage.index<0,"reversing left the door open");
            use();
            tickObjects(.6f);
            tickObjects(.01f);
            expect(prop.time==1 && passage.request.empty(),"opening under a stationary player fired");
            auto stale=*state->find(prop.target);
            ++stale.slot;
            expect(!passage.matches(&stale) && !passage.matches(nullptr),"stale shortcut binding");
            auto saved=floor->save();
            auto placed=std::ranges::find(saved.changes,door->key,&Change::key);
            expect(placed!=saved.changes.end() && !placed->switched,"saved an open shortcut");
            use();
            tickObjects(.6f);
            player.warp(far);
            look();
            press(KEY_E);
            tickObjects(.6f);
            player.warp(near);
            tickObjects(.01f);
            expect(!passage.request.empty(),"no visit to cancel");
            back();
            expect(passage.index<0 && !prop.time,"back did not cancel the pending visit");
            player.warp(far);
            look();
            use();
            tickObjects(.6f);
            for (int i=0;i<120 && passage.request.empty();++i) {
                player.step(floor->physics,Motion{.forward=1},1.f/120);
                tickObjects(1.f/120);
            }
            scenarioOrigin=player.eye();
            expect(!passage.request.empty(),"walking through the open door did not request travel");
            const auto sent=passageSerial;
            tickObjects(.01f);
            expect(passageSerial==sent,"standing in the threshold repeated the visit");
            advance();
            break;
        }
        case 8:
            if (focus!="ses_training30") return;
            expect(level.projectID==state->find(focus)->projectID,"door took the player to the wrong department");
            expect(teleportStart==clock,"the express door did not start a teleport on arrival");
            expect(!portals.gates.labelled(),"temporary portals survived a change of floor");
            back();
            advance();
            break;
        case 9: {
            if (focus!="ses_training01") return;
            expect(teleportStart==clock,"return travel did not start a teleport on arrival");
            expect(Vector3Distance(player.eye().pos,scenarioOrigin.pos)<.034f &&
                   std::abs(Vector4DotProduct(player.eye().rot,scenarioOrigin.rot))>.9999f,"return lost position or view");
            look();
            expect(hit.kind==HitKind::Object && level.objects[hit.index].use==Use::Shortcut,
                   "return did not face the door");
            int index=hit.index;
            expect(passage.index<0 && !floor->objects[index].time,"return left the express door armed");
            use();
            tickObjects(.22f);
            secondary();
            expect(!floor->physics.present(index) && passage.index<0,"door gun did not remove the shortcut");
            save();
            advance();
            break;
        }
        case 10: {
            auto &physics=floor->physics;
            const Pose destination{level.spawn.pos,compose(ry(.62f),rx(-.27f))};
            const Pose chairAt{destination.pos-up*1.10f};
            const Pose exit=lookAt(destination.pos+V{1.25f,0,0},chairAt.point({0,-.081f,-.009f}));
            auto close=[](Pose a,Pose b) {
                return Vector3Distance(a.pos,b.pos)<.002f &&
                       std::abs(Vector4DotProduct(a.rot,b.rot))>.9999f;
            };
            const auto eyeHeight=level.spawn.pos.y;
            auto clear=[&](V eye) {
                return physics.standing({eye.x,eye.y-eyeHeight,eye.z},1.77f,.29f).has_value();
            };
            auto recovered=[&](Pose blocked,const char *reason) {
                const Pose eye=player.eye();
                const float distance=Vector3Distance(eye.pos,blocked.pos);
                expect(!player.flying() && !seated && distance>.20f && distance<2.f &&
                       clear(eye.pos) && std::abs(Vector4DotProduct(eye.rot,blocked.rot))>.9999f,reason);
            };

            jump(destination);
            expect(close(player.eye(),destination),"clear destination changed the view");
            expect(teleportStart==clock,"the jump and the scan did not start together");
            remember();
            jump(exit);
            const int chair=int(level.objects.size());
            spawn("Office chair",chairAt);
            expect(physics.present(chair) && !clear(destination.pos),"chair did not block the atrium");
            back();
            recovered(destination,"return did not recover from a blocked position");
            landmark(0);
            recovered(level.spawn,"atrium jump did not recover from a blocked position");
            expect(close(physics.object(chair),chairAt),"travel moved the chair");

            jump(exit);
            look();
            expect(hit.kind==HitKind::Object && hit.index==chair,"cannot aim at the visitor chair");
            use();
            expect(seated,"cannot sit in the visitor chair");
            remember();
            const Pose movedChair{exit.pos-up*1.10f};
            physics.moveObject(chair,movedChair);
            expect(!clear(exit.pos),"chair did not block the seat exit");
            const Pose dismount{exit.pos,player.eye().rot};
            use();
            recovered(dismount,"standing did not recover from a blocked seat exit");
            jump(destination);
            back();
            recovered(exit,"seated history did not recover the standing view");
            expect(close(physics.object(chair),movedChair),"standing or returning moved the chair");

            jump(exit,true);
            expect(player.flying() && close(player.eye(),exit),"noclip changed an explicit destination");
            remember();
            jump(destination);
            back();
            expect(player.flying() && close(player.eye(),exit),"return lost the explicit noclip view");
            press(KEY_V);
            recovered(exit,"switching off noclip did not recover from a blocked position");
            jump({exit.pos+up*8.f,exit.rot},true);
            press(KEY_V);
            expect(!player.flying() && close(player.eye(),{level.spawn.pos,exit.rot}),
                   "switching off noclip did not return an unsupported view to the atrium");
            expect(close(physics.object(chair),movedChair),"switching off noclip moved the chair");
            remove(chair);
            save();
            advance();
            break;
        }
        case 11: {
            press(KEY_F6);
            auto throne=std::ranges::find(level.objects,Use::Throne,&Entity::use);
            expect(throne!=level.objects.end() && Vector3Distance(player.eye().pos,throne->bounds.pose.pos)<8.f,
                   "the shortcut did not reach the executive office");
            player.warp(gaze(throne->bounds.pose,{1.45f,1,0},{}));
            look();
            expect(hit.kind==HitKind::Object && hit.index==throne-level.objects.begin(),"cannot select throne");
            press(KEY_F5);
            look();
            expect(thirdPerson && hit.kind==HitKind::Object && hit.index==throne-level.objects.begin(),
                   "third person changed the interaction ray");
            press(KEY_F5);
            expect(!thirdPerson,"cannot return to first person");
            expect(teleportStart==clock,"the executive shortcut did not start a teleport");
            use();
            expect(seated && seatIndex==hit.index && frame.wall.count()>1,"cannot browse the wall from the throne");
            advance();
            break;
        }
        case 12:
        case 13: {
            constexpr int slot=7;
            if (deskMoving) return;
            if (scenarioStep==12) {
                for (int i=0;i<Desk::count;++i)
                    if (renderer->painted(*floor,i)!=frame.wall[i].assignment) return;
                press(KEY_M);
                expect(arranging,"cannot arrange the desk");
                const View view{frame.eye,frame.fov,float(GetScreenWidth())/GetScreenHeight()};
                auto point=[&](int i) {
                    return GetWorldToScreen(level.screens[level.firstMonitor+i].pose.pos,view.camera);
                };
                auto tap=[&](int i) {
                    const auto p=point(i);
                    deskTap.update(1,1,p.x,p.y);
                    deskAction();
                    deskTap.update(0,1,0,0);
                    deskAction();
                };
                deskTap.update(0,1,0,0);
                for (int i=0;i<Desk::count;++i) {
                    tap(i);
                    expect(selectedMount==i,"pointer missed a monitor");
                    tap(i);
                    expect(selectedMount<0,"cannot deselect a monitor");
                }
                tap(0);
                tap(14);
                expect(prefs.desk.mounts[0].feed==14 && prefs.desk.mounts[14].feed==0,"feed swap failed");
                const auto p=point(1);
                deskTap.update(1,1,p.x,p.y);
                deskAction();
                turnPage(1);
                deskTap.update(0,1,0,0);
                deskAction();
                expect(selectedMount<0,"held pointer followed a page change");
                turnPage(-1);
                arrange(false);
                prefs.desk.adjust(slot,2,-2,Desk::travel);
                prefs.desk.height=Desk::rise;
                deskMoving=true;
                advance();
                return;
            }
            expect(std::abs(player.eye().pos.y-2.21f)<.001f &&
                   std::abs(floor->physics.object(seatIndex).pos.y-1.42f)<.001f,"throne lost eye height");
            auto screen=std::ranges::find_if(level.objects,[](const Entity &e) {
                return e.use==Use::Command && e.value==slot;
            });
            expect(screen!=level.objects.end(),"missing centre command screen");
            player.warp(lookAt(player.eye().pos,screen->bounds.pose.pos));
            look();
            expect(seated && hit.kind==HitKind::Object && hit.index==screen-level.objects.begin(),
                   "cannot see command screen from throne");
            const size_t row=(frame.wall.number()-1)*CommandWall::size+slot;
            expect(row<state->order.size(),"wrong command page");
            if (!target()) return;
            expect(target()->id==state->order[row],"command screen selected the wrong employee");
            use();
            expect(menu.page()==Page::Inspect && seated,"command screen did not open inspector from throne");
            menu.close();
            if (frame.wall.number()==1) {
                press(KEY_PAGE_DOWN);
                expect(frame.wall.number()==2,"cannot turn the monitor page");
                expect(!target() && !interaction().use,"stale screen selected a new employee");
                use();
                expect(menu.page()==Page::Closed && seated,"stale screen opened inspector or left throne");
                return;
            } else {
                unseat();
                executive(false);
                expect(!seated && player.eye().pos.z<26,"cannot return from executive office");
            }
            advance();
            break;
        }
        case 14: {
            equip(Tool::Coffee);
            player.warp(lookAt({1.57f,1.62f,10.02f},{.44f,.56f,8.33f}));
            cup.refill();
            constexpr float dt=1.f/60;
            auto animate=[&] { simulate(dt); prepareFrame(dt); };
            for (int i=0;i<36;++i) animate();
            expect(frame.drops.empty(),"looking down tipped the mug while equipping it");
            look();
            const auto full=cup.surface().z;
            primary();
            expect(attack>0 && menu.page()==Page::Closed,"the player did not start drinking");
            for (int i=0;i<126;++i) {
                animate();
                expect(frame.drops.empty(),"a steady sip spilled coffee");
            }
            expect(attack==0 && coffee>10 && cup.surface().z<full,"the swallow missed its boost or liquid change");
            cup.refill();
            effects.reset();
            expect(player.grounded(),"not standing before jumping with a mug");
            step({.jump=true},dt);
            prepareFrame(dt);
            expect(!frame.drops.empty() && cup.surface().z<full,"jump did not spill the coffee");
            for (int i=0;i<100;++i) animate();
            effects.update(3);
            expect(frame.drops.empty() && effects.count()>0,"the coffee missed the floor");
            effects.update(31);
            expect(effects.count()==0,"coffee stains did not dry");

            equip(Tool::Grab);
            auto &physics=floor->physics;
            int mug=-1;
            for (const auto &desk:level.stations) {
                player.warp(gaze(desk.seat,{-1.32f,1.62f,.34f},{-.352f,.806f,-.657f}));
                look();
                if (hit.kind==HitKind::Object && level.objects[hit.index].use==Use::Coffee &&
                    floor->objects[hit.index].fill>.03f) {
                    mug=hit.index;
                    break;
                }
            }
            expect(mug>=0,"cannot aim at a full desk mug");
            const float initial=floor->objects[mug].fill;
            const auto start=physics.object(mug);
            cooldown=0;
            primary();
            expect(physics.holding() && held.index==mug,"winch missed the desk mug");
            const V axis=rotate(player.eye().rot,{1,0,0});
            physics.turnLoad(rx(0));
            for (int i=0;i<120;++i) {
                reach=std::max(1.05f,reach-.008f);
                step({},tick);
            }
            expect(physics.object(mug).pos.y>start.pos.y+.1f && floor->objects[mug].fill==initial,
                   "winch did not lift the desk mug cleanly");
            bool spilled=false;
            auto tilt=[&](float angle) {
                for (int i=0;i<60;++i) {
                    physics.turnLoad(QuaternionFromAxisAngle(axis,angle/60));
                    step({},tick);
                    spilled|=std::ranges::any_of(cup.drops(),[&](const Drop &drop) { return drop.source==mug; });
                }
            };
            tilt(.85f);
            expect(spilled && rotate(physics.object(mug).rot,up).y<.85f,"turning the desk mug did not pour coffee");
            const float poured=floor->objects[mug].fill;
            tilt(-.85f);
            // Correct the residual tilt from the weight of the mug at the off-centre grip.
            for (int i=0;i<120;++i) {
                const V vertical=rotate(physics.object(mug).rot,up);
                if (vertical.y>=.999f) break;
                physics.turnLoad(QuaternionSlerp(rx(0),QuaternionFromVector3ToVector3(vertical,up),.05f));
                step({},tick);
            }
            expect(rotate(physics.object(mug).rot,up).y>=.999f && poured<initial && floor->objects[mug].fill<=poured,
                   "righting the desk mug did not preserve the lower fill");
            release(false);
            advance();
            break;
        }
        case 15: {
            equip(Tool::Hands);
            const V at=lift::sill(lift::Deck::Staff);
            player.warp(lookAt(at+V{0,1.62f,-1.47f},at+V{1.14f,1.22f,-.21f}));
            look();
            expect(interaction().use && level.objects[hit.index].key=="amenities.lift.call","missing lift call");
            press(KEY_E);
            expect(car.phase==lift::Phase::Opening && menu.page()==Page::Closed,"call did not open the car");
            teleportStart=-1;
            tickLift(1);
            player.warp({player.eye().pos,ry(PI)});
            for (int i=0;i<120 && player.eye().pos.z<at.z+1;++i)
                player.step(floor->physics,{.forward=1},1.f/120);
            expect(lift::inside(player.eye().pos-at),"could not walk into cabin");
            expect(state->landings.size()>=3,"training lift lacks occupied floors");
            liftButton("next");
            expect(car.selected.number==1 && car.selected.project==level.projectID,"selector skipped second floor");
            liftButton("go");
            tickLift(.31f);
            expect(car.phase==lift::Phase::Closing && car.aperture<1,"doors did not close");
            const auto obsolete=ticket;
            liftButton("open");
            expect(car.phase==lift::Phase::Opening && ticket!=obsolete,"door reversal kept the old load");
            auto late=std::make_unique<Prepared>();
            late->ticket=obsolete;
            receive(std::move(late));
            expect(!landing && level.floor==0,"stale load changed floors");
            tickLift(1);
            liftButton("go");
            const int chair=int(level.objects.size());
            spawn("Office chair",Pose{at+V{0,.54f,0}});
            tickLift(.25f);
            expect(!car.busy() && car.aperture==1,"door closed through a chair");
            remove(chair);
            liftButton("go");
            expect(car.busy(),"second floor request failed");
            scenarioOrigin=player.eye();
            advance();
            break;
        }
        case 16: case 17: case 18: case 19: {
            if (car.busy() || car.phase==lift::Phase::Opening) {
                for (int i=0;i<60 && car.phase!=lift::Phase::Loading && car.phase!=lift::Phase::Open;++i)
                    tickLift(1.f/60);
                return;
            }
            const bool office=scenarioStep==17;
            const auto deck=office ? lift::Deck::Executive : lift::Deck::Staff;
            const V at=lift::sill(deck);
            expect(car.phase==lift::Phase::Open && car.deck==deck && level.floor==(scenarioStep==19 ? 0 : 1)
                   && lift::inside(player.eye().pos-at),"wrong physical lift arrival");
            expect(Vector3Distance(player.eye().pos-at,scenarioOrigin.pos-lift::sill(lift::Deck::Staff))<.035f,
                   "cabin position changed during travel");
            expect(teleportStart<0,"a physical lift ride started a teleport");
            if (scenarioStep==16) liftButton("office");
            if (scenarioStep==17 || scenarioStep==19) {
                player.warp({player.eye().pos});
                for (int i=0;i<120 && player.eye().pos.z>at.z-.92f;++i)
                    player.step(floor->physics,{.forward=1},1.f/120);
                expect(player.eye().pos.z<at.z-.9f,"could not walk out");
                if (office) {
                    player.warp({player.eye().pos,ry(PI)});
                    for (int i=0;i<120 && player.eye().pos.z<at.z+1;++i)
                        player.step(floor->physics,{.forward=1},1.f/120);
                    liftButton("go");
                    scenarioOrigin=player.eye();
                    scenarioOrigin.pos+=lift::sill(lift::Deck::Staff)-at;
                }
            }
            if (scenarioStep==18) {
                liftButton("previous");
                liftButton("go");
            }
            advance();
            break;
        }
        case 20: {
            if (!builder.flushed()) return;
            const int index=int(floor->stationIndex.at("ses_training14"));
            expect(aimAt(index),"cannot reach employee for a slap");
            auto &worker=floor->staff[index];
            equip(Tool::Hands);
            loadedNote.clear();
            combo=2;
            cooldown=0;
            primary();
            expect(worker.balance && !floor->physics.fallen(index),"first slap released the joints");
            for (int i=0;i<25;++i) tickGame();
            expect(worker.balance && worker.balance->guard>.5f && !floor->physics.fallen(index),
                   "employee did not guard the first slap");
            for (int i=0;i<180 && worker.balance;++i) tickGame();
            expect(!worker.balance && !floor->physics.fallen(index),"employee did not recover balance");

            auto &physics=floor->physics;
            const int cartIndex=int(std::ranges::find(level.objects,"amenities.cart",&Entity::key)-level.objects.begin());
            expect(physics.present(cartIndex),"cart missing from atrium");
            auto at=physics.object(cartIndex);
            const int box=int(level.objects.size());
            spawn("Cardboard box",at.at({0,cart::deck+.18f,0}));
            player.warp(gaze(at,{.31f,1.10f,1.29f},cart::bell));
            look();
            expect(interaction().bell,"the red service bell is not selectable");
            use();
            auto &g=floor->grumbo;
            expect(g.cartIndex==cartIndex,"Grumbo did not answer the bell");
            player.warp({{6,1.62f,6}});
            bool pushed=false;
            for (int i=0;i<5000 && g.cartIndex>=0;++i) {
                time+=tick;
                step({},tick);
                pushed|=g.pushingCart;
            }
            const auto sill=lift::sill(lift::Deck::Staff);
            at=physics.object(cartIndex);
            expect(pushed && std::abs(at.pos.x-sill.x)<.28f && std::abs(at.pos.z-sill.z+1.30f)<.24f &&
                   physics.object(box).pos.y>.35f,"cart did not reach the lift with the box");
            for (int i=0;i<320 && Vector3Distance(g.feet,at.pos)<2.2f;++i) {
                time+=tick;
                step({},tick);
            }
            player.warp({sill+V{1,1.62f,-1.45f}});
            liftButton("call");
            tickLift(1);
            at=physics.object(cartIndex);
            player.warp(gaze(at,{0,1.09f,1.47f},cart::handle+V{.24f,0,0}));
            look();
            use();
            expect(floor->pushing==cartIndex,"cannot take the cart handle");
            player.steer(std::remainder(PI-player.heading(),2*PI));
            for (int i=0;i<500 && physics.object(cartIndex).pos.z<sill.z+1.40f;++i) {
                time+=tick;
                step({.forward=1,.walk=physics.object(cartIndex).pos.z>sill.z+.85f},tick);
            }
            for (int i=0;i<75;++i) { time+=tick; step({.crouch=true},tick); }
            expect(floor->pushing==cartIndex && physics.object(cartIndex).pos.z>sill.z+1.35f,
                   "the driver lost the handle at the lift threshold");
            use();
            expect(floor->pushing<0,"the driver kept the handle");
            player.warp({sill+V{-.84f,1.62f,1.28f}});
            liftButton("research");
            expect(car.busy() && freight.load.objects.size()==2,"the loaded cart cannot board the lift");
            tickLift(.32f);
            liftButton("open");
            expect(!car.busy() && freight.load.empty() && physics.present(box),"cancelled ride lost the load");
            tickLift(1);
            scenarioOrigin=physics.object(box);
            scenarioID=level.objects[box].key;
            liftButton("research");
            expect(car.busy(),"the lift refused the second trip");
            advance();
            break;
        }
        case 21: case 22: case 23: {
            if (car.busy() || car.phase==lift::Phase::Opening) {
                for (int i=0;i<90 && car.phase!=lift::Phase::Loading && car.phase!=lift::Phase::Open;++i)
                    tickLift(1.f/60);
                return;
            }
            auto &physics=floor->physics;
            const auto main=lift::sill(lift::Deck::Staff);
            const auto basement=lift::sill(lift::Deck::Research);
            const auto object=[&](const string &key) {
                return int(std::ranges::find(level.objects,key,&Entity::key)-level.objects.begin());
            };
            expect(car.phase==lift::Phase::Open,"no open door at the landing");
            if (scenarioStep==21) {
                const int box=object(scenarioID);
                expect(car.deck==lift::Deck::Research && physics.present(box) &&
                       Vector3Distance(physics.object(box).pos,scenarioOrigin.pos+basement-main)<.08f,
                       "box missed the research landing");
                remove(box);
                testLaboratory();
                player.warp({basement+V{-.84f,1.62f,1.28f}});
                liftButton("go");
                expect(car.busy() && freight.load.objects.size()==2,"the printed duck could not ride upstairs");
            } else if (scenarioStep==22) {
                expect(car.deck==lift::Deck::Staff && level.floor==0,"missed home floor");
                const int duck=object(scenarioID);
                expect(physics.present(duck) && level.objects[duck].model==springDuck &&
                       Vector3Distance(physics.object(duck).pos,main)<2,"the printed duck missed its landing");
                physics.moveObject(duck,{{-7,.35f,12}});
                disturbance(duck);
                // Load the employee lengthwise, then let all eleven bodies settle on the mat.
                const int cartIndex=object("amenities.cart");
                const V centre=main+V{.11f,0,1.26f};
                physics.moveObject(cartIndex,{centre-up*cart::floor});
                const int i=int(floor->stationIndex.at("ses_training14"));
                const auto *person=state->find("ses_training14");
                auto pose=standingPose(*person,{},time);
                const auto hips=pose[Hips].pos;
                const Q lying=rx(-PI*.5f);
                for (auto &part:pose) {
                    part={centre+V{0,cart::deck-cart::floor+.37f,-.1f}+rotate(lying,part.pos-hips),
                          compose(lying,part.rot)};
                }
                auto &rider=floor->staff[i];
                physics.staff(i,pose,rider.sizes);
                physics.topple(i,Hips,{});
                rider.down=1;
                for (int n=0;n<240;++n) { time+=tick; step({},tick); }
                expect(physics.onCart(i) && physics.fallen(i),"passenger stood up on the cart");
                liftButton("next");
                liftButton("go");
                expect(car.busy() && freight.load.people==vector<int>{i},"the lift refused the passenger");
                scenarioOrigin=physics.pose(i)[Chest];
            } else {
                const auto *guest=floor->station("ses_training14");
                expect(level.floor==1 && guest && guest->guest && floor->guests.size()==1,"visitor lost the original session");
                const int i=int(floor->stationIndex.at(guest->id));
                expect(physics.fallen(i) && physics.onCart(i) &&
                       Vector3Distance(physics.pose(i)[Chest].pos,scenarioOrigin.pos)<.08f,
                       "the passenger moved during handover");
                scenarioID=focus;
                const auto *source=state->find(scenarioID);
                expect(source && state->forks.empty(),"missing comparison source");
                floor->bench.cycleGravity();
                auto copy=Command::forPerson("fork",*state,*source,{},"compare");
                copy.option="workday";
                service->submit(std::move(copy));
            }
            advance();
            break;
        }
        case 24: {
            const auto group=state->forks.find(scenarioID);
            if (group==state->forks.end() || group->second.empty()) return;
            const auto &copy=group->second.front();
            if (!floor->station(copy)) return;
            expect(group->second.size()==1 && focus==scenarioID && floor->bench.gravity==.16f,
                   "opening a suite ended the visit or reset the laboratory");
            const auto *guest=floor->station("ses_training14");
            expect(guest && guest->guest && floor->guests.size()==1,"a new suite removed the guest");
            auto &physics=floor->physics;
            const int i=int(floor->stationIndex.at(guest->id));
            expect(physics.fallen(i) && physics.onCart(i) &&
                   Vector3Distance(physics.pose(i)[Chest].pos,scenarioOrigin.pos)<.16f,
                   "the new suite moved the passenger off the cart");
            physics.translatePerson(i,{0,.2f,-4.5f});
            player.warp({lift::sill(lift::Deck::Staff)+V{2.1f,1.62f,-2}});
            for (int n=0;n<900 && (physics.fallen(i) || floor->staff[i].recovery);++n) {
                time+=tick;
                step({},tick);
            }
            expect(!physics.fallen(i) && !floor->staff[i].recovery,"guest could not stand off the cart");
            go("ses_training14",false);
            advance();
            break;
        }
        case 25: {
            const auto *home=floor->station("ses_training14");
            expect(level.floor==0 && home && !home->guest,"the guest did not return home");
            int carts=0;
            for (int i:floor->movable)
                carts+=level.objects[i].use==Use::Cart && floor->physics.present(i);
            expect(!carts,"returning to the source duplicated the cart");
            const auto duck=std::ranges::find(level.objects,springDuck,&Entity::model);
            expect(duck!=level.objects.end() && floor->physics.present(int(duck-level.objects.begin())),
                   "the saved floor lost the printed prototype");
            go(scenarioID,false);
            advance();
            break;
        }
        case 26: {
            expect(level.floor==1 && floor->guests.empty() && !floor->station("ses_training14"),
                   "a guest kept a second office");
            int carts=0;
            for (int i:floor->movable)
                carts+=level.objects[i].use==Use::Cart && floor->physics.present(i);
            expect(carts==2,"reloading the destination lost the delivered cart");
            advance();
            break;
        }
        case 27:
            if (!builder.flushed()) return;
            std::puts("Training workday passed: gamepad, wheel, Grumbo, prop, grab, throw, note, cosmetic impact, repair, chair, "
                      "interrupt, lift, return, glass, washroom, both screens, stamps, pin, saved layout, express door, "
                      "return view, safe arrivals, throne, monitor arms, sip and spill, passenger lift round trip, "
                      "balance, cart delivery, visiting employee, R&D, fork room, office games and Caster Cup.");
            quit=true;
            break;
    }
}
} // namespace office
