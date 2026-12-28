#include "scene.hpp"
#include <cassert>
#include <map>

namespace office {
#include "staff_hand.hpp"
}

using namespace office;

// Only test crossings through a face. Adjacent triangles share the same edge.
bool crosses(V p, V q, V a, V b, V c, V area) {
    const float start = Vector3DotProduct(p-a,area);
    const float end = Vector3DotProduct(q-a,area);
    if (start*end >= 0) return false;
    const V hit = p+(q-p)*(start/(start-end));
    return Vector3DotProduct(Vector3CrossProduct(b-a,hit-a),area) >= 0 &&
           Vector3DotProduct(Vector3CrossProduct(c-b,hit-b),area) >= 0 &&
           Vector3DotProduct(Vector3CrossProduct(a-c,hit-c),area) >= 0;
}

int main() {
    for (float width : {.91f,1.f,1.10f}) {
        for (float side : {-1.f,1.f}) {
            const Surface mesh = staffHand(-.124f,side,width,BEIGE);
            const auto &v = mesh.vertices;
            const auto &indices = mesh.indices;
            assert(mesh.finish == Finish::Skin && indices.size() <= 3600);
            std::map<std::pair<int,int>,int> edges;
            float volume = 0;
            for (size_t t = 0; t < indices.size(); t += 3) {
                for (int j = 0; j < 3; ++j) {
                    const int a = indices[t+j], b = indices[t+(j+1)%3];
                    assert(a != b && a < int(v.size()));
                    ++edges[{a,b}];
                }
                const V a = v[indices[t]].point, b = v[indices[t+1]].point, c = v[indices[t+2]].point;
                const V area = Vector3CrossProduct(b-a,c-a);
                volume += Vector3DotProduct(a,area)/6;
                assert(Vector3Length(area) > 1e-7f);
                const V normal = v[indices[t]].normal+v[indices[t+1]].normal+v[indices[t+2]].normal;
                assert(Vector3DotProduct(area,normal) > 0);
                for (size_t j = 0; j < indices.size(); ++j) {
                    const int p = indices[j], q = indices[j%3 == 2 ? j-2 : j+1];
                    if (p >= q) continue;
                    if (p == indices[t] || p == indices[t+1] || p == indices[t+2]) continue;
                    if (q == indices[t] || q == indices[t+1] || q == indices[t+2]) continue;
                    assert(!crosses(v[p].point,v[q].point,a,b,c,area));
                }
            }
            assert(volume > 0);
            for (const auto &[edge,count] : edges)
                assert(count == 1 && edges.count({edge.second,edge.first}));
            assert(v.size()+indices.size()/3 == edges.size()/2+2);
            for (const auto &vertex : v)
                assert(std::abs(Vector3Length(vertex.normal)-1) < .001f);
        }
    }
}
