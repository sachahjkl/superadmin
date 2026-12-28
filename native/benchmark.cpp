#include "game.hpp"
#include <rlgl.h>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <stdexcept>

namespace office {

void Game::measure() {
    if (!options.training || !state->training) throw std::runtime_error("Performance tests require training.");
    auto &b=*benchmark;
    if (b.route<b.frames.size()) {
        const auto room=[&](const char *id) {
            auto &suites=floor->level.suites;
            auto it=std::ranges::find(suites,id,&Suite::id);
            if (it==suites.end()) throw std::runtime_error("Missing performance test office.");
            return it->entry;
        };
        const float u=std::max(0,b.step)/float(Benchmark::samples-1);
        const float yaw=.35f*std::sin(u*2*PI);
        Pose eye;
        if (b.route==0) eye=room("ses_training01").at({-.56f,1.62f,-.95f-4.9f*u},compose(ry(yaw-.11f),rx(-.09f)));
        else if (b.route==1) eye={{0,1.62f,9.85f-5.7f*u},compose(ry(yaw*2.7f),rx(.082f))};
        else eye=room("ses_training05").at({.34f,1.62f,-.9f-6.3f*u},compose(ry(yaw+.09f),rx(-.117f)));
        player.warp(eye);
        tool=b.route==1 ? Tool::Hands : Tool::Grab;
        look();
        return;
    }
    if (!b.destination.empty()) return;
    b.destination=focus=="ses_training07" ? "ses_training01" : "ses_training07";
    if (b.cold>0 && std::ranges::none_of(cache,[&](const auto &world) {
        return std::ranges::find(world->level.stations,b.destination,&Station::id)!=world->level.stations.end();
    })) throw std::runtime_error("Travel test lost its cached destination.");
    b.started=GetTime();
    visit(b.destination);
}

void Benchmark::present(const string &focus,bool arriving) {
    // Hidden windows can return from a swap while earlier frames still occupy the GPU.
    static auto finish=reinterpret_cast<void (*)()>(rlGetProcAddress("glFinish"));
    if (!finish) throw std::runtime_error("Cannot wait for the GPU during this test.");
    finish();
    const double now=GetTime();
    if (route<frames.size()) {
        if (step>=0) frames[route][step]=(now-previous)*1000;
        previous=now;
        if (++step==samples) { ++route; step=-warmup; }
        return;
    }
    // Include the first complete frame from the destination in the travel time.
    const double elapsed=(now-started)*1000;
    if (elapsed>20000) throw std::runtime_error("Travel test did not reach "+destination);
    if (arriving || destination!=focus) return;
    if (!cold) cold=elapsed;
    else jumps[jump++]=elapsed;
    destination.clear();
}

void Benchmark::report() const {
    auto getString=reinterpret_cast<const unsigned char *(*)(unsigned)>(rlGetProcAddress("glGetString"));
    const auto *gpu=getString ? getString(0x1f01) : nullptr;
    std::printf("Training: %d x %d, %s\n",GetRenderWidth(),GetRenderHeight(),
                gpu ? reinterpret_cast<const char *>(gpu) : "OpenGL");
    auto summary=[](const char *label,auto times,bool rate) {
        std::sort(times.begin(),times.end());
        const double mean=std::accumulate(times.begin(),times.end(),0.)/times.size();
        std::printf("%s (%zu): median %.2f ms, p95 %.2f ms, max %.2f ms",label,times.size(),
                    (times[times.size()/2-1]+times[times.size()/2])*.5,times[(times.size()*95-1)/100],times.back());
        if (rate && mean>0) std::printf(", %.1f FPS",1000./mean);
        std::putchar('\n');
    };
    const char *names[]={"Office","Atrium","Team"};
    for (size_t i=0;i<frames.size();++i) summary(names[i],frames[i],true);
    std::printf("First visit: %.2f ms\n",cold);
    summary("Cached visits",jumps,false);
}

} // namespace office
