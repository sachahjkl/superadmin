#pragma once

#include "equipment.hpp"
#include "cart.hpp"

namespace office {

enum class Photo {
    LeftPalm, RightPalm, LeftGrip, RightGrip, Pinch, Watch, Fist, Overhand, Slap, CartLeft, CartRight, None
};
inline constexpr float strikeDuration(Photo hand) {
    return hand==Photo::Slap ? .38f : hand==Photo::Overhand ? .34f : .29f;
}
inline constexpr std::array<const char *,size_t(Photo::None)> handFiles{
    "left-palm.png","right-palm.png","left-grip.png","right-grip.png","right-pinch.png","watch.png",
    "fist.png","overhand.png","slap.png","cart-left.png","cart-right.png"
};

struct Arm {
    Photo photo = Photo::None;
    Vector2 pivot{}, position{};
    float scale=1, angle=0, extension=0;
    static constexpr float cuff=480;

    Vector2 point(Vector2 pixel) const {
        if (extension>0 && pixel.y>cuff) pixel.y+=extension*(pixel.y-cuff)/(776-cuff);
        return position+Vector2Rotate((pixel-pivot)*scale,angle);
    }
};

struct Hands {
    Arm left, right;
};

inline V cartGrip(float side) {
    return cart::handle+V{side*.218f,0,0};
}

// The handle belongs to the world, so use the eye's vertical field of view, not the equipment camera.
inline Hands cartHands(Vector2 screen,Pose eye,float fov,Pose trolley) {
    if (!(screen.x>0 && screen.y>0 && fov>0 && fov<180)) return {};
    const float focal=screen.y*.5f/std::tan(fov*.5f*DEG2RAD);
    const V left=eye.local(trolley.point(cartGrip(-1)));
    const V right=eye.local(trolley.point(cartGrip(1)));
    const V axis=right-left;
    const auto grip=[&](V v,Photo photo,float angle) -> Arm {
        if (!(v.z<-.06f)) return {};
        const float scale=focal/-v.z;
        const Vector2 at=screen*.5f+Vector2{v.x,-v.y}*scale;
        if (!(at.x>=0 && at.x<screen.x && at.y>=0 && at.y<screen.y)) return {};
        // Differentiate the projected bar at the grip, even if the other end is behind the eye.
        const V tangent=axis*(-v.z)+v*axis.z;
        const float roll=std::atan2(-tangent.y,tangent.x);
        Arm arm{photo,{410,169},at,scale*.00048f,std::clamp(angle+roll,-.69f,.69f)};
        // Extend only the forearm below the watch. The knuckles stay the same size as the grip.
        const float edge=std::min(arm.point({80,776}).y,arm.point({740,776}).y);
        arm.extension=std::max(0.f,(screen.y+2-edge)/(arm.scale*std::cos(arm.angle)));
        return arm;
    };
    return {grip(left,Photo::CartLeft,.23f),grip(right,Photo::CartRight,-.23f)};
}

// Pivots and finger contours use pixels in the cropped photographs. The handles are in model metres.
inline Hands placeHands(Vector2 screen,Tool tool,Pose pose,float strike,Photo photo=Photo::Fist,float travel=0) {
    const auto [width,height]=screen;
    const auto centre=screen*.5f;
    if (tool==Tool::Hands) {
        const float gap=std::min(width*.275f,height*.375f);
        const float lower=-pose.pos.y*1.83f;
        const Vector2 drift{pose.pos.x*height*1.26f,lower*height};
        Arm left{Photo::LeftPalm,{668,208},centre+Vector2{-gap,height*(.318f+strike*.118f)}+drift,
                 height*.00066f,-.21f-strike*.12f};
        Arm right{Photo::RightPalm,{186,175},centre+Vector2{gap,height*.325f}+drift,
                  height*.00078f,.21f};
        if (strike>.005f) {
            const float away=1-strike;
            const float sweep=4*strike*away;
            // Keep the cuff beyond the screen edge while the knuckles travel to the crosshair.
            if (photo==Photo::Overhand) {
                right={photo,{110,991},
                       centre+Vector2{gap*away+height*(.016f+.135f*sweep),height*(.021f-.34f*away)}+drift,
                       height*(.00085f+.0001f*away),.14f+.19f*away};
            } else if (photo==Photo::Slap) {
                right={photo,{104,262},
                       centre+Vector2{gap*away+height*(.013f+.17f*sweep),height*(.016f+.28f*away-.11f*sweep)}+drift,
                       height*(.00068f+.00013f*away),-.17f+.47f*away};
            } else {
                right={Photo::Fist,{203,34},
                       centre+Vector2{gap*away+height*.015f,height*(.016f+.32f*away-.043f*sweep)}+drift,
                       height*(.00061f+.00014f*away),-.14f+.27f*away};
            }
        }
        return {left,right};
    }

    const float focal=height*.5f/std::tan(equipment::field*.5f*DEG2RAD);
    const Pose model=pose*equipment::viewFrame(tool);
    const auto grip=[&](Photo photo,Vector2 pixel,V at,float pitch,float angle) {
        const V p=model.point(at);
        const float scale=focal/std::max(-p.z,.08f);
        const V axis=rotate(model.rot,up);
        const float roll=std::atan2(axis.x,axis.y);
        return Arm{photo,pixel,centre+Vector2{p.x,-p.y}*scale,scale*pitch,angle+roll};
    };
    Hands hands;
    switch (tool) {
        case Tool::Shotgun: case Tool::Cannon: case Tool::Extinguisher:
            hands.left=grip(Photo::LeftGrip,{894,147},equipment::supportGrip(tool,travel),.00046f,-.73f);
            // Keep the cut edge of the photographed sleeve below the frame during recoil.
            hands.left.scale=std::max(hands.left.scale,(height-hands.left.position.y)/
                std::max(1.f,Vector2Rotate({-875,184},hands.left.angle).y));
            hands.right=grip(Photo::RightGrip,{132,152},
                             tool==Tool::Extinguisher ? equipment::extinguisherGrip : V{0,-.054f,.045f},
                             .00045f,.095f);
            break;
        case Tool::Stapler:
            hands.right=grip(Photo::RightGrip,{132,152},equipment::staplerGrip,.00042f,.23f);
            break;
        case Tool::Band:
            hands.right=grip(Photo::RightGrip,{132,152},equipment::bandGrip,.00042f,.085f);
            break;
        case Tool::Plane:
            hands.right=grip(Photo::Pinch,{89,69},equipment::planeGrip,.00037f,.09f);
            break;
        case Tool::Pistol:
            hands.right=grip(Photo::Pinch,{114,90},{.002f,-.044f,.058f},.00044f,.16f);
            break;
        case Tool::Grab:
            hands.left=grip(Photo::LeftGrip,{894,147},{-.020f,-.041f,-.103f},.000406f,-.54f);
            hands.right=grip(Photo::RightGrip,{132,152},{0,-.057f,.044f},.000449f,.065f);
            break;
        case Tool::Door:
            hands.right=grip(Photo::RightGrip,{136,149},{0,-.046f,.056f},.00045f,.095f);
            break;
        case Tool::Clipboard:
            hands.right=grip(Photo::Pinch,{80,68},{.113f,-.074f,.003f},.000374f,.11f);
            break;
        case Tool::Coffee:
            hands.right=grip(Photo::Pinch,{112,84},{.101f,.000f,.006f},.000365f,.085f);
            break;
        case Tool::Baton:
            hands.right=grip(Photo::RightGrip,{120,139},{.004f,-.011f,.008f},.000355f,-.39f);
            break;
        default: break;
    }
    return hands;
}

inline Arm checkWatch(Vector2 screen,float raised,float seconds) {
    const float down=1.f-raised;
    return {Photo::Watch,{472,355},
            {screen.x*.425f-.34f*screen.y*down,screen.y*(.56f+down*.97f+.0033f*std::sin(seconds*2.f))},
            screen.y*(.0019f-.00059f*down),.62f-.61f*down};
}

struct WallTime;

class HandPhotos {
public:
    explicit HandPhotos(std::array<Image,handFiles.size()> &images);
    HandPhotos(const HandPhotos &)=delete;
    ~HandPhotos();

    void draw(const Arm &arm,Color light,bool foreground=false) const;
    void watch(const Arm &arm,Color light,const WallTime &local,Font font);

private:
    std::array<Texture,handFiles.size()> textures{};
    RenderTexture display{};
    int shown=-1;
};

} // namespace office
