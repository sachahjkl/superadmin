#include "game.hpp"
#include "life.hpp"
#include "shot.hpp"

namespace office {

void Game::launchToy() {
    const Pose eye=player.eye(prefs.bob);
    const auto path=shotPath(floor->physics,eye,weaponPoint(toolTip(tool)),hit,24.f);
    if (path.clear) {
        V direction=Vector3Normalize(path.end-path.origin);
        if (tool==Tool::Plane) direction.y+=.045f;
        if (!toys.launch(tool,path.origin,direction)) return;
    } else if (path.contact.kind!=HitKind::Miss) {
        toyImpact({tool,path.contact,rotate(eye.rot,front)*18.f,false});
    }
    attack=cooldown=toyInterval(tool);
    switch (tool) {
        case Tool::Stapler: audio.sound(Sound::Stamp,.65f); break;
        case Tool::Band:
            audio.sound(Sound::WinchRelease,.69f);
            audio.sound(Sound::Swing,.31f);
            break;
        case Tool::Plane: audio.sound(Sound::Fold,.70f); break;
        case Tool::Extinguisher:
            if (time>=nextSpray) {
                audio.sound(Sound::Water,.49f);
                nextSpray=time+.46;
            }
            break;
        default: break;
    }
}

void Game::toyImpact(const ToyImpact &impact) {
    const auto &contact=impact.hit;
    const auto toy=impact.tool;
    const V at=contact.point;
    const V normal=contact.normal;
    const V direction=Vector3Normalize(impact.velocity);
    const bool foam=toy==Tool::Extinguisher;
    const bool paper=toy==Tool::Plane;
    const float impulse=toy==Tool::Stapler ? 16.f : toy==Tool::Band ? 32.f : paper ? 12.f : 11.f;
    const float fraction=std::clamp(Vector3Length(impact.velocity)/(foam ? 12.f : paper ? 8.4f :
                                      toy==Tool::Band ? 18.f : 27.f),.24f,1.f);
    const V force=direction*(impulse*fraction);
    const int i=contact.index;
    if (contact.kind==HitKind::Person) {
        auto &body=floor->staff[i];
        if (floor->physics.fallen(i)) floor->physics.push(contact,force);
        else if (i==floor->grumbo.index) {
            if (floor->grumbo.laugh<=0) notify(floor->grumbo.tease(*floor,player.eye().pos,effects,audio));
        } else {
            body.flinch=std::max(body.flinch,.62f*fraction);
            brace(*floor,i,contact.bone,force);
        }
        hitMarker.record(contact,clock);
    } else if (contact.kind==HitKind::Object) {
        const float mass=floor->level.objects[i].mass;
        if (mass>0 && floor->physics.present(i)) {
            floor->physics.push(contact,direction*std::min(impulse*fraction,mass*(foam ? 2.6f : 7.5f)));
            disturbance(i);
        }
    }
    effects.toyMark(contact,*floor,toy);
    if (foam) effects.emit(Effect::Steam,at,normal,.71f);
    else if (paper) {
        effects.emit(Effect::Paper,at,normal,.57f);
        audio.at(Sound::Paper,at,.5f);
    } else if (toy==Tool::Band) {
        effects.emit(Effect::GripContact,at,normal,.95f);
        audio.at(impact.bounced ? Sound::Ricochet : Sound::Slap,at,.43f*fraction);
    } else {
        effects.emit(Effect::Spark,at,normal,.22f);
        audio.at(Sound::Casing,at,.34f);
    }
}

void Game::stepToys(float dt) {
    toys.step(floor->physics,dt);
    const auto impacts=toys.impacts();
    for (size_t n=0;n<impacts.size();++n) {
        const auto &contact=impacts[n];
        if (contact.tool==Tool::Extinguisher && std::ranges::any_of(impacts.first(n),[&](const auto &other) {
            // The whole building shares a wall ID. Keep separate marks across corners.
            return other.tool==contact.tool && other.hit.kind==contact.hit.kind && other.hit.index==contact.hit.index &&
                   Vector3DotProduct(other.hit.normal,contact.hit.normal)>.96f &&
                   Vector3DistanceSqr(other.hit.point,contact.hit.point)<.12f*.12f;
        })) continue;
        toyImpact(contact);
    }
}

} // namespace office
