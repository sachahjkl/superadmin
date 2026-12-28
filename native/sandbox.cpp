#include "game.hpp"
#include "shot.hpp"

namespace office {

void Game::sandboxImpact(const Hit &contact,V direction,bool pressure) {
    hitMarker.record(contact,clock);
    const int index=contact.index;
    const V force=Vector3Normalize(direction+up*.31f);
    if (contact.kind==HitKind::Person) {
        auto &staff=floor->staff[index];
        const bool grumbo=index==floor->grumbo.index;
        staff.flinch=1;
        staff.down=grumbo ? 2.5f : 4.8f;
        if (grumbo) {
            notify(pressure ? "Grumbo: Express delivery!" : "Grumbo: I caught them all!");
        } else {
            staff.damage.hit(contact.bone,floor->physics.pose(index),contact.point,contact.normal);
            audio.at(Sound::ShortCircuit,contact.point,.62f);
        }
        // Apply the pressure to the torso so a grazing hit cannot whip a single limb.
        floor->physics.topple(index,pressure ? Chest : contact.bone,force*((pressure ? 214.f : 89.f)*(grumbo ? .76f : 1)));
        if (grumbo) effects.emit(Effect::Confetti,contact.point,up,.67f);
        audio.at(Sound::Thud,contact.point,.62f);
        builder.incident(*floor);
        changed=true;
    } else if (contact.kind==HitKind::Object) {
        const auto &item=floor->level.objects[index];
        if (item.use==Use::Glass) breakGlass(index,contact.point,contact.normal);
        else if (item.mass>0) {
            const float strength=pressure ? std::min(item.mass*16.f,164.f) : std::min(item.mass*7.f,46.f);
            floor->physics.push(contact,force*strength);
            disturbance(index);
        }
    }
}

void Game::fireSandbox() {
    const bool pressure=tool==Tool::Cannon;
    const auto eye=player.eye(prefs.bob);
    const float range=pressure ? SandboxShot::reach : 27.f;
    const auto sight=floor->physics.pick({eye.pos,rotate(eye.rot,front)},range);
    const auto path=shotPath(floor->physics,eye,weaponPoint(toolTip(tool)),sight,range);
    const auto pellet=[&](const Hit &contact) {
        if (contact.kind==HitKind::Miss || contact.kind==HitKind::Person) return;
        if (contact.kind==HitKind::Object && floor->level.objects[contact.index].use==Use::Glass) return;
        effects.impact(contact,*floor,.51f);
    };
    if (!path.clear) {
        sandboxImpact(path.contact,rotate(eye.rot,front),pressure);
        if (!pressure) pellet(path.contact);
    } else {
        const auto axis=Vector3Normalize(path.end-path.origin);
        SandboxShot shot;
        const auto local=rotate(QuaternionInvert(eye.rot),axis);
        shot.origin={path.origin,compose(eye.rot,QuaternionFromVector3ToVector3(front,local))};
        if (pressure) {
            shot.active=true;
            pressureWave=shot;
        } else {
            effects.emit(Effect::Shot,path.origin,axis,1.22f);
            shot.sweep(0,range,aligning ? .052f : .103f,11,
                [&](Ray ray,float distance) { return floor->physics.pick(ray,distance); },
                [&](const Hit &contact,V d) { sandboxImpact(contact,d,false); });
            for (const auto &contact:shot.contacts) pellet(contact);
            for (int i:{0,3,7}) {
                const auto &contact=shot.contacts[i];
                if (contact.kind!=HitKind::Miss)
                    effects.trace({path.origin,contact.point,rgb(0xffdf98,112),.0016f,true},.046f);
            }
        }
    }
    // The pellets share a report. One surface response keeps the action audible.
    if (!pressure) impactAudio(path.contact);
    muzzle=path.clear ? (pressure ? .5f : 1.f) : 0;
    const float kick=pressure ? .047f : .074f;
    recoil+=kick;
    player.kick(kick);
    audio.sound(pressure ? Sound::Impulse : Sound::Pump);
}

void Game::advanceSandbox(float dt,float previousAttack) {
    if (tool==Tool::Shotgun && previousAttack>.49f && attack<=.49f) audio.sound(Sound::Rack);
    if (tool==Tool::Shotgun && previousAttack>.42f && attack<=.42f) {
        const auto port=equipment::viewFrame(tool).point({.027f,.036f,-.062f});
        effects.emit(Effect::Casing,weaponPoint(port),rotate(player.eye().rot,{.84f,.46f,.14f}),1.6f);
    }
    if (tool==Tool::Cannon && previousAttack>.4f && attack<=.4f) {
        fireSandbox();
        dt=.4f-attack;
    }
    pressureWave.advance(dt,
        [&](Ray ray,float distance) { return floor->physics.pick(ray,distance); },
        [&](const Hit &contact,V d) { sandboxImpact(contact,d,true); });
}

} // namespace office
