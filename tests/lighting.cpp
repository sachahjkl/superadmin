#include "../native/lighting.hpp"
#include <cassert>
#include <cmath>

using namespace office;

static int sample(const Lighting &lighting,float x,float z,int channel) {
    auto [left,top,sx,sz]=lighting.coordinates;
    const auto &field=lighting.field;
    const int i=int(std::floor((x-left)*sx*field.width));
    const int j=int(std::floor((z-top)*sz*field.height));
    assert(i>=0 && i<field.width && j>=0 && j<field.height);
    return field.rgba[4*(j*field.width+i)+channel];
}

static void executiveLighting() {
    Level room;
    addExecutive(room);
    const auto lighting=bakeLighting(room);
    for (float x : {-10.f,10.f}) {
        for (float z : {26.f,36.f,46.f}) assert(sample(lighting,x,z,3)>170);
    }
    assert(sample(lighting,0,26.2f,3)>170);
    assert(sample(lighting,0,46,3)<100);
    assert(sample(lighting,0,47.98f,3)>170);
    assert(sample(lighting,0,36,3)==0);
    for (float side : {-1.f,1.f}) {
        for (float x : {11.f,14.f,16.f}) assert(sample(lighting,side*x,wingCentre,2)>80);
        assert(sample(lighting,side*18.2f,wingCentre,3)>170);
        assert(sample(lighting,side*14,wingCentre+4,3)>170);
    }
    for (int channel : {0,1}) assert(sample(lighting,0,37,channel)==128);
    for (float z : {35.5f,37.f}) assert(sample(lighting,0,z,2)>120);
    const V arrival=room.landmarks.front().eye.pos;
    assert(sample(lighting,arrival.x,arrival.z,2)>80);

    const auto lamps=lighting.lamps({0,1.45f,37});
    int screens=0;
    for (int index : lamps) {
        const auto &light=room.lights[index];
        if (light.source==Source::Screen && room.objects.at(light.owner).use==Use::Command) ++screens;
    }
    assert(screens==15);
}

int main() {
    executiveLighting();
    Level room;
    room.lights.push_back({{0,2,-3},WHITE,9,.95f,-1,Source::Window,{0,0,1}});
    room.lights.push_back({{1,3,2},WHITE,3,.8f});
    room.lights.push_back({{1,1,1},WHITE,2,1,7,Source::Task,{0,-1,0},0});
    room.lights.push_back({{1,1,62},WHITE,2,.2f,8,Source::Screen,{0,0,1}});
    room.wall({{4,1.6f,0},ry(PI/2)},{},{8,3.2f,.1f},WHITE);
    const auto lighting=bakeLighting(room);
    assert(sample(lighting,0,-2,1)<45);
    assert(std::abs(sample(lighting,0,-4,1)-128)<2);
    assert(sample(lighting,0,3,1)>sample(lighting,0,-2,1));
    assert(sample(lighting,1,2,2)>sample(lighting,-4,2,2)+100);
    assert(sample(lighting,4,0,3)>170 && sample(lighting,2,0,3)==0);
    assert(lighting.lamps({0,0,0}).size()==1 && lighting.lamps({0,0,0})[0]==2);
    assert(lighting.lamps({1,1,62}).size()==1 && lighting.lamps({1,1,62})[0]==3);
    assert(lighting.lamps({0,0,200}).empty());
    assert(bakeLighting({}).lamps({}).empty());
    for (int i=0;i<130;++i) room.lights.push_back({{.04f*i,1,.1f*i},WHITE,2,.1f,i});
    const auto crowded=bakeLighting(room);
    assert(crowded.lamps({}).size()==48);
    assert(crowded.field.rgba==lighting.field.rgba);
}
