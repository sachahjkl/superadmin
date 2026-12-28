#include "lighting.hpp"
#include <algorithm>
#include <cmath>

namespace office {
namespace {
struct Sample {
    Vector2 daylight{};
    float overhead=0, shelter=0;
};

float unit(float x) { return std::clamp(x,0.f,1.f); }
unsigned char byte(float x) { return static_cast<unsigned char>(unit(x)*255.f+.5f); }
} // namespace

std::span<const int> Lighting::lamps(V eye) const {
    const int x=int(std::floor((eye.x-coordinates.x)*coordinates.z*columns));
    const int z=int(std::floor((eye.z-coordinates.y)*coordinates.w*rows));
    if (x<0 || z<0 || x>=columns || z>=rows) return {};
    return nearby[z*columns+x];
}

Lighting bakeLighting(const Level &level) {
    Lighting result;
    Vector2 low{-15,-15},high{15,24};
    for (const auto &light:level.lights) {
        low.x=std::min(low.x,light.pos.x-5);
        low.y=std::min(low.y,light.pos.z-5);
        high.x=std::max(high.x,light.pos.x+5);
        high.y=std::max(high.y,light.pos.z+5);
    }
    const Vector2 span=high-low;
    result.coordinates={low.x,low.y,1/span.x,1/span.y};
    auto &field=result.field;
    field.width=std::min(1024,int(std::ceil(span.x*5)));
    field.height=std::min(1024,int(std::ceil(span.y*5)));
    vector<Sample> samples(field.width*field.height);
    const auto raster=[&](Vector2 centre,Vector2 extent,auto sample) {
        const float dx=span.x/field.width,dz=span.y/field.height;
        const int x0=std::max(0,int((centre.x-extent.x-low.x)/dx));
        const int x1=std::min(field.width-1,int((centre.x+extent.x-low.x)/dx));
        const int z0=std::max(0,int((centre.y-extent.y-low.y)/dz));
        const int z1=std::min(field.height-1,int((centre.y+extent.y-low.y)/dz));
        for (int z=z0;z<=z1;++z) for (int x=x0;x<=x1;++x) {
            Vector2 delta{low.x+(x+.5f)*dx-centre.x,low.y+(z+.5f)*dz-centre.y};
            sample(samples[z*field.width+x],delta);
        }
    };
    for (const auto &wall:level.solids) {
        if (wall.size.y<1.4f || wall.pose.pos.y-wall.size.y*.5f>.35f) continue;
        const V axis=rotate(wall.pose.rot,{1,0,0});
        const float c=std::abs(axis.x),s=std::abs(axis.z);
        const float w=.5f*wall.size.x,d=.5f*wall.size.z;
        raster({wall.pose.pos.x,wall.pose.pos.z},{c*w+s*d+.85f,s*w+c*d+.85f},
               [&](Sample &sample,Vector2 offset) {
            const float dx=std::max(0.f,std::abs(offset.x*axis.x+offset.y*axis.z)-w);
            const float dz=std::max(0.f,std::abs(offset.y*axis.x-offset.x*axis.z)-d);
            float contact=unit(1-std::sqrt(dx*dx+dz*dz)/.85f);
            sample.shelter=unit(sample.shelter+contact*contact);
        });
    }

    result.columns=std::min(256,int(std::ceil(span.x/3.f)));
    result.rows=std::min(256,int(std::ceil(span.y/3.f)));
    result.nearby.resize(result.columns*result.rows);
    const float cellX=span.x/result.columns,cellZ=span.y/result.rows;
    for (int i=0;i<int(level.lights.size());++i) {
        const auto &lamp=level.lights[i];
        if (lamp.owner>=0) {
            // Switched fixtures stay dynamic. Their order depends on the floor, never the frame.
            const float range=lamp.range+14;
            const int x0=std::max(0,int((lamp.pos.x-low.x-range)/cellX));
            const int z0=std::max(0,int((lamp.pos.z-low.y-range)/cellZ));
            const int x1=std::min(result.columns-1,int((lamp.pos.x-low.x+range)/cellX));
            const int z1=std::min(result.rows-1,int((lamp.pos.z-low.y+range)/cellZ));
            for (int z=z0;z<=z1;++z) for (int x=x0;x<=x1;++x)
                result.nearby[z*result.columns+x].push_back(i);
            continue;
        }
        const float radius=lamp.range;
        if (!(radius>0)) continue;
        raster({lamp.pos.x,lamp.pos.z},{radius,radius},[&](Sample &sample,Vector2 offset) {
            float u=Vector2LengthSqr(offset)/(radius*radius);
            if (u>=1) return;
            const float falloff=(1-u)*(1-u);
            if (lamp.source==Source::Window) {
                const Vector2 inward{lamp.direction.x,lamp.direction.z};
                const float along=Vector2DotProduct(offset,inward);
                if (along<-.15f) return;
                // The window has width. Close to the pane it lights the whole return.
                Vector2 ray=offset+inward*1.3f;
                const float across=std::abs(offset.x*inward.y-offset.y*inward.x);
                const float aperture=1/(1+std::pow(std::max(0.f,across-1.6f)*.41f,2.f));
                sample.daylight-=Vector2Normalize(ray)*(lamp.power*aperture*falloff/(1+1.6f*u));
            } else {
                sample.overhead+=lamp.power*falloff/(1+3.1f*u);
            }
        });
    }
    field.rgba.resize(samples.size()*4);
    for (size_t i=0;i<samples.size();++i) {
        const auto &s=samples[i];
        field.rgba[4*i]=byte(.5f+s.daylight.x*.49f);
        field.rgba[4*i+1]=byte(.5f+s.daylight.y*.49f);
        field.rgba[4*i+2]=byte(s.overhead/(.84f+s.overhead));
        field.rgba[4*i+3]=byte(s.shelter);
    }
    for (int z=0;z<result.rows;++z) for (int x=0;x<result.columns;++x) {
        auto &indices=result.nearby[z*result.columns+x];
        const V at{low.x+(x+.5f)*cellX,1.45f,low.y+(z+.5f)*cellZ};
        const auto score=[&](int i) {
            const auto &l=level.lights[i];
            const float d=Vector3DistanceSqr(at,l.pos);
            return l.source==Source::Screen ? d*2.7f+1.8f : d;
        };
        std::ranges::sort(indices,[&](int a,int b) {
            const float first=score(a),second=score(b);
            return first==second ? a<b : first<second;
        });
        if (indices.size()>48) indices.resize(48);
    }
    return result;
}

} // namespace office
