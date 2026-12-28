#pragma once

#include "audio.hpp"
#include <atomic>

namespace office::mix {

inline constexpr unsigned sampleRate = 48000;
inline constexpr unsigned blockFrames = 512;

struct Stereo {
    float left = 0, right = 0;
};
using Block = std::array<Stereo, blockFrames>;

struct Scene {
    Pose listener;
    Ambience ambience;
};

struct Event {
    Sound sound;
    V pos{};
    float gain = 1;
    bool positioned = false;
};

inline float unit(float value) {
    return std::isfinite(value) ? std::clamp(value, 0.f, 1.f) : 0.f;
}

// A bank belongs to one worker. Tests can replay different scenes with the same recordings.
class Bank {
public:
    Bank();
    ~Bank();
    bool load(const std::atomic<bool> &stop);
    size_t count() const;

private:
    struct Data;
    std::unique_ptr<Data> data;
    friend class Mixer;
};

class Mixer {
public:
    explicit Mixer(const Bank &bank, Volumes levels = {});
    ~Mixer();
    void scene(Scene scene);
    void start(Event event);
    const Block &render(Volumes levels = {});

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace office::mix
