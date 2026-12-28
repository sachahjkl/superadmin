#include "mixer.hpp"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <exception>
#include <memory>
#include <span>
#include <thread>

namespace office {
namespace {

using namespace mix;

template<class Item, unsigned Capacity>
struct Queue {
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    static_assert((Capacity & (Capacity - 1)) == 0);
    std::array<Item, Capacity> entries{};
    std::atomic<unsigned> head{0}, tail{0};

    unsigned space() const {
        return Capacity - (head.load(std::memory_order_relaxed) - tail.load(std::memory_order_acquire));
    }

    void push(std::span<const Item> items) {
        if (items.size() > space()) return;
        const auto start = head.load(std::memory_order_relaxed);
        for (unsigned i = 0; i < items.size(); ++i)
            entries[(start + i) & (Capacity - 1)] = items[i];
        head.store(start + items.size(), std::memory_order_release);
    }

    template<class Read>
    unsigned pop(unsigned limit, Read read) {
        const auto start = tail.load(std::memory_order_relaxed);
        const auto count = std::min(limit, head.load(std::memory_order_acquire) - start);
        for (unsigned i = 0; i < count; ++i)
            read(i, entries[(start + i) & (Capacity - 1)]);
        tail.store(start + count, std::memory_order_release);
        return count;
    }
};

using Pcm = Queue<Stereo, 2048>;

#ifdef __EMSCRIPTEN__
// The worklet can still hold this view after the detached mixer exits.
Pcm speaker;
static_assert(sizeof(Stereo) == 2 * sizeof(float));
static_assert(sizeof(std::atomic<unsigned>) == 4);

extern "C" {
EMSCRIPTEN_KEEPALIVE Stereo *sa_web_samples() { return speaker.entries.data(); }
EMSCRIPTEN_KEEPALIVE unsigned sa_web_capacity() { return speaker.entries.size(); }
EMSCRIPTEN_KEEPALIVE std::atomic<unsigned> *sa_web_head() { return &speaker.head; }
EMSCRIPTEN_KEEPALIVE std::atomic<unsigned> *sa_web_tail() { return &speaker.tail; }
}
#endif

struct AudioState {
    static_assert(std::atomic<bool>::is_always_lock_free);
    static_assert(std::atomic<float>::is_always_lock_free);
    std::atomic<bool> stop{false}, accepting{false};
    std::atomic<float> master{1}, effects{1}, ambience{1}, radio{1}, alerts{1};
    Queue<Scene, 16> scenes;
    Queue<Event, 128> events;
    Volumes levels() const {
        return {master.load(std::memory_order_relaxed), effects.load(std::memory_order_relaxed),
                ambience.load(std::memory_order_relaxed), radio.load(std::memory_order_relaxed),
                alerts.load(std::memory_order_relaxed)};
    }
#ifdef __EMSCRIPTEN__
    Pcm &pcm = speaker;
#else
    Pcm pcm;
#endif
};

std::atomic_flag deviceClaimed = ATOMIC_FLAG_INIT;

struct DeviceClaim {
    ~DeviceClaim() { deviceClaimed.clear(std::memory_order_release); }
};

#ifndef __EMSCRIPTEN__
// raylib exposes a single audio device and its stream callback has no context argument.
std::atomic<Pcm *> callbackQueue{nullptr};
static_assert(std::atomic<Pcm *>::is_always_lock_free);

void fillStream(void *buffer, unsigned frames) {
    auto output = static_cast<float *>(buffer);
    const auto pcm = callbackQueue.load(std::memory_order_acquire);
    const auto received = pcm ? pcm->pop(frames, [output](unsigned i, Stereo sample) {
        output[2*i] = sample.left;
        output[2*i+1] = sample.right;
    }) : 0;
    std::fill(output + 2*received, output + 2*frames, 0.f);
}

struct Device {
    ~Device() { CloseAudioDevice(); }
};

struct Stream {
    AudioStream value;
    ~Stream() {
        StopAudioStream(value);
        SetAudioStreamCallback(value, nullptr);
        callbackQueue.store(nullptr, std::memory_order_release);
        UnloadAudioStream(value);
    }
};
#endif

void run(AudioState &state) {
    using namespace std::chrono_literals;
    while (deviceClaimed.test_and_set(std::memory_order_acquire)) {
        if (state.stop.load(std::memory_order_acquire)) return;
        std::this_thread::sleep_for(4ms);
    }
    const DeviceClaim claim;
    if (state.stop.load(std::memory_order_acquire)) return;
#ifndef __EMSCRIPTEN__
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;
    const Device device;
    if (state.stop.load(std::memory_order_acquire)) return;
#endif

    Bank bank;
    if (!bank.load(state.stop)) return;
    Mixer mixer(bank, state.levels());

#ifndef __EMSCRIPTEN__
    const auto stream = LoadAudioStream(sampleRate, 32, 2);
    if (!IsAudioStreamValid(stream)) return;
    const Stream streamOwner{stream};
    SetAudioStreamPan(stream, 0.f);
    callbackQueue.store(&state.pcm, std::memory_order_release);
    SetAudioStreamCallback(stream, fillStream);
#endif

    const auto readScene = [&](unsigned, Scene scene) { mixer.scene(scene); };
    const auto readEvent = [&](unsigned, Event event) { mixer.start(event); };
    state.scenes.pop(16, readScene);
    state.pcm.push(mixer.render(state.levels()));
    state.pcm.push(mixer.render(state.levels()));
    if (state.stop.load(std::memory_order_acquire)) return;
    state.accepting.store(true, std::memory_order_release);
#ifndef __EMSCRIPTEN__
    PlayAudioStream(stream);
#endif

    while (!state.stop.load(std::memory_order_acquire)) {
        state.scenes.pop(16, readScene);
        state.events.pop(128, readEvent);
        if (state.pcm.space() >= 2*blockFrames)
            state.pcm.push(mixer.render(state.levels()));
        else
            std::this_thread::sleep_for(2ms);
    }
}

} // namespace

Sound impactSound(const Entity &item) {
    switch (item.contactFinish()) {
    case Finish::Metal: return Sound::Metal;
    case Finish::Plastic: case Finish::Rubber: return Sound::Plastic;
    case Finish::Ceramic: return Sound::Mug;
    case Finish::Wood: return Sound::Wood;
    case Finish::Paper: return Sound::Paper;
    default: return Sound::Thud;
    }
}

struct Audio::Impl {
    std::shared_ptr<AudioState> state = std::make_shared<AudioState>();

