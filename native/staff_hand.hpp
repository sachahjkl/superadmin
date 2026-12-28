#pragma once

// The sculpt uses millimetres. Reach increases from the wrist toward the keyboard.
inline Surface staffHand(float wrist, float side, float width, Color skin) {
    Surface mesh;
    mesh.finish = Finish::Skin;
    mesh.vertices.reserve(460);
    mesh.indices.reserve(2748);
    auto point = [&](float x, float reach, float z) {
        mesh.vertices.push_back({{x*.001f*side*width,wrist-reach*.001f,z*.001f},{},skin});
        return int(mesh.vertices.size())-1;
    };
    auto face = [&](int a, int b, int c) {
        if (side < 0) std::swap(b,c);
        auto &v = mesh.vertices;
        const V area = Vector3CrossProduct(v[b].point-v[a].point,v[c].point-v[a].point);
        for (int i : {a,b,c}) {
            mesh.indices.push_back(static_cast<unsigned short>(i));
            v[i].normal = v[i].normal+area;
        }
    };
    auto join = [&](const auto &a, const auto &b, int count) {
        for (int i = 0; i < count; ++i) {
            const int j = (i+1)%a.size();
            face(a[i],a[j],b[j]);
            face(a[i],b[j],b[i]);
        }
    };

    // Each pair of intervals across the palm feeds one finger. The last two
    // intervals around its inner edge open onto the thumb between rows 3 and 5.
    struct Section { float reach, radius, depth, z, arch; };
    constexpr Section rows[] = {
        {-34,22,17,0,0}, {-22,21,16,0,0}, {-10,20,14,0,0},
        {0,22,14,0,0}, {13,25,14,-1,0}, {26,28,13,-2,1},
        {33,29,11,-4,2}, {39,29,9,-5,3}, {44,28,7,-6,4}
    };
    using Palm = std::array<int,20>;
    Palm palm[std::size(rows)]{};
    for (int r = 0; r < int(std::size(rows)); ++r) {
        const auto [reach,radius,depth,z,arch] = rows[r];
        auto &ring = palm[r];
        for (int i = 0; i <= 8; ++i) {
            const float u = (i-4)*.25f;
            const float x = u*(radius-2);
            const float y = reach-arch*u*(u+.55f)+(r == 8 && i%2 ? 2 : 0);
            const float h = depth*(1-.38f*u*u*u*u);
            const float pad = (r == 4 || r == 5) && i < 4 ? 3.f : 0.f;
            ring[i] = point(x,y,z-h-pad);
            ring[18-i] = point(x,y,z+h);
        }
        ring[9] = point(radius,reach-1.55f*arch,z);
        if (r != 4) ring[19] = point(-radius,reach-.45f*arch,z);
        if (r) join(palm[r-1],ring,r == 4 || r == 5 ? 18 : 20);
    }
    const int base = point(0,-34,0);
    for (int i = 0; i < 20; ++i) face(base,palm[0][(i+1)%20],palm[0][i]);

    using Loop = std::array<int,8>;
    // Rotate the section with the digit so the thumb leaves the palm sideways.
    auto section = [&](Loop &root, float x, float reach, float z,
                       float radius, float depth, float acrossX, float acrossReach) {
        constexpr float across[] = {-.72f,0,.72f,1,.72f,0,-.72f,-1};
        constexpr float height[] = {-.72f,-1,-.72f,0,.72f,1,.72f,0};
        Loop next;
        for (int i = 0; i < 8; ++i) {
            const float d = across[i]*radius;
            next[i] = point(x+d*acrossX,reach+d*acrossReach,z+height[i]*depth);
        }
        join(root,next,8);
        root = next;
    };
    auto close = [&](const Loop &ring, int tip) {
        for (int i = 0; i < 8; ++i) face(ring[i],ring[(i+1)%8],tip);
    };

    const auto &edge = palm[8];
    int left = edge[19];
    for (int i = 0; i < 4; ++i) {
        constexpr float length[] = {85,91,86,74};
        constexpr float spread[] = {-3,-.6f,1.5f,4};
        constexpr float radius[] = {6.5f,6.6f,6.2f,5.4f};
        const int k = 2*i;
        const float x = (i-1.5f)*13.5f;
        const float start = i == 3 ? 40.f : 44.f;
        const int right = i == 3 ? edge[9] : point(13.f*(i-1),i == 2 ? 41 : 43,-6);
        Loop finger{edge[k],edge[k+1],edge[k+2],right,edge[16-k],edge[17-k],edge[18-k],left};
        left = right;
        struct Joint { float fraction, width, depth, z; };
        constexpr Joint joints[] = {
            {.14f,1,1,-7}, {.36f,.93f,.94f,-8}, {.48f,1,.98f,-8.6f},
            {.66f,.89f,.88f,-10}, {.78f,.91f,.86f,-11},
            {.89f,.84f,.79f,-12.5f}, {.97f,.55f,.52f,-13.5f}
        };
        for (auto [t,w,h,z] : joints)
            section(finger,x+t*spread[i],start+t*(length[i]-start),z,radius[i]*w,radius[i]*h,1,0);
        close(finger,point(x+spread[i],length[i],-14));
    }

    Loop thumb{palm[3][0],palm[4][0],palm[5][0],palm[5][19],
               palm[5][18],palm[4][18],palm[3][18],palm[3][19]};
    section(thumb,-32,17,-5,11,10,.1f,.99f);
    section(thumb,-36,25,-8,9,8,.61f,.79f);
    section(thumb,-38,33,-10,7.7f,7.5f,.85f,.53f);
    section(thumb,-40,40,-12,8,7,.94f,.34f);
    section(thumb,-41,46,-13,7,6,.98f,.2f);
    section(thumb,-41,50,-14,4.5f,4,.99f,.1f);
    close(thumb,point(-41,52,-14));
    for (auto &v : mesh.vertices) v.normal = Vector3Normalize(v.normal);
    return mesh;
}
