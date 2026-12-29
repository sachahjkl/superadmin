#include "race.hpp"

namespace office::race {
namespace {

constexpr Color navy = rgb(0x172630), cream = rgb(0xfff7df), gold = rgb(0xffba39);
constexpr Color steel = rgb(0x677780), rubber = rgb(0x303a40);
constexpr Color colors[]{cream, rgb(0x37dfcc), gold, rgb(0xff6945)};
constexpr V forward[]{{0,0,-1},{1,0,0},{0,0,1},{-1,0,0}};
constexpr float halfWidth = 2.9f;

bool inside(V p) {
    return p.x >= 11.2f && p.x <= 32.8f && p.z >= 62.2f && p.z <= 84.8f &&
           p.y >= -.05f && p.y <= 1.15f;
}

// Clip the entire segment against the island. Both endpoints can be on the track.
bool cutsIsland(V a, V b) {
    float enter = 0, leave = 1;
    auto clip = [&](float start, float end, float low, float high) {
        if (start == end) return start >= low && start <= high;
        float first = (low-start)/(end-start), last = (high-start)/(end-start);
        enter = std::max(enter,std::min(first,last));
        leave = std::min(leave,std::max(first,last));
        return enter <= leave;
    };
    return clip(a.x,b.x,17,27) && clip(a.z,b.z,68,79);
}

void hall(Level &level) {
    auto &p = level.fixed;
    level.wall({}, {22,-.1f,73.5f},{22,.2f,23},rgb(0x545e62),Finish::Concrete);
    level.wall({}, {22,5.3f,73.5f},{22,.2f,23},rgb(0xdce1df),Finish::Ceiling);
    for (float z : {62.1f,84.9f})
        level.wall({}, {22,2.6f,z},{22,5.2f,.2f},cream);
    level.wall({}, {32.9f,2.6f,73.5f},{.2f,5.2f,22.6f},cream);

    for (Pose wall : {Pose{{22,0,62.22f}}, Pose{{32.78f,0,73.5f},ry(-PI/2)},
                      Pose{{22,0,84.78f},ry(PI)}}) {
        p.box(wall.point({0,1.52f,0}),{21.6f,1.06f,.035f},navy,Finish::Enamel,0,wall.rot);
        for (float end : {-8.f,8.f}) for (int j=-1;j<=1;++j) for (float side : {-1.f,1.f}) {
            Pose stripe = wall.at({end+j*.52f,1.52f+side*.22f,.03f},rz(side*.63f));
            p.box(stripe.pos,{.21f,.55f,.025f},gold,Finish::Tape,0,stripe.rot);
        }
    }

    for (float x : {14.1f,22.f,29.9f}) {
        p.box({x,5.03f,73.5f},{.24f,.32f,22.6f},steel,Finish::Metal);
        for (float z : {65.1f,73.5f,81.9f}) {
            if (x==22 && z==73.5f) continue;
            p.box({x,4.84f,z},{.45f,.08f,3.8f},cream,Finish::Light);
            level.lights.push_back({{x,4.65f,z},rgb(0xfff6df),7,.78f});
        }
    }

    auto rail = [&](Pose base, float length) {
        level.wall(base,{0,.32f,0},{length,.64f,.18f},rubber,Finish::Rubber);
        p.box(base.point({0,.58f,0}),{length,.085f,.19f},gold,Finish::Tape,0,base.rot);
        p.box(base.point({0,.004f,.36f}),{length,.008f,.09f},cream,Finish::Tape,0,base.rot);
    };
    rail({{22,0,62.3f}},21.6f);
    rail({{22,0,84.7f},ry(PI)},21.6f);
    rail({{32.7f,0,73.5f},ry(-PI/2)},22.2f);
    rail({{11.3f,0,69.2f},ry(PI/2)},13.6f);
    rail({{11.3f,0,82.3f},ry(PI/2)},4.6f);
    rail({{22,0,68.09f},ry(PI)},10);
    rail({{22,0,78.91f}},10);
    for (float side : {-1.f,1.f})
        rail({{22+side*4.91f,0,73.5f},ry(side*PI/2)},10.64f);

    for (float x : {14.1f,29.9f}) for (float z : {65.1f,81.9f}) {
        const float turn = x<22 ? (z<73 ? -1.f : 1.f) : (z<73 ? -3.f : 3.f);
        Pose bend{{x,0,z},ry(turn*PI/4)};
        for (float row : {-.55f,.55f}) for (float side : {-1.f,1.f}) {
            auto arrow = bend.at({side*.41f,.006f,row},ry(side*PI/4));
            p.box(arrow.pos,{.22f,.01f,1.17f},gold,Finish::Tape,0,arrow.rot);
        }
    }
}

void gate(Level &level, int i) {
    Pose frame{{gates[i].x,0,gates[i].z},ry(-i*PI/2)};
    auto &p = level.fixed;
    for (float side : {-1.f,1.f}) {
        const float x = side*(halfWidth-.17f);
        level.wall(frame,{x,1.55f,0},{.22f,3.1f,.32f},navy,Finish::Metal);
        for (float face : {-.17f,.17f})
            p.box(frame.point({x,1.77f,face}),{.12f,2.22f,.03f},colors[i],Finish::Light,0,frame.rot);
    }
    level.wall(frame,{0,3.1f,0},{5.7f,.7f,.34f},navy,Finish::Enamel);
    p.box(frame.point({0,2.78f,0}),{5.7f,.07f,.36f},colors[i],Finish::Light,0,frame.rot);
    const string title = i ? "Gate 0"+std::to_string(i) : "Caster Cup";
    level.signs.push_back({frame.at({0,3.12f,.18f}),{3.6f,.43f},title,colors[i],true,0,{}});
    if (i) {
        p.box(frame.point({0,.009f,0}),{5.25f,.01f,.15f},colors[i],Finish::Tape,0,frame.rot);
    } else {
        for (int j=0;j<14;++j) for (int row=0;row<2;++row)
            p.box(frame.point({(j-6.5f)*.37f,.009f,(row-.5f)*.37f}),
                  {.37f,.01f,.37f},(j+row)%2 ? cream : navy,Finish::Tape);
        for (float side : {-1.f,1.f})
            p.box(frame.point({side*.65f,.005f,3.5f}),{.08f,.01f,1.6f},cream,Finish::Tape);
        p.box(frame.point({0,.005f,4.3f}),{1.38f,.01f,.08f},cream,Finish::Tape);
    }
}

void pit(Level &level) {
    auto &p = level.fixed;
    level.wall({}, {22,.16f,73.5f},{9.6f,.32f,10.6f},steel,Finish::Metal);
    for (float x : {18.f,26.f}) for (float z : {70.f,77.f})
        level.wall({}, {x,1.92f,z},{.2f,3.2f,.2f},navy,Finish::Metal);
    level.wall({}, {22,3.6f,73.5f},{9.6f,.24f,9.3f},gold,Finish::Enamel);
    level.wall({}, {22,2,73.5f},{8.5f,3,.18f},navy,Finish::Enamel);
    p.froment({{22,2.5f,73.61f}},4.5f);

    // Empty grandstand: the entire staff is still at work.
    for (int row=0;row<3;++row) {
        const float y = .62f+row*.43f, z = 76.9f-row*1.08f;
        level.wall({}, {22,(y+.32f)/2,z},{7.4f,y-.32f,1.08f},rubber,Finish::Rubber);
        for (int j=0;j<8;++j) {
            float x = 18.85f+.9f*j;
            Color color = (j+row)%3 ? cream : gold;
            p.box({x,y+.07f,z},{.66f,.14f,.54f},color,Finish::Plastic);
            p.box({x,y+.34f,z-.26f},{.66f,.5f,.09f},color,Finish::Plastic,0,rx(-.14f));
        }
    }

    // Oversized spare casters on the service counter.
    level.wall({}, {22,.83f,70},{6,1.02f,.95f},navy,Finish::Enamel);
    p.box({22,1.38f,70},{6.2f,.08f,1.1f},steel,Finish::Brushed);
    for (float x : {20.f,22.f,24.f}) {
        p.cylinder({x,1.83f,70},.41f,.3f,rubber,Finish::Rubber,rx(PI/2),16);
        p.cylinder({x,1.83f,69.84f},.23f,.04f,gold,Finish::Enamel,rx(PI/2));
        p.box({x,2.14f,69.79f},{.13f,.72f,.08f},steel,Finish::Metal);
        p.box({x,2.48f,69.99f},{.13f,.08f,.48f},steel,Finish::Metal);
    }
    Pose fascia{{17.3f,3.01f,73.5f},ry(-PI/2)};
    level.wall(fascia,{}, {8,.94f,.16f},navy,Finish::Enamel);
    p.froment(fascia.at({2.4f,0,.09f}),2.3f);
    level.signs.push_back({fascia.at({-1.25f,0,.09f}),{4.6f,.45f},"Chair racing",cream,true,0,{}});
    Pose service{{22,3.06f,69},ry(PI)};
    level.wall(service,{}, {7,.84f,.15f},navy,Finish::Enamel);
    level.signs.push_back({service.at({0,.155f,.09f}),{4,.32f},"Pit stop",gold,true,0,{}});
    level.signs.push_back({service.at({0,-.2f,.09f}),{6.5f,.19f},"Five wheels in 30 days",gold,true,0,{}});
}

} // namespace

void build(Level &level) {
    hall(level);
    pit(level);
    for (int i=0;i<gateCount;++i) gate(level,i);
    level.landmarks.push_back({"Chair racing",{{12.4f,1.62f,78.9f},ry(-.84f)}});
    level.add(makeProp("Office chair", "race.chair", {{14.1f,.515f,77.5f}}));
    Entity reset;
    reset.key = "race.reset";
    reset.use = Use::Research;
    reset.value = resetControl;
    reset.label = "Return chair to grid";
    reset.bounds = {{{11.76f,.76f,80.6f},ry(PI/2)}, {.72f,1.52f,.5f}};
    reset.parts.box({},reset.bounds.size,navy,Finish::Enamel);
    reset.parts.box({0,.4f,.26f},{.59f,.38f,.03f},gold,Finish::Enamel);
    reset.parts.mark({{0,.4f,.28f}},{.51f,.13f},"RESET",navy);
    reset.parts.cylinder({0,.08f,.27f},.11f,.07f,colors[1],Finish::Light,rx(PI/2));
    level.add(std::move(reset));
}

void Lap::cancel() {
    running = finished = false;
    elapsed = 0;
    next = 0;
}

Transition Lap::step(V from, V to, float dt) {
    if (!(dt>0) || !inside(from) || !inside(to) || cutsIsland(from,to) ||
        Vector3Distance(from,to) > .25f+20*dt || (running && Vector3DistanceSqr(last,from) > .0001f)) {
        if (!running) return Transition::None;
        cancel();
        return Transition::Cancel;
    }
    last = to;
    const V d = forward[next];
    const float a = Vector3DotProduct(from-gates[next],d);
    const float b = Vector3DotProduct(to-gates[next],d);
    if (a<0 && b>=0) {
        const float fraction = -a/(b-a);
        V offset = Vector3Lerp(from,to,fraction)-gates[next];
        if (std::abs(offset.x*d.z-offset.z*d.x) <= halfWidth) {
            if (!running) {
                running = true;
                finished = false;
                elapsed = (1-fraction)*dt;
                next = 1;
                return Transition::Start;
            }
            if (next==0) {
                elapsed += fraction*dt;
                running = false;
                finished = true;
                if (!best || elapsed<best) best = elapsed;
                return Transition::Finish;
            }
            next = (next+1)%gateCount;
            elapsed += dt;
            return Transition::Gate;
        }
    }
    if (running) elapsed += dt;
    return Transition::None;
}

} // namespace office::race
