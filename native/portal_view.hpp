#pragma once
#include "portal.hpp"
#include "visibility.hpp"

namespace office::research {

struct Aperture {
    Rectangle ndc;

    View destination(const View &source,const Link &link) const {
        View view=source;
        view.eye=link.pose(source.eye);
        view.right=rotate(link.turn,source.right);
        view.upAxis=rotate(link.turn,source.upAxis);
        view.forward=rotate(link.turn,source.forward);
        view.camera={view.eye.pos,view.eye.pos+view.forward,view.upAxis,source.camera.fovy,CAMERA_PERSPECTIVE};
        view.clipToPortal(ndc,{link.exit.pose.pos,link.exit.normal()});
        return view;
    }
};

namespace portal_view {

// Keep intersections relative to the eye so a close opening keeps its depth at world coordinates.
struct Offset {
    double x,y,z;
    Offset operator+(Offset b) const { return {x+b.x,y+b.y,z+b.z}; }
    Offset operator-(Offset b) const { return {x-b.x,y-b.y,z-b.z}; }
    Offset operator*(double scale) const { return {x*scale,y*scale,z*scale}; }
    double dot(V axis) const { return x*axis.x+y*axis.y+z*axis.z; }
};

inline Offset relative(V p,V eye={}) {
    return {double(p.x)-eye.x,double(p.y)-eye.y,double(p.z)-eye.z};
}

struct Plane {
    V normal;
    double offset=0;
    double distance(Offset p) const { return p.dot(normal)+offset; }
};

struct Polygon {
    // Each of the four side planes, the far plane and the exit plane can add one vertex.
    std::array<Offset,10> points{};
    int count=0;

    void clip(Plane plane) {
        if (!count) return;
        Polygon result;
        for (int i=0;i<count;++i) {
            const Offset a=points[i], b=points[(i+1)%count];
            const double da=plane.distance(a), db=plane.distance(b);
            if (da>=0) result.points[result.count++]=a;
            if ((da<0 && db>0) || (da>0 && db<0))
                result.points[result.count++]=a+(b-a)*(da/(da-db));
        }
        *this=result;
    }
};

inline bool covers(const Bounds &wall,V eye,const Polygon &opening,Plane near,const std::optional<Plane> &exit) {
    const Offset centre=relative(wall.pose.pos,eye);
    const std::array<V,3> axes{
        rotate(wall.pose.rot,{1,0,0}),rotate(wall.pose.rot,up),rotate(wall.pose.rot,{0,0,1})
    };
    const std::array<double,3> half{wall.size.x*.5,wall.size.y*.5,wall.size.z*.5};
    constexpr double tolerance=.0001;
    auto beyond=[&](Plane plane) {
        double support=0;
        for (int i=0;i<3;++i) support+=half[i]*std::abs(Vector3DotProduct(axes[i],plane.normal));
        return plane.distance(centre)>support+tolerance;
    };
    // Keep every face beyond the clip planes so each hit reaches a face the camera can draw.
    if (!beyond(near) || (exit && !beyond(*exit))) return false;

    // The part of a box in front of the opening is convex. If it covers every vertex ray,
    // it covers the rays to their convex hull. Test a slightly smaller box to retain edge slivers.
    for (double size:half) if (size<=tolerance) return false;
    for (int i=0;i<opening.count;++i) {
        double first=0,last=1;
        for (int j=0;j<3;++j) {
            const double origin=-centre.dot(axes[j]);
            const double direction=opening.points[i].dot(axes[j]);
            const double extent=half[j]-tolerance;
            if (direction==0) {
                if (std::abs(origin)>=extent) return false;
                continue;
            }
            const double a=(-extent-origin)/direction,b=(extent-origin)/direction;
            first=std::max(first,std::min(a,b));
            last=std::min(last,std::max(a,b));
            if (last<=first) return false;
        }
    }
    return true;
}

} // namespace portal_view

inline std::optional<Aperture> aperture(const View &source,const Opening &entry,const Level &level,
                                       const Visibility &visibility) {
    using namespace portal_view;
    if (!entry.placed()) return {};
    const V eye=source.eye.pos, normal=entry.normal();
    const Offset centre=relative(entry.pose.pos,eye);
    const Plane entryPlane{normal,-centre.dot(normal)};
    if (entryPlane.offset<=0) return {};

    Polygon visible;
    const Offset across=relative(entry.right())*entry.halfWidth;
    const Offset vertical=relative(rotate(entry.pose.rot,up))*entry.halfHeight;
    visible.points[0]=centre-across-vertical;
    visible.points[1]=centre+across-vertical;
    visible.points[2]=centre+across+vertical;
    visible.points[3]=centre-across+vertical;
    visible.count=4;

    // The side planes meet at the eye. An ordinary near plane would cut an opening before passage.
    for (V side:source.sidePlanes()) visible.clip({side});
    visible.clip({source.forward*(-1.f),farPlane});
    std::optional<Plane> exit;
    if (const auto *plane=source.exitPlane()) {
        exit=Plane{plane->normal,-relative(plane->point,eye).dot(plane->normal)};
        visible.clip(*exit);
    }
    if (visible.count<3) return {};

    double left=1,bottom=1,right=-1,top=-1;
    for (int i=0;i<visible.count;++i) {
        const Offset p=visible.points[i];
        const double z=p.dot(source.forward);
        if (z<=0) continue;
        const double x=std::clamp(p.dot(source.right)/(source.tanH*z),-1.,1.);
        const double y=std::clamp(p.dot(source.upAxis)/(source.tanV*z),-1.,1.);
        left=std::min(left,x);
        bottom=std::min(bottom,y);
        right=std::max(right,x);
        top=std::max(top,y);
    }
    if (right<=left || top<=bottom) return {};
    const Rectangle ndc{float(left),float(bottom),float(right-left),float(top-bottom)};
    const auto sides=source.sidePlanes(ndc);
    const Plane near{source.forward,-viewNearPlane};
    bool blocked=false;
    visibility.walls.query([&](V p,float r) {
        const Offset point=relative(p,eye);
        if (blocked || entryPlane.distance(point)<-r || near.distance(point)<-r ||
            (exit && exit->distance(point)<-r)) return false;
        for (V side:sides) if (point.dot(side)<-r) return false;
        return true;
    },[&](int i) {
        if (!blocked) blocked=covers(level.solids[i],eye,visible,near,exit);
    });
    if (blocked) return {};
    return Aperture{ndc};
}

} // namespace office::research
