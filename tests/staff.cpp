#include "building.hpp"
#include "staff_props.hpp"

#include <cstdlib>
#include <iostream>

namespace {

using namespace office;

string_view currentPerson;

void require(bool condition, const char *description) {
    if (condition) return;
    std::cerr << "Staff " << currentPerson << ": " << description << '\n';
    std::exit(1);
}

bool near(V a, V b, float tolerance = 1e-5f) {
    return Vector3Distance(a,b) < tolerance;
}

bool near(Q a, Q b, float tolerance = 1e-5f) {
    return near(rotate(a,up),rotate(b,up),tolerance) && near(rotate(a,front),rotate(b,front),tolerance);
}

bool sameColor(Color a, Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

bool same(const Staff &a, const Staff &b) {
    for (int bone = 0; bone < BoneCount; ++bone) {
        if (!near(a.sizes[bone],b.sizes[bone])) return false;
        const Parts &left = a.body[bone], &right = b.body[bone];
        if (left.pieces.size() != right.pieces.size() || left.lofts.size() != right.lofts.size() ||
            left.marks.size() != right.marks.size())
            return false;
        if (left.surfaces.size() != right.surfaces.size()) return false;
        for (size_t i = 0; i < left.surfaces.size(); ++i) {
            const auto &p = left.surfaces[i], &q = right.surfaces[i];
            if (p.finish != q.finish || p.indices != q.indices || p.vertices.size() != q.vertices.size())
                return false;
            for (size_t j = 0; j < p.vertices.size(); ++j) {
                const auto &u = p.vertices[j], &v = q.vertices[j];
                if (!near(u.point,v.point) || !near(u.normal,v.normal) || !sameColor(u.color,v.color))
                    return false;
            }
        }
        for (size_t i = 0; i < left.pieces.size(); ++i) {
            const auto &p = left.pieces[i];
            const auto &q = right.pieces[i];
            if (!near(p.pose.pos,q.pose.pos) || !near(p.pose.rot,q.pose.rot) || !near(p.size,q.size) ||
                !sameColor(p.color,q.color) || p.shape != q.shape || p.finish != q.finish ||
                p.sides != q.sides || p.bevel != q.bevel || p.topRatio != q.topRatio)
                return false;
        }
        for (size_t i = 0; i < left.lofts.size(); ++i) {
            const auto &p = left.lofts[i];
            const auto &q = right.lofts[i];
            if (!near(p.pose.pos,q.pose.pos) || !near(p.pose.rot,q.pose.rot) || !sameColor(p.color,q.color) ||
                p.finish != q.finish || p.sides != q.sides || p.exponent != q.exponent ||
                p.rings.size() != q.rings.size())
                return false;
            for (size_t j = 0; j < p.rings.size(); ++j) {
                const auto &r = p.rings[j];
                const auto &s = q.rings[j];
                if (r.x != s.x || r.y != s.y || r.z != s.z ||
                    r.radiusX != s.radiusX || r.radiusZ != s.radiusZ || r.turn != s.turn)
                    return false;
            }
        }
        for (size_t i = 0; i < left.marks.size(); ++i) {
            const auto &p = left.marks[i];
            const auto &q = right.marks[i];
            if (!near(p.pose.pos,q.pose.pos) || !near(p.pose.rot,q.pose.rot) ||
                p.size.x != q.size.x || p.size.y != q.size.y || !sameColor(p.color,q.color) ||
                p.text != q.text || p.mono != q.mono)
                return false;
        }
    }
    return true;
}

float extent(const MeshData &mesh, const Pose &pose, V direction) {
    const V axis = rotate(QuaternionInvert(pose.rot),direction);
    float result = -10;
    for (size_t i = 0; i < mesh.vertices.size(); i += 3) {
        const V v{mesh.vertices[i],mesh.vertices[i+1],mesh.vertices[i+2]};
        result = std::max(result,Vector3DotProduct(axis,v));
    }
    return result+Vector3DotProduct(pose.pos,direction);
}

struct StaffMesh {
    std::array<MeshData,SkinCount> bones;
    int total = 0;
};



float rayDistance(const float *triangle, V origin, V direction) {
    const V a{triangle[0],triangle[1],triangle[2]};
    const V ab = V{triangle[3],triangle[4],triangle[5]}-a;
    const V ac = V{triangle[6],triangle[7],triangle[8]}-a;
    const V cross = Vector3CrossProduct(direction,ac);
    const float volume = Vector3DotProduct(ab,cross);
    if (std::abs(volume) < 1e-10f) return 2;
    const V start = origin-a;
    const float u = Vector3DotProduct(start,cross)/volume;
    const V side = Vector3CrossProduct(start,ab);
    const float v = Vector3DotProduct(direction,side)/volume;
    const float distance = Vector3DotProduct(ac,side)/volume;
    return u >= 0 && v >= 0 && u+v <= 1 && distance >= 0 ? distance : 2;
}

Color closestColor(const MeshData &mesh, V origin, V direction) {
    Color color{};
    float closest = 2;
    for (size_t offset = 0; offset < mesh.vertices.size(); offset += 9) {
        const float distance = rayDistance(mesh.vertices.data()+offset,origin,direction);
        if (distance < closest) {
            closest = distance;
            const auto *rgba = mesh.colors.data()+offset/9*12;
            color = {rgba[0],rgba[1],rgba[2],rgba[3]};
        }
    }
    return color;
}

void checkHair(const Parts &head) {
    const auto scalp = std::ranges::find(head.surfaces,Finish::Skin,&Surface::finish);
    const auto hair = std::ranges::max_element(head.surfaces,{},[](const Surface &s) {
        return s.finish == Finish::Matte ? s.indices.size() : size_t(0);
    });
    require(scalp != head.surfaces.end() && hair != head.surfaces.end(),"missing head or hair");
    Parts cap;
    cap.surfaces.push_back(*hair);
    const auto mesh = tessellate(cap).opaque;
    int checked = 0;
    for (const auto &vertex : scalp->vertices) {
        if (vertex.point.y < .080f) continue;
        const V axis = Vector3Normalize(vertex.point);
        const V origin = vertex.point+axis;
        float hit = 2;
        for (size_t i = 0; i < mesh.vertices.size(); i += 9)
            hit = std::min(hit,rayDistance(mesh.vertices.data()+i,origin,axis*-1));
        require(hit < 1,"scalp projects through the crown");
        ++checked;
    }
    require(checked > 10,"missing crown geometry");

    // A long cut must cover the outer ear. A short cut must leave it clear.
    const bool longCut = std::ranges::any_of(hair->vertices,[](const SurfaceVertex &v) {
        return v.point.y < -.069f && std::abs(v.point.x) > .066f;
    });
    for (float side : {-1.f,1.f}) {
        const auto ear = std::ranges::max_element(scalp->vertices,{},[&](const SurfaceVertex &v) {
            return side*v.point.x;
        });
        const V axis{side,0,0};
        const V origin = ear->point+axis;
        float hit = 2;
        for (size_t i = 0; i < mesh.vertices.size(); i += 9)
            hit = std::min(hit,rayDistance(mesh.vertices.data()+i,origin,axis*-1));
        require(longCut ? hit < .999f : hit > 1,"hair intersects the rim of the ear");
    }
}

float checkNeck(const Staff &staff) {
    const auto &head = staff.body[Head];
    const auto skin = std::ranges::find(head.surfaces,Finish::Skin,&Surface::finish);
    require(skin != head.surfaces.end(),"missing head skin");
    const V offset = staff.rest[Head]-staff.rest[Chest];
    const float h = staff.sizes[Chest].y;
    const auto &vertices = skin->vertices;
    const float bottom = std::ranges::min_element(vertices,{},[](const SurfaceVertex &v) {
        return v.point.y;
    })->point.y;
    float chin = 0;
    int blended = 0;
    for (const auto &v : vertices) {
        if (v.point.z < -.040f) chin = std::min(chin,v.point.y);
        require(v.parentWeight >= 0 && v.parentWeight <= 1,"invalid neck weight");
        if (v.point.y > -.05f || v.point.z < -.040f)
            require(v.parentWeight == 0,"chest moves the face");
        if (v.parentWeight > 0 && v.parentWeight < 1) ++blended;
    }
    require(blended >= 26,"missing neck blend");
    // All directed edges must pair except the open ring hidden inside the collar.
    vector<std::pair<int,int>> edges;
    for (size_t i = 0; i < skin->indices.size(); i += 3)
        for (int j = 0; j < 3; ++j)
            edges.emplace_back(skin->indices[i+j],skin->indices[i+(j+1)%3]);
    std::ranges::sort(edges);
    int open = 0;
    for (auto [a,b] : edges) {
        const auto &v = vertices[a];
        const auto &next = vertices[b];
        if (v.point.z > .035f && next.point.z > .035f && v.point.y < -.080f && next.point.y < -.080f)
            require(Vector3DotProduct(v.normal,next.normal) > .65f,"sharp crease across the nape");
        if (std::ranges::binary_search(edges,std::pair{b,a})) continue;
        ++open;
        const V p = v.point+offset;
        require(std::abs(v.point.y-bottom) < .00001f && v.parentWeight == 1,
                "open skin edge above the neck base");
        const float x = p.x/.053f, z = (p.z-.008f)/.045f;
        require(p.y > h*.46f && p.y < h*.563f && x*x+z*z < 1,"neck base outside collar");
    }
    require(open == 26,"missing or capped neck base");
    return chin;
}

void checkBrows(const Parts &head) {
    Parts skin;
    for (const auto &surface : head.surfaces)
        if (surface.finish == Finish::Skin) skin.surfaces.push_back(surface);
    const auto mesh = tessellate(skin).opaque;
    int count = 0;
    for (const auto &surface : head.surfaces) {
        if (surface.finish != Finish::Matte || !std::ranges::all_of(surface.vertices,[](const SurfaceVertex &v) {
            return v.point.y > .003f && v.point.y < .030f && v.point.z < -.052f;
        })) continue;
        ++count;
        for (size_t k = 0; k < surface.vertices.size(); k += 9) {
            const V origin = surface.vertices[k].point;
            float hit = 2;
            for (size_t i = 0; i < mesh.vertices.size(); i += 9)
                hit = std::min(hit,rayDistance(mesh.vertices.data()+i,origin,front*-1));
            require(hit > .0002f && hit < .0012f,"eyebrow lifts off or cuts through the forehead");
        }
    }
    require(count == 2,"missing eyebrow strips");
}

int visibleIrises(const Parts &head, const MeshData &mesh) {
    int visible = 0;
    for (const auto &eye : head.surfaces) {
        if (eye.finish != Finish::Enamel) continue;
        const auto &pupil = eye.vertices.front();
        const Color facing = closestColor(mesh,pupil.point+front,front*-1);
        require(sameColor(facing,pupil.color),"pupil hidden in front view");
        const float side = std::copysign(1.f,pupil.point.x);
        const V view = Vector3Normalize({side*.906f,.015f,-.423f});
        const Color seen = closestColor(mesh,pupil.point+view,view*-1);
        if (sameColor(seen,pupil.color)) ++visible;
    }
    return visible;
}

void checkCuffs(const Staff &staff, const StaffMesh &model) {
    for (Bone bone : {LForearm,RForearm}) {
        const MeshData &mesh = model.bones[bone];
        const float wrist = -staff.sizes[bone].y*.5f;
        bool skinBridge = false;
        for (size_t i = 0; i < mesh.vertices.size()/3; ++i) {
            const auto finish = Finish(int(mesh.uv[2*i]));
            const float distance = mesh.vertices[3*i+1]-wrist;
            if (finish == Finish::Cloth)
                require(distance >= .020f,"cloth cuts through the hand at the wrist");
            if (finish == Finish::Skin && distance >= .009f && distance <= .023f)
                skinBridge = true;
        }
        require(skinBridge,"missing exposed wrist between the hand and sleeve");
    }
}

StaffMesh checkModel(const Staff &staff) {
    StaffMesh model;
    for (int bone = 0; bone < BoneCount; ++bone) {
        V size = staff.sizes[bone];
        const Parts &body = staff.body[bone];
        require(size.x >= .05f && size.y >= .14f && size.z >= .06f,"invalid full bone size");
        require(!body.lofts.empty() || !body.surfaces.empty(),"missing bone geometry");
        for (const Surface &surface : body.surfaces) {
            require(!surface.indices.empty() && surface.indices.size()%3 == 0,"missing surface triangles");
            for (auto index : surface.indices)
                require(index < surface.vertices.size(),"invalid surface index");
            for (const auto &vertex : surface.vertices) {
                require(Vector3Length(vertex.point) < .36f,"surface is not local to the bone");
                require(std::abs(Vector3Length(vertex.normal)-1) < .001f,"invalid surface normal");
            }
        }
        for (const Piece &piece : body.pieces) {
            require(piece.size.x > 0 && piece.size.y > 0 && piece.size.z > 0,"invalid part size");
            require(Vector3Length(piece.pose.pos) < .35f,"geometry is not local to the bone");
        }
        for (const Loft &loft : body.lofts) {
            require(loft.rings.size() >= 2 && loft.sides >= 8 && loft.sides <= 36,
                    "invalid contour resolution");
            require(loft.exponent >= .45f && loft.exponent <= .95f,"invalid contour cross section");
            float previous = -.5f;
            for (const Ring &ring : loft.rings) {
                require(ring.y > previous && ring.radiusX > 0 && ring.radiusZ > 0,
                        "invalid contour ring");
                require(Vector3Length(loft.pose.point({ring.x,ring.y,ring.z})) < .36f,
                        "contour is not local to the bone");
                previous = ring.y;
            }
        }
        Geometry geometry = tessellate(body);
        require(geometry.opaque.triangles() > 0,"bone produces no opaque geometry");
        require(geometry.marks.size() == body.marks.size(),"printed mark was lost in tessellation");
        model.total += geometry.opaque.triangles()+geometry.glass.triangles();
        model.bones[bone] = std::move(geometry.opaque);
    }
    for (int shoe : {LeftShoe,RightShoe}) {
        model.bones[shoe] = tessellate(staff.body[shoe]).opaque;
        model.total += model.bones[shoe].triangles();
    }
    require(model.total <= 26000,"staff triangle budget exceeded");
    const auto &head = model.bones[Head];
    const float headWidth = extent(head,{},V{1,0,0})+extent(head,{},V{-1,0,0});
    const float chin = checkNeck(staff);
    const float headHeight = extent(head,{},up)-chin;
    require(headWidth > .136f && headWidth < .220f &&
            headHeight > .178f && headHeight < .265f,"head silhouette is outside the adult scale");
    checkHair(staff.body[Head]);
    checkBrows(staff.body[Head]);
    checkCuffs(staff,model);
    require(std::ranges::any_of(staff.body[Chest].marks,[](const Imprint &mark) {
        return mark.text == "STAFF" && rotate(mark.pose.rot,V{0,0,1}).z < -.9f;
    }),"staff badge does not face the player");
    return model;
}

void checkJoint(const Staff &staff, const Skeleton &pose, Bone upper, Bone lower) {
    const V a = pose[upper].point({0,-staff.sizes[upper].y*.5f,0});
    const V b = pose[lower].point({0,staff.sizes[lower].y*.5f,0});
    require(near(a,b,1e-4f),"limb joint separates");
}

void checkPose(const Staff &staff, const Skeleton &pose) {
    for (const auto &bone : pose) {
        require(Vector3Length(bone.pos) < 3,"non-finite or misplaced bone");
        require(std::abs(QuaternionLength(bone.rot)-1) < 1e-4f,"invalid bone rotation");
    }
    checkJoint(staff,pose,LArm,LForearm);
    checkJoint(staff,pose,RArm,RForearm);
    for (Bone forearm : {LForearm,RForearm}) {
        const V upper = rotate(pose[forearm-1].rot,up);
        const V lower = rotate(pose[forearm].rot,up);
        require(Vector3DotProduct(upper,lower) >= std::cos(150*DEG2RAD),"elbow exceeds its hinge limit");
    }
    checkJoint(staff,pose,LThigh,LShin);
    checkJoint(staff,pose,RThigh,RShin);
}

void checkFeet(const Staff &staff, const StaffMesh &mesh, const Skeleton &pose) {
    for (Bone shin : {LShin,RShin}) {
        const Pose shoe{pose[shin].point({0,-staff.sizes[shin].y*.5f,0}),pose[Hips].rot};
        const float foot = -extent(mesh.bones[shin==LShin ? LeftShoe : RightShoe],shoe,{0,-1,0});
        require(foot >= -.001f && foot < .032f,"foot is outside its step height");
    }
}

void checkContinuity(const Skeleton &before, const Skeleton &after, Duty duty, int frame) {
    for (int bone = 0; bone < BoneCount; ++bone) {
        if (!near(before[bone].pos,after[bone].pos,.013f))
            std::cerr << status(duty) << " " << frame << " bone " << bone << " " << Vector3Distance(before[bone].pos,after[bone].pos) << '\n';
        require(near(before[bone].pos,after[bone].pos,.013f),"position changes abruptly");
        if (!near(before[bone].rot,after[bone].rot,.18f)) {
            std::cerr << "Duty " << status(duty) << ", frame " << frame << ", bone " << bone << '\n';
            require(false,"rotation changes abruptly");
        }
    }
}

V fingertip(const Staff &staff, const Skeleton &pose, Bone forearm) {
    return pose[forearm].point({0,-staff.sizes[forearm].y*.5f-.082f,-.013f});
}

void checkHandSignal(const Staff &staff, const Skeleton &bones) {
    const auto &hand = bones[RForearm];
    const float wrist = -staff.sizes[RForearm].y*.5f;
    const Pose &chest = bones[Chest];
    const V tip = fingertip(staff,bones,RForearm);
    require(chest.local(tip).y > .29f,"question hand stays down");
    for (float distance : {0.f,.040f,.091f}) {
        const V point = hand.point({0,wrist-distance,-.013f});
        require(chest.local(point).x > .27f && Vector3Distance(point,bones[Head].pos) > .25f,
                "raised hand overlaps the head");
    }
}

void checkCarry(const Staff &staff, const Skeleton &bones, Duty duty) {
    const auto carry = staffPropPose(bones,duty);
    const bool permission = duty == Duty::Permission;
    require(carry && carry->prop == (permission ? StaffProp::RequestClipboard : StaffProp::Report),
            "wrong prop for the staff duty");
    for (Bone bone : {LForearm,RForearm}) {
        const V palm = bones[bone].point({0,-staff.sizes[bone].y*.5f-.040f,-.009f});
        const V onPage = carry->pose.local(palm);
        require(std::abs(onPage.x) > .079f && std::abs(onPage.x) < .156f &&
                std::abs(onPage.z) < .011f && onPage.y < -.040f,
                "prop does not meet the hands");
    }
    const V normal = rotate(carry->pose.rot,V{0,0,1});
    const V ahead = rotate(bones[Chest].rot,front);
    require(Vector3DotProduct(normal,ahead) > .83f || !permission,"clipboard does not face outward");
    require(Vector3DotProduct(normal,rotate(bones[Chest].rot,up)) > .48f || permission,
            "report does not face the reader");
    require(!staffPropPose(bones,duty,true) && !staffPropPose(bones,Duty::Working),
            "a released prop remains visible");

    // Sample the sheet near the lip during the sit-to-stand motion.
    const float halfHeight = permission ? .154f : .095f;
    for (float x : {-.130f,-.065f,0.f,.065f,.130f}) {
        for (int row = -12; row <= 12; ++row) {
            const V point = carry->pose.point({x,halfHeight*float(row)/12,.006f});
            if (point.z < -.291f && point.y >= .725f && point.y <= .759f) {
                std::cerr << status(duty) << ": lip at " << point.y << ", " << point.z
                          << "; hips " << bones[Hips].pos.y << ", " << bones[Hips].pos.z << '\n';
                require(false,"carried sheet crosses the desktop");
            }
        }
    }
}

void checkProps() {
    for (StaffProp type : {StaffProp::RequestClipboard,StaffProp::Report}) {
        const Geometry mesh = tessellate(makeStaffProp(type));
        require(mesh.opaque.triangles() > 200 && mesh.opaque.triangles() < 2400,
                "prop has no readable detail or exceeds its mesh budget");
        require(mesh.glass.triangles() == 0 && mesh.marks.size() >= 3,"prop has no printed face");
    }
    require(!staffPropPose({},Duty::Standby),"an invalid skeleton carries a report");
}

void checkSeatTransfer(Person person, const Staff &staff, const StaffMesh &mesh) {
    person.duty = Duty::Permission;
    auto last = animate(person,{},0,0,0,0);
    for (int frame=1; frame<=300; ++frame) {
        const float phase = float(std::min(frame,300-frame))/150;
        const auto pose = animate(person,{},frame/120.,phase,0,0);
        checkPose(staff,pose);
        checkCarry(staff,pose,person.duty);
        for (int i=0; i<BoneCount; ++i) {
            require(Vector3Distance(last[i].pos,pose[i].pos)<.022f,"joint jumps during seat transfer");
            require(std::abs(Vector4DotProduct(last[i].rot,pose[i].rot))>.995f,"joint turns abruptly during seat transfer");
        }
        const float lift = pose[Hips].pos.y-last[Hips].pos.y;
        require(frame<=150 ? lift>=0 : lift<=0,"hips rock during seat transfer");
        if (phase<=.32f) require(pose[Hips].pos.y<.576f,"hips lift before both feet plant");
        if (phase>=.32f) {
            for (Bone shin : {LShin,RShin}) {
                const V ankle = pose[shin].point({0,-staff.sizes[shin].y*.5f,0});
                require(std::abs(ankle.z+.235f)<.001f && std::abs(ankle.y-.065f)<.001f,"foot slides or hangs during lift");
            }
            if (frame%10==0) checkFeet(staff,mesh,pose);
        }
        if (frame==60) {
            require(pose[Head].pos.z<-.21f && pose[Hips].pos.z<-.09f,"weight stays behind the feet");
            require(chairTravel(phase)>0,"chair does not clear the legs");
        }
        if (frame==150) {
            const auto paper = staffPropPose(pose,person.duty);
            require(paper && paper->pose.pos.y>pose[Chest].pos.y,"request stays below chest height");
        }
        last = pose;
    }
}

void checkKeyPresses(const char *id, int expectedLeft, int expectedRight) {
    currentPerson = id;
    Person person;
    person.id = id;
    person.duty = Duty::Working;
    const Staff staff = makeStaff(person);
    Employee employee{};
    employee.initialized = employee.connected = true;
    employee.last = person.duty;
    employee.sizes = staff.sizes;
    const Pose seat{{1,.42f,2},ry(.9f)};
    employee.bones = animate(person,seat,0,0,0,0);
    auto touching = [&](Bone hand) {
        const float wrist = -staff.sizes[hand].y*.5f;
        for (const auto &surface : staff.body[hand].surfaces)
            for (const auto &vertex : surface.vertices)
                if (vertex.point.y < wrist-.060f && employee.bones[hand].point(vertex.point).y <= seat.pos.y+keyTop)
                    return true;
        return false;
    };
    int left = 0, right = 0, quiet = 0, longest = 0;
    // Sample one full reading cycle, including the gradual slowdown on each side of the pause.
    constexpr double cycle = 2*PI/.91;
    for (int frame=1; frame<=829; ++frame) {
        const bool leftDown = touching(LForearm), rightDown = touching(RForearm);
        const auto previous = employee.bones;
        employee.bones = animate(person,seat,frame*cycle/829,0,0,0);
        ++quiet;
        for (Bone hand : {LForearm,RForearm}) {
            const bool down = hand==LForearm ? leftDown : rightDown;
            auto press = [&] { return employee.keyPress(hand,previous[hand],seat.pos.y); };
            const auto point = press();
            require(bool(point)==(!down && touching(hand)),"key sound differs from finger mesh contact");
            if (!point) continue;
            const V local = seat.local(*point);
            require(std::abs(local.x)<.149f && std::abs(local.z+.47f)<.056f,"sound outside keyboard");
            ++(hand==LForearm ? left : right);
            quiet = 0;
            employee.last = Duty::Standby;
            require(!press(),"idle employee sounds a key");
            employee.last = Duty::Working;
            employee.connected = false;
            require(!press(),"offline employee sounds a key");
            employee.connected = true;
            employee.wasFallen = true;
            require(!press(),"fallen employee sounds a key");
            employee.wasFallen = false;
        }
        longest = std::max(longest,quiet);
    }
    require(left==expectedLeft && right==expectedRight,"unexpected number of key presses");
    require(longest>=100,"reading pause is not silent");
}

void checkActions(Person person, const Staff &staff) {
    person.duty = Duty::Working;
    const auto working = animate(person,{},.7,0,0,0);
    for (Bone hand : {LForearm,RForearm}) {
        const V tip = fingertip(staff,working,hand);
        require(std::abs(tip.x) < .218f && tip.y > .74f && tip.y < .84f && tip.z > -.54f && tip.z < -.408f,
                "typing hand misses the keyboard");
    }
    bool leftDown = false, rightDown = false;
    for (int frame=0; frame<160; ++frame) {
        const auto typing = animate(person,{},frame*.025,0,0,0);
        const V left = fingertip(staff,typing,LForearm);
        const V right = fingertip(staff,typing,RForearm);
        for (V tip : {left,right})
            require(std::abs(tip.x)<.149f && std::abs(tip.z+.47f)<.056f,"typing outside key rows");
        leftDown |= left.y < keyTop+.008f && right.y > left.y+.018f;
        rightDown |= right.y < keyTop+.008f && left.y > right.y+.018f;
    }
    require(leftDown && rightDown,"hands do not alternate key presses");
    person.duty = Duty::Retrying;
    const auto retry = animate(person,{},.7,0,0,0);
    const V mouse = fingertip(staff,retry,RForearm);
    require(mouse.x > .275f && mouse.x < .403f && mouse.y > .75f && mouse.y < .87f &&
            mouse.z > -.56f && mouse.z < -.43f,"mouse hand misses the mouse");
    person.duty = Duty::Permission;
    const auto request = animate(person,{},.7,0,0,0);
    checkCarry(staff,request,person.duty);
    person.duty = Duty::Question;
    const auto question = animate(person,{},.7,0,0,0);
    checkHandSignal(staff,question);
    person.duty = Duty::Failed;
    const auto failed = animate(person,{},.7,0,0,0);
    require(failed[Head].pos.z < working[Head].pos.z-.04f,"failure does not slump");
    require(rotate(failed[Head].rot,front).y < rotate(working[Head].rot,front).y-.13f,
            "failure does not lower the gaze");
    person.duty = Duty::Standby;
    const auto idle = animate(person,{},.7,1,0,0);
    const auto look = animate(person,{},.7,1,.65f,0);
    const auto recoil = animate(person,{},.7,1,0,1);
    checkCarry(staff,idle,person.duty);
    require(rotate(look[Head].rot,front).x < rotate(idle[Head].rot,front).x-.42f,"look does not turn the face");
    require(recoil[Head].pos.z > idle[Head].pos.z+.06f,"flinch does not pull the head back");
}

} // namespace

int main() {
    checkProps();
    checkKeyPresses("test-staff",15,16);
    checkKeyPresses("staff-0",15,15);
    checkKeyPresses("staff-40",15,16);
    int peakTriangles = 0;
    int profileIrises = 0;
    for (int i = 0; i < 80; ++i) {
        Person person;
        person.id = "staff-"+std::to_string(i);
        currentPerson = person.id;
        const Staff model = makeStaff(person);
        const StaffMesh mesh = checkModel(model);
        peakTriangles = std::max(peakTriangles,mesh.total);
        profileIrises += visibleIrises(model.body[Head],mesh.bones[Head]);
        checkActions(person,model);
        checkSeatTransfer(person,model,mesh);

        Person renamed = person;
        renamed.name = "New name";
        renamed.agent = "another agent";
        renamed.model = "another model";
        renamed.slot = 100;
        renamed.duty = Duty::Failed;
        require(same(model,makeStaff(renamed)),"mutable metadata changes the employee model");
        renamed.id += "-different";
        require(!same(model,makeStaff(renamed)),"different IDs share an employee model");

        const Pose seat{{3,4,5},ry(.78f)};
        const auto local = animate(person,{},.61,.3f,-.5f,.2f);
        const auto world = animate(person,seat,.61,.3f,-.5f,.2f);
        for (int bone = 0; bone < BoneCount; ++bone) {
            require(near(world[bone].pos,seat.point(local[bone].pos)) &&
                    near(world[bone].rot,compose(seat.rot,local[bone].rot)),"seat frame is not applied");
        }
        for (Duty duty : {Duty::Standby,Duty::Permission}) {
            person.duty = duty;
            const auto pose = staffPropPose(animate(person,{},.61,.3f,-.5f,.2f),duty);
            const auto turned = staffPropPose(animate(person,seat,.61,.3f,-.5f,.2f),duty);
            require(pose && turned && near(turned->pose.pos,seat.point(pose->pose.pos)) &&
                    near(turned->pose.rot,compose(seat.rot,pose->pose.rot)),"prop does not follow the employee");
        }
        person.duty = Duty::Standby;

        const auto seated = animate(person,{},0,0,0,0);
        const auto standing = animate(person,{},0,1,0,0);
        require(std::abs(seated[Hips].pos.y-model.sizes[Hips].y*.5f-.49f) < .010f,"misses chair height");
        const float top = extent(mesh.bones[Head],standing[Head],up);
        require(top > 1.43f && top < 1.90f,"standing height is outside the adult scale");
        checkFeet(model,mesh,seated);
        checkFeet(model,mesh,standing);

        for (Duty duty : {Duty::Standby,Duty::Working,Duty::Testing,Duty::Permission,Duty::Question,
                          Duty::Retrying,Duty::Failed,Duty::Interrupted}) {
            person.duty = duty;
            person.running = i % 2 == 0;
            for (int frame = 0; frame <= 50; ++frame) {
                const double time = double(frame)*.117;
                const float stand = float(frame)/50;
                const float look = std::sin(float(time))*.9f;
                const float flinch = (.5f+.5f*std::cos(float(time)*1.8f))*.8f;
                const auto a = animate(person,{},time,stand,look,flinch);
                const auto b = animate(person,{},time+.002,std::min(1.0f,stand+.002f),look-.003f,flinch+.002f);
                checkPose(model,a);
                if (frame % 5 == 0) {
                    checkFeet(model,mesh,a);
                    if (duty == Duty::Question) checkHandSignal(model,a);
                    if (duty == Duty::Permission || duty == Duty::Standby) checkCarry(model,a,duty);
                }
                checkContinuity(a,b,duty,frame);
            }
        }
    }
    require(profileIrises >= 145,"irises disappear in the three-quarter profile");
    std::cout << "Staff: 80 models, peak " << peakTriangles << " triangles, "
              << profileIrises << "/160 visible irises at 65 degrees\n";
}
