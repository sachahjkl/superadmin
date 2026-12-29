#include "scene.hpp"
#include "cart.hpp"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <numbers>
#include <set>

using namespace office;

namespace {

void require(bool condition, string_view name, string_view message) {
    if (condition) return;
    std::cerr << name << ": " << message << '\n';
    std::exit(EXIT_FAILURE);
}

bool finite(V value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

bool same(V a, V b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

bool same(Q a, Q b) {
    return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
}

struct Extents {
    static constexpr float infinity = std::numeric_limits<float>::infinity();
    V lower{infinity,infinity,infinity};
    V upper{-infinity,-infinity,-infinity};

    void include(V point) {
        lower = {std::min(lower.x,point.x),std::min(lower.y,point.y),std::min(lower.z,point.z)};
        upper = {std::max(upper.x,point.x),std::max(upper.y,point.y),std::max(upper.z,point.z)};
    }

    void include(const Loft &loft, const Loft &original, string_view name) {
        require(same(loft.pose.pos,original.pose.pos) && same(loft.pose.rot,original.pose.rot) &&
                loft.rings.size() == original.rings.size() && loft.sides == original.sides &&
                loft.exponent == original.exponent,name,"placement changed the loft");
        require(loft.rings.size() >= 2 && loft.sides >= 3 && loft.exponent > 0 && loft.exponent < 2,
                name,"invalid loft profile");
        require(std::abs(QuaternionLength(loft.pose.rot)-1) < .0001f,name,"invalid loft rotation");
        const auto power = [&](double value) {
            if (std::abs(value) < 1e-12) return 0.f;
            return float(std::copysign(std::pow(std::abs(value),loft.exponent),value));
        };
        float previous = -infinity;
        for (size_t i = 0; i < loft.rings.size(); ++i) {
            const Ring &r = loft.rings[i], &other = original.rings[i];
            require(r.y > previous && r.radiusX > 0 && r.radiusZ > 0,name,"invalid loft section");
            require(r.x == other.x && r.y == other.y && r.z == other.z && r.turn == other.turn &&
                    r.radiusX == other.radiusX && r.radiusZ == other.radiusZ,name,"loft section moved");
            previous = r.y;
            const Pose section = loft.pose.at({r.x,r.y,r.z},ry(r.turn));
            for (int j = 0; j < loft.sides; ++j) {
                const double angle = 2*std::numbers::pi*j/loft.sides;
                const V point = section.point({r.radiusX*power(std::cos(angle)),0,r.radiusZ*power(std::sin(angle))});
                require(finite(point),name,"invalid loft vertex");
                include(point);
            }
        }
    }

    void include(const Piece &piece) {
        const V half = piece.size*0.5f;
        switch (piece.shape) {
            case Shape::Box:
                for (float x : {-half.x,half.x}) {
                    for (float y : {-half.y,half.y}) {
                        for (float z : {-half.z,half.z}) include(piece.pose.point({x,y,z}));
                    }
                }
                break;
            case Shape::Cylinder:
                for (int i = 0; i < piece.sides; ++i) {
                    const float angle = 2*PI*i/piece.sides;
                    const float x = half.x*std::cos(angle), z = half.z*std::sin(angle);
                    include(piece.pose.point({x,-half.y,z}));
                    include(piece.pose.point({x*piece.topRatio,half.y,z*piece.topRatio}));
                }
                break;
            case Shape::Sphere: {
                const V x = rotate(piece.pose.rot,{half.x,0,0});
                const V y = rotate(piece.pose.rot,{0,half.y,0});
                const V z = rotate(piece.pose.rot,{0,0,half.z});
                const V radius{Vector3Length({x.x,y.x,z.x}),Vector3Length({x.y,y.y,z.y}),
                               Vector3Length({x.z,y.z,z.z})};
                include(piece.pose.pos-radius);
                include(piece.pose.pos+radius);
                break;
            }
        }
    }
};

bool checkProp(const string &name) {
    const Pose centre{{19.2f,-4.5f,31.0f},{0.5f,-0.5f,0.5f,-0.5f}};
    const string key = "test/07/"+name;
    const Entity placed = makeProp(name,key,centre);
    const Entity origin = makeProp(name,"other",{});
    require(placed.key == key && placed.label == name,name,"prop identity changed");
    require(same(placed.bounds.pose.pos,centre.pos) && same(placed.bounds.pose.rot,centre.rot),
            name,"centre pose changed");
    require(same(placed.bounds.size,origin.bounds.size),name,"placement changed the dimensions");
    const V size = placed.bounds.size;
    require(finite(size) && size.x > 0 && size.y > 0 && size.z > 0,name,"invalid dimensions");
    require(placed.solid && std::isfinite(placed.mass) && placed.mass > 0,name,"prop is not movable");
    require(placed.parts.pieces.size()+placed.parts.lofts.size() >= 5 || !placed.parts.surfaces.empty(),
            name,"missing geometry");
    require(placed.parts.surfaces.size() == origin.parts.surfaces.size(),name,"placement changed the surface count");
    require(placed.parts.lofts.size() == origin.parts.lofts.size(),name,"placement changed the loft count");
    require(placed.parts.pieces.size() == origin.parts.pieces.size(),name,"placement changed the part count");
    Extents bounds;
    for (size_t i = 0; i < placed.parts.pieces.size(); ++i) {
        const Piece &part = placed.parts.pieces[i];
        const Piece &original = origin.parts.pieces[i];
        require(same(part.pose.pos,original.pose.pos) && same(part.pose.rot,original.pose.rot) &&
                same(part.size,original.size),name,"a part depends on the world pose");
        const Q q = part.pose.rot;
        require(std::abs(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w-1) < 0.0001f,name,"invalid part rotation");
        require(finite(part.pose.pos) && finite(part.size) &&
                part.size.x > 0 && part.size.y > 0 && part.size.z > 0,name,"invalid part dimensions or pose");
        require(std::isfinite(part.topRatio) && part.topRatio >= 0 &&
                part.sides >= 3,name,"invalid part profile");
        require(std::isfinite(part.bevel) && part.bevel >= 0 &&
                part.bevel <= std::min({part.size.x,part.size.y,part.size.z})*0.5f,
                name,"invalid bevel");
        bounds.include(part);
    }
    for (size_t i = 0; i < placed.parts.surfaces.size(); ++i) {
        const Surface &surface = placed.parts.surfaces[i], &original = origin.parts.surfaces[i];
        require(surface.vertices.size() == original.vertices.size() && surface.indices == original.indices &&
                surface.finish == original.finish,name,"placement changed an indexed surface");
        require(!surface.indices.empty() && surface.indices.size()%3 == 0,name,"missing surface triangles");
        for (auto index : surface.indices) {
            require(index < surface.vertices.size(),name,"invalid surface index");
            const auto &v = surface.vertices[index];
            require(finite(v.point) && finite(v.normal) && std::abs(Vector3LengthSqr(v.normal)-1)<.001f,
                    name,"invalid surface vertex");
            require(same(v.point,original.vertices[index].point) && same(v.normal,original.vertices[index].normal),
                    name,"surface depends on the world pose");
            bounds.include(v.point);
        }
    }
    if (placed.use == Use::Seat) {
        require(std::abs(bounds.lower.y+size.y*.5f) < .001f && bounds.upper.y > .45f,
                name,"chair collider does not include the wheels or back");
    }
    for (size_t i = 0; i < placed.parts.lofts.size(); ++i)
        bounds.include(placed.parts.lofts[i],origin.parts.lofts[i],name);
    const float lower[] = {bounds.lower.x,bounds.lower.y,bounds.lower.z};
    const float upper[] = {bounds.upper.x,bounds.upper.y,bounds.upper.z};
    const float dimensions[] = {size.x,size.y,size.z};
    bool fits = true;
    for (int i = 0; i < 3; ++i) {
        const float half = dimensions[i]*0.5f;
        if (lower[i] < -half-0.0002f || upper[i] > half+0.0002f) {
            std::cerr << name << ": axis " << i << " spans [" << lower[i] << ", " << upper[i]
                      << "] outside [" << -half << ", " << half << "]\n";
            fits = false;
        }
        require(upper[i]-lower[i] >= dimensions[i]*0.65f,name,"bounds greatly exceed the geometry");
        require(std::abs(upper[i]+lower[i]) <= dimensions[i]*0.28f,name,"geometry is off centre");
    }
    return fits;
}

} // namespace

int main() {
    const vector<string> names = propNames();
    const std::set<string> unique(names.begin(),names.end());
    require(names.size() == 23 && unique.size() == names.size() && names.back() == cart::name,
            "Catalog","expected 23 unique props ending with Grumbo's cart");

    const auto prints = printNames();
    require(prints.size() == names.size()+2 && prints[0] == "Spring duck" &&
            prints[1] == "Froment cable drum" && std::equal(names.begin(),names.end(),prints.begin()+2),
            "Printer","expected prototypes followed by the stock catalogue");
    for (auto name : {springDuck,cableDrum}) {
        const Entity prototype = makeProp(name,"print",{});
        require(!unique.contains(string(name)) && prototype.model == name && prototype.use == Use::None &&
                prototype.bounds.size.x < .74f && prototype.bounds.size.z < .74f,
                name,"expected a printer-only object that fits the bed");
    }
    const auto duck = makeProp(springDuck,"duck",{});
    const auto drum = makeProp(cableDrum,"drum",{});
    require(duck.contactFinish() == Finish::Rubber && duck.bounds.size.y > .5f,springDuck,"expected oversized rubber duck");
    require(drum.contactFinish() == Finish::Metal && drum.mass > 12 && drum.bounds.size.y == drum.bounds.size.z,
            cableDrum,"expected heavy metal wheel");

    struct Expected { string_view name; Use use; Finish material; };
    const Expected required[] = {
        {"Coffee mug",Use::Coffee,Finish::Ceramic}, {"Office chair",Use::Seat,Finish::Metal},
        {"Cardboard box",Use::None,Finish::Paper}, {"Traffic cone",Use::None,Finish::Plastic},
        {"Soda can",Use::None,Finish::Metal}, {"Paper plane",Use::Paper,Finish::Paper},
        {"Potted plant",Use::Plant,Finish::Ceramic}, {"Water cooler",Use::Fountain,Finish::Plastic},
        {"Vending machine",Use::Vending,Finish::Metal}, {"Toilet",Use::Toilet,Finish::Ceramic},
        {"Beach ball",Use::None,Finish::Plastic}, {"Desk fan",Use::Fan,Finish::Metal},
        {"Task lamp",Use::Lamp,Finish::Metal}, {"Wastebasket",Use::Bin,Finish::Metal},
        {"Desk radio",Use::Radio,Finish::Metal}, {"CRT monitor",Use::None,Finish::Plastic},
        {"Desk telephone",Use::None,Finish::Plastic}, {"Stapler",Use::None,Finish::Metal},
        {"Floppy disk",Use::None,Finish::Plastic}, {"Roller briefcase",Use::None,Finish::Leather},
        {"Rubber duck",Use::None,Finish::Rubber}, {"Fire extinguisher",Use::None,Finish::Metal},
        {cart::name,Use::Cart,Finish::Metal}
    };
    for (const auto &expected : required) {
        require(unique.contains(string(expected.name)),expected.name,"missing catalog entry");
        const Entity entity = makeProp(expected.name,"required",{});
        require(entity.use == expected.use,expected.name,"incorrect use");
        require(entity.contactFinish() == expected.material,expected.name,"incorrect contact material");
    }

    const Entity trolley = makeProp(cart::name,"cart",{});
    require(same(trolley.bounds.size,cart::size) && trolley.mass == cart::mass,
            cart::name,"incorrect cart dimensions or mass");
    bool mat = false, handle = false, bell = false;
    for (const Piece &piece : trolley.parts.pieces) {
        Extents box;
        box.include(piece);
        if (box.lower.x < .38f && box.upper.x > -.38f && box.lower.z < cart::handle.z-.061f) {
            require(box.upper.y <= cart::deck+.0001f,cart::name,"obstruction above the loading deck");
            if (piece.finish == Finish::Rubber && piece.size.z > 1.1f &&
                std::abs(box.upper.y-cart::deck) < .0001f) mat = true;
        }
        if (same(piece.pose.pos,cart::handle) && piece.size.y > .65f) handle = true;
    }
    for (const Loft &part : trolley.parts.lofts)
        if (same(part.pose.pos,cart::bell) && part.finish == Finish::Enamel) bell = true;
    require(mat && handle && bell,cart::name,"missing mat, handle or bell at its contact point");
    for (float x : {-cart::wheel.x,cart::wheel.x}) for (float z : {-cart::wheel.z,cart::wheel.z}) {
        bool grounded = false;
        for (const Loft &part : trolley.parts.lofts) {
            if (part.finish != Finish::Rubber || !same(part.pose.pos,{x,cart::wheel.y,z})) continue;
            Extents tyre;
            tyre.include(part,part,cart::name);
            grounded = std::abs(tyre.lower.y-cart::floor) < .0001f;
        }
        require(grounded,cart::name,"missing wheel at floor height");
    }

    const Entity soda = makeProp("Soda can","soda",{});
    const Entity toilet = makeProp("Toilet","toilet",{});
    const Entity vending = makeProp("Vending machine","vending",{});
    require(soda.bounds.size.y >= 0.1f && soda.bounds.size.y <= 0.15f,
            soda.label,"can height is outside the desk scale");
    require(toilet.bounds.size.y >= 0.7f && toilet.bounds.size.y <= 0.9f && toilet.mass > soda.mass,
            toilet.label,"toilet scale is incorrect");
    require(vending.bounds.size.y >= 1.65f && vending.bounds.size.y <= 2.0f && vending.mass > toilet.mass,
            vending.label,"vending machine scale is incorrect");

    const Entity empty = makeProp("Unknown prop","unknown",{{1,2,3},identity});
    require(empty.key == "unknown" && same(empty.bounds.pose.pos,{1,2,3}) &&
            !empty.solid && empty.mass == 0 && empty.parts.pieces.empty(),"Catalog","unknown prop has geometry");
    bool fits = true;
    for (const auto &name : prints) {
        if (!checkProp(name)) fits = false;
    }
    if (!fits) return EXIT_FAILURE;
    std::cout << prints.size() << " printable props passed\n";
}