    Impl() {
        // A device driver can stall during startup or cleanup. Let the worker own its lifetime.
        std::thread([state = state] {
            try {
                run(*state);
            } catch (...) {
                // Allocation failure leaves the office usable without audio.
            }
            state->accepting.store(false, std::memory_order_release);
        }).detach();
    }

    ~Impl() { state->stop.store(true, std::memory_order_release); }

    void play(Event event) {
        if (event.sound >= Sound::Count || event.gain <= 0.f) return;
        if (state->accepting.load(std::memory_order_acquire))
            state->events.push(std::span{&event, 1});
    }
};

Audio::Audio(bool enabled) {
    if (!enabled) return;
    try {
        impl = std::make_unique<Impl>();
    } catch (const std::exception &) {
        // The game can continue if the worker cannot start.
    }
}

Audio::~Audio() = default;

void Audio::update(Pose listener, Ambience ambience) {
    if (!impl) return;
    ambience.office = unit(ambience.office);
    ambience.outside = unit(ambience.outside);
    ambience.washroom = unit(ambience.washroom);
    ambience.busy = unit(ambience.busy);
    ambience.motor = unit(ambience.motor);
    const Scene scene{listener, ambience};
    impl->state->scenes.push(std::span{&scene, 1});
}

void Audio::sound(Sound sound, float volume) {
    if (impl) impl->play({sound, {}, unit(volume), false});
}

void Audio::at(Sound sound, V pos, float volume) {
    if (impl) impl->play({sound, pos, unit(volume), true});
}

void Audio::volume(Volumes levels) {
    if (!impl) return;
    auto &state = *impl->state;
    state.master.store(unit(levels.master), std::memory_order_relaxed);
    state.effects.store(unit(levels.effects), std::memory_order_relaxed);
    state.ambience.store(unit(levels.ambience), std::memory_order_relaxed);
    state.radio.store(unit(levels.radio), std::memory_order_relaxed);
    state.alerts.store(unit(levels.alerts), std::memory_order_relaxed);
}

} // namespace office
