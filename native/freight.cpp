#include "freight.hpp"
#include "cart.hpp"

namespace office::lift {
namespace {

bool finite(V value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

void survey(const Floor &floor,Deck deck,vector<Physics::Occupant> &out) {
    // Include the threshold and the whole cabin, even above the door lintel.
    floor.physics.occupants(sill(deck)+V{0,1.22f,1.02f},{1.17f,1.26f,1.34f},out);
}

bool fits(const Physics::Occupant &item,V origin) {
    const V low=item.low-origin, high=item.high-origin;
    return low.x>=-1.17f && high.x<=1.17f && low.z>=.18f && high.z<=2.36f &&
           low.y>=-.04f && high.y<=2.47f;
}

bool supports(const Physics::Occupant &base,const Physics::Occupant &top) {
    return base.low.y<top.low.y && std::abs(base.high.y-top.low.y)<.03f &&
           top.high.x>base.low.x && top.low.x<base.high.x &&
           top.high.z>base.low.z && top.low.z<base.high.z;
}

bool rides(const Floor &floor,int i,Pose cartPose) {
    if (size_t(i)>=floor.staff.size() || !floor.physics.fallen(i)) return false;
    // Physics::onCart accepts any cart. Test the torso against this deck in its own frame.
    const auto bones=floor.physics.pose(i);
    const V normal=rotate(cartPose.rot,up);
    for (Bone bone:{Hips,Chest}) {
        const Pose part=bones[bone];
        const V centre=cartPose.local(part.pos);
        if (std::abs(centre.x)>=cart::rail || std::abs(centre.z)>=cart::size.z*.5f) continue;
        const V axis=rotate(QuaternionInvert(part.rot),normal);
        const V size=floor.staff[i].sizes[bone];
        const float radius=.5f*(std::abs(axis.x)*size.x+std::abs(axis.y)*size.y+std::abs(axis.z)*size.z);
        if (std::abs(centre.y-radius-cart::deck)<.04f) return true;
    }
    return false;
}

int passenger(const Floor &from,const Floor &to,int i) {
    if (i==from.grumbo.index) return to.grumbo.index;
    const auto &id=from.level.stations[i].id;
    const auto found=to.stationIndex.find(id);
    if (found==to.stationIndex.end() || found->second>=to.level.stations.size() ||
        to.level.stations[found->second].id!=id) return -1;
    return int(found->second);
}

} // namespace

bool Freight::inspect(const Floor &floor,Deck deck) {
    observed.clear();
    survey(floor,deck,cabin);
    if (cabin.empty()) return true;
    const V origin=sill(deck);
    int trolley=-1;
    for (const auto &item:cabin) {
        if (!fits(item,origin)) return false;
        const int i=item.index;
        if (item.kind==HitKind::Person) {
            if (i!=floor.grumbo.index && size_t(i)>=floor.level.stations.size()) return false;
            observed.people.push_back(i);
            continue;
        }
        const auto &e=floor.level.objects[i];
        if (e.model.empty() || e.model.size()>128) return false;
        if (e.use==Use::Cart) {
            if (trolley>=0 || !cart::upright(floor.physics.object(i)) || item.low.y>origin.y+.06f) return false;
            trolley=i;
        }
        observed.objects.push_back(i);
    }
    if (trolley<0) return false;
    const Pose pose=floor.physics.object(trolley);
    for (const int i:observed.people)
        if (!rides(floor,i,pose)) return false;
    // A tall stack can clear the handle. Follow its supports down to the deck.
    for (const auto &item:cabin) {
        if (item.kind!=HitKind::Object || item.index==trolley) continue;
        const V point{(item.low.x+item.high.x)*.5f,item.low.y,(item.low.z+item.high.z)*.5f};
        const V foot=pose.local(point);
        if (std::abs(foot.x)>cart::size.x*.5f || std::abs(foot.z)>cart::size.z*.5f ||
            foot.y<cart::deck-.06f || std::abs(floor.physics.pointVelocity(item.index,point).y)>.25f) return false;
        if (foot.y<cart::deck+.03f) continue;
        if (std::ranges::none_of(cabin,[&](const auto &base) {
            return base.kind==HitKind::Object && base.index!=trolley && supports(base,item);
        })) return false;
    }
    std::ranges::sort(observed.objects);
    std::ranges::sort(observed.people);
    return true;
}

bool Freight::board(const Floor &floor,Deck deck) {
    load.clear();
    if (!inspect(floor,deck)) return false;
    load=observed;
    return true;
}

bool Freight::secure(const Floor &floor,Deck deck) {
    return inspect(floor,deck) && load==observed;
}

bool Freight::clearLanding(const Floor &floor,Deck deck) {
    survey(floor,deck,cabin);
    // The destination worker has reserved bodies for the incoming cargo. They have not moved yet.
    return std::ranges::all_of(cabin,[&](const auto &item) {
        return floor.incoming>=0 && item.kind==HitKind::Object && item.index>=floor.incoming &&
               size_t(item.index-floor.incoming)<load.objects.size();
    });
}

Delivery Freight::prepare(const Floor &floor,V delta) const {
    Delivery delivery;
    for (const int i:load.objects) {
        Pose at=floor.physics.object(i);
        at.pos+=delta;
        delivery.cargo.push_back({{},floor.level.objects[i].model,{},at,false,floor.objects[i].switched});
    }
    for (const int i:load.people)
        if (i!=floor.grumbo.index) delivery.guests.push_back(floor.level.stations[i].id);
    return delivery;
}

bool Freight::transfer(Floor &from,Floor &to,V delta) const {
    if (load.empty()) return true;
    if (!finite(delta)) return false;
    for (const int i:load.objects)
        if (!from.physics.present(i)) return false;
    for (const int i:load.people)
        if (!from.physics.fallen(i)) return false;
    if (&from==&to) {
        for (const int i:load.objects) {
            from.physics.translateObject(i,delta);
            from.objects[i].changed=true;
        }
        for (const int i:load.people) {
            from.physics.translatePerson(i,delta);
            from.staff[i].bones=from.physics.pose(i);
        }
        return true;
    }

    // Reject the whole shipment before changing either floor if a reserved slot disappeared.
    if (to.incoming<0 || size_t(to.incoming)+load.objects.size()!=to.objects.size()) return false;
    for (size_t k=0;k<load.objects.size();++k) {
        const int j=to.incoming+int(k);
        if (!to.physics.present(j) || to.level.objects[j].model!=from.level.objects[load.objects[k]].model)
            return false;
    }
    for (const int i:load.people) {
        const int j=passenger(from,to,i);
        if (j<0 || size_t(j)>=to.staff.size() || to.physics.fallen(j)) return false;
        // Physics::staff ignores an incomplete skeleton. Keep the load on its original floor.
        for (const V size:to.staff[j].sizes)
            if (!finite(size) || size.x<=0 || size.y<=0 || size.z<=0) return false;
    }
    int j=to.incoming;
    for (const int i:load.objects) {
        Pose at=from.physics.object(i);
        at.pos+=delta;
        to.physics.moveObject(j,at);
        to.objects[j].switched=from.objects[i].switched;
        to.objects[j].fill=from.objects[i].fill;
        to.objects[j].changed=true;
        ++j;
        from.physics.removeObject(i);
        from.objects[i].changed=true;
    }
    for (const int i:load.people) {
        const int target=passenger(from,to,i);
        auto &body=to.staff[target];
        body.bones=from.physics.pose(i);
        for (auto &bone:body.bones) bone.pos+=delta;
        body.down=from.staff[i].down;
        body.flinch=from.staff[i].flinch;
        body.damage=from.staff[i].damage;
        body.initialized=body.wasFallen=true;
        to.physics.staff(target,body.bones,body.sizes);
        to.physics.topple(target,Chest,{});
    }
    to.incoming=-1;
    return true;
}

} // namespace office::lift
