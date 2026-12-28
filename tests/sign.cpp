#include "sign.hpp"

#include <cassert>
#include <iostream>

using namespace office;

namespace {

void checkTriangles(const Parts &parts) {
    for (const Surface &surface : parts.surfaces) {
        assert(!surface.indices.empty() && surface.indices.size()%3 == 0);
        for (auto index : surface.indices) assert(index < surface.vertices.size());
        for (const auto &v : surface.vertices) assert(std::abs(Vector3Length(v.normal)-1) < .0001f);
        for (size_t i = 0; i < surface.indices.size(); i += 3) {
            const auto &a = surface.vertices[surface.indices[i]];
            const auto &b = surface.vertices[surface.indices[i+1]];
            const auto &c = surface.vertices[surface.indices[i+2]];
            const V normal = Vector3CrossProduct(b.point-a.point,c.point-a.point);
            assert(Vector3DotProduct(normal,a.normal) > 1e-9f);
            assert(Vector3DotProduct(normal,b.normal) > 1e-9f);
            assert(Vector3DotProduct(normal,c.normal) > 1e-9f);
        }
    }
}

void artwork() {
    Parts parts;
    const V centre{0,5.04f,-5.66f};
    courtyardSign(parts,centre);
    checkTriangles(parts);
    float left = 0, right = 0, top = 0, bottom = 0;
    assert(parts.marks.size()==2);
    for (const auto &mark : parts.marks) {
        assert(mark.face==Imprint::Face::Halo);
        assert(mark.size.x>9 && mark.size.y>3.7f && mark.color.a>0 && mark.color.a<255);
        assert(mark.pose.pos.x==centre.x && mark.pose.pos.y==centre.y);
    }
    assert(parts.marks[0].pose.pos.z>centre.z && parts.marks[0].pose.pos.z<centre.z+.01f);
    assert(parts.marks[1].pose.pos.z>centre.z+.19f && parts.marks[1].pose.pos.z<centre.z+.204f);
    int edges = 0, returns = 0, bevels = 0, firstLine = 0, secondLine = 0, symbol = 0;
    for (const Surface &surface : parts.surfaces) {
        for (const auto &v : surface.vertices) {
            const V p = v.point-centre;
            if (surface.finish == Finish::Chrome) {
                if (std::abs(v.normal.z) < .001f && p.z < .001f) ++returns;
                if (v.normal.z > .6f && v.normal.z < .8f) ++bevels;
                continue;
            }
            assert(surface.finish == Finish::Light);
            if (std::abs(v.normal.z)<.001f) {
                assert(p.z>.1f && p.z<.23f && v.color.g>v.color.r);
                ++edges;
                continue;
            }
            assert(v.normal.z > .999f);
            assert(p.z >= .15f && p.z <= .25f);
            left = std::min(p.x,left);
            right = std::max(p.x,right);
            top = std::max(p.y,top);
            bottom = std::min(p.y,bottom);
            if (v.color.r == 41 && v.color.g == 198 && v.color.b == 89) {
                assert(p.x < -1.5f && p.z < .17f);
            } else {
                assert(v.color.r == 255 && v.color.g == 255 && v.color.b == 255);
                if (p.x < -1.5f) {
                    assert(p.z > .22f);
                    ++symbol;
                } else if (p.y > .25f) ++firstLine;
                else if (p.y < -.25f) ++secondLine;
                else assert(false);
            }
        }
    }
    assert(returns > 500 && bevels > 500 && edges > 500);
    assert(firstLine > 100 && secondLine > 100 && symbol >= 10);
    // Compare the ink bounds, excluding the two-unit margin around the SVG.
    assert(std::abs(right-left-8.4f*98.713f/103.30f) < .002f);
    assert(std::abs((right-left)/(top-bottom)-98.713f/30.23f) < .01f);
}

} // namespace

int main() {
    artwork();
    Parts arrows;
    for (float turn : {0.f,PI}) for (int i = -1; i <= 1; ++i)
        directionArrow(arrows,{{0,2.965f,7.50f},compose(ry(turn),rz(i*PI/2))});
    checkTriangles(arrows);
    std::cout << "Sign relief and arrow tests passed.\n";
}
