#include "mixer.hpp"

#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

using namespace std::chrono_literals;

namespace {

using office::Audio;
using office::Sound;
using Clock = std::chrono::steady_clock;

struct TestDevice {
    std::mutex mutex;
    std::condition_variable changed;
    std::thread::id worker;
    AudioCallback callback = nullptr;
    unsigned opened = 0, closed = 0, checked = 0;
    bool available = true;
    bool playing = false, releasePlay = false;
    bool holdInit = false;

    void assertWorker() const {
        assert(worker == std::this_thread::get_id());
    }

    template<class Predicate>
    void wait(Predicate ready) {
        std::unique_lock lock(mutex);
        if (!changed.wait_for(lock, 5s, ready)) std::abort();
    }
};

TestDevice device;
const auto gameThread = std::this_thread::get_id();

void disabledAudio() {
    Audio audio(false);
    audio.update({}, {.office=1.f, .radio=true});
    audio.sound(Sound::Request);
    audio.at(Sound::Gun, {2.f, 1.f, -1.f});
    audio.volume({.master=.5f});

    const std::lock_guard lock(device.mutex);
    assert(device.opened == 0);
    assert(device.closed == 0);
}

void missingDevice() {
    {
        const std::lock_guard lock(device.mutex);
        device.available = false;
    }
    {
        Audio audio(true);
        device.wait([] { return device.checked == 1; });
        audio.update({}, {.outside=1.f});
        audio.sound(Sound::Land);
        audio.at(Sound::ShortCircuit, {1.f, 0.f, 0.f});
        audio.sound(Sound::Defibrillator);
    }
    const std::lock_guard lock(device.mutex);
    assert(device.opened == 1);
    assert(device.closed == 0);
    assert(!device.playing);
    device.available = true;
}

void shutdownDuringInit() {
    {
        const std::lock_guard lock(device.mutex);
        device.holdInit = true;
    }
    {
        Audio audio(true);
        device.wait([] { return device.opened == 2; });
    }
    {
        const std::lock_guard lock(device.mutex);
        device.holdInit = false;
        device.changed.notify_all();
    }
    device.wait([] { return device.closed == 1; });
    const std::lock_guard lock(device.mutex);
    assert(!device.playing);
}

using namespace office::mix;
using office::Volumes;
using office::Ambience;
using office::Pose;
using office::V;
using Samples = std::vector<Stereo>;
constexpr unsigned ms = sampleRate / 1000;

Samples record(Mixer &mixer, unsigned duration, Volumes levels = {}) {
    Samples output;
    output.reserve(duration * ms + blockFrames);
    while (output.size() < duration * ms) {
        const auto &block = mixer.render(levels);
        for (auto frame : block) {
            assert(std::isfinite(frame.left) && std::isfinite(frame.right));
            assert(std::max(std::abs(frame.left), std::abs(frame.right)) <= .91001f);
        }
        output.insert(output.end(), block.begin(), block.end());
    }
    return output;
}

Samples cue(const Bank &bank, Event event, unsigned duration, Scene scene = {}, Volumes levels = {}) {
    Mixer mixer(bank, levels);
    mixer.scene(scene);
    mixer.start(event);
    return record(mixer, duration, levels);
}

double energy(const Samples &samples, unsigned first, unsigned end, bool right = false) {
    double sum = 0;
    assert(first < end && end * ms <= samples.size());
    for (unsigned i = first * ms; i < end * ms; ++i) {
        const float value = right ? samples[i].right : samples[i].left;
        sum += value * value;
    }
    return sum / ((end - first) * ms);
}

void materials() {
    office::Entity prop;
    prop.use = office::Use::Coffee;
    assert(impactSound(prop) == Sound::Metal);
    prop.mass = .34f;
    assert(impactSound(prop) == Sound::Mug);
    prop.use = office::Use::Door;
    assert(impactSound(prop) == Sound::Wood);
    prop.use = office::Use::None;
    assert(impactSound(prop) == Sound::Plastic);
    prop.material = office::Finish::Paper;
    assert(impactSound(prop) == Sound::Paper);
    prop.material = office::Finish::Leather;
    assert(impactSound(prop) == Sound::Thud);
}

void recordings(const Bank &bank) {
    assert(bank.count() == 80);
    // Compare the unpitched lift bell with its original PCM throughout the sustain.
    const auto lift = cue(bank, {Sound::Lift}, 2450);
    const auto chime = LoadWave(SA_ASSET_DIRECTORY "/chime.ogg");
    assert(IsWaveValid(chime) && chime.sampleSize == 16 && chime.channels == 1 && chime.frameCount > 2050*ms);
    const auto pcm = static_cast<const int16_t *>(chime.data);
    for (unsigned i = 250*ms; i < 2050*ms; ++i) {
        const float original = pcm[i] / 32768.f;
        assert(std::abs(lift[i].left - original*.42f*.96f) < .000001f);
    }
    UnloadWave(chime);
    assert(energy(lift,0,10) < energy(lift,40,80));
    assert(energy(lift,390,800) > 1e-6);
    assert(energy(lift,2330,2450) == 0);

    for (int code = 0; code < int(Sound::Count); ++code) {
        const auto samples = cue(bank, {Sound(code)}, 490);
        assert(samples.front().left == 0 && samples.front().right == 0);
        if (energy(samples,0,480) < 1e-7) {
            std::fprintf(stderr, "Silent recording for sound %d\n",code);
            std::abort();
        }
    }

    const auto gun = cue(bank,{Sound::Gun},1470);
    assert(energy(gun,0,27) > .0001);
    assert(energy(gun,160,360) > .000001);
    assert(energy(gun,1340,1470) == 0);
    const auto quiet = cue(bank,{Sound::Gun},290,{},{.master=.25f});
    const double ratio = energy(quiet,0,240) / energy(gun,0,240);
    assert(ratio > .0624 && ratio < .0626);

    const auto charge = cue(bank,{Sound::Defibrillator},820);
    const auto shock = cue(bank,{Sound::Shock},1100);
    assert(energy(charge,190,360) > .0001 && energy(charge,420,820) == 0);
    assert(energy(shock,0,45) > .0001 && energy(shock,255,360) > 1e-6);
    assert(energy(shock,930,1100) == 0);
    const auto portal = cue(bank,{Sound::Portal},1020);
    assert(energy(portal,75,165) > 2*energy(portal,75,165,true));
    assert(energy(portal,490,580,true) > 2*energy(portal,490,580));

    for (auto sound : {Sound::Step, Sound::Key, Sound::Metal, Sound::Slap}) {
        Mixer mixer(bank);
        mixer.start({sound});
        const auto first = record(mixer,1700);
        mixer.start({sound});
        const auto second = record(mixer,300);
        double delta = 0;
        for (size_t i = 0; i < second.size(); ++i)
            delta += std::abs(first[i].left - second[i].left);
        assert(delta > 1);
    }
}

void repeatedShots(const Bank &bank) {
    const Volumes levels{.ambience=0};
    for (auto sound : {Sound::Gun, Sound::Pump, Sound::Impulse}) {
        Mixer mixer(bank,levels);
        std::array<double,8> attack, body, tail, brightness;
        Samples previous;
        for (size_t shot = 0; shot < attack.size(); ++shot) {
            mixer.start({sound});
            auto samples = record(mixer,2000,levels);
            assert(energy(samples,1900,2000) == 0);
            attack[shot] = energy(samples,0,40);
            body[shot] = energy(samples,40,160);
            tail[shot] = energy(samples,160,360);

            // First differences emphasize high frequencies. Normalize by the signal energy.
            double changes = 0, delta = 0;
            for (unsigned i = 1; i < 160*ms; ++i) {
                const double change = samples[i].left - samples[i-1].left;
                changes += change * change;
                if (shot) delta += std::abs(samples[i].left - previous[i].left);
            }
            brightness[shot] = changes / (160*ms * energy(samples,0,160));
            if (shot) assert(delta > 1);
            previous = std::move(samples);
        }
        for (const auto &values : {attack, body, tail, brightness}) {
            const auto [low, high] = std::ranges::minmax(values);
            assert(low > 1e-8);
            assert(10 * std::log10(high / low) < .5);
        }
    }
}

void positioning(const Bank &bank) {
    const auto local = cue(bank,{Sound::Chuckle},470);
    const auto right = cue(bank,{Sound::Chuckle,{3,0,0},1,true},470);
    const auto distant = cue(bank,{Sound::Chuckle,{14,0,0},1,true},470);
    const auto turn = cue(bank,{Sound::Chuckle,{3,0,0},1,true},470,{{{},office::ry(PI)}});
    assert(energy(local,18,450) == energy(local,18,450,true));
    assert(energy(right,18,450,true) > 15*energy(right,18,450));
    assert(energy(right,18,450,true) > 8*energy(distant,18,450,true));
    assert(energy(turn,18,450) > 15*energy(turn,18,450,true));

    Mixer listener(bank);
    listener.start({Sound::Lift,{3,0,0},1,true});
    const auto start = record(listener,150);
    listener.scene({{{},office::ry(PI)}});
    const auto rotated = record(listener,150);
    assert(energy(start,20,145,true) > 15*energy(start,20,145));
    assert(energy(rotated,20,145) > 15*energy(rotated,20,145,true));
    assert(std::abs(start.back().right - rotated.front().right) < .08f);

    const auto dry = cue(bank,{Sound::Slap},720);
    const auto tiled = cue(bank,{Sound::Slap},720,{{},{.office=1,.washroom=1}},{.ambience=0});
    assert(energy(dry,255,430) == 0 && energy(tiled,255,430) > 1e-12);
    assert(energy(tiled,600,720) < energy(tiled,255,430));
}

void rooms(const Bank &bank) {
    const auto background = [&](Ambience ambience, unsigned duration, Volumes levels = {}) {
        Mixer mixer(bank,levels);
        mixer.scene({{},ambience});
        return record(mixer,duration,levels);
    };
    const auto office = background({.office=1},10500);
    const auto courtyard = background({.outside=1},1200);
    const auto washroom = background({.washroom=1},1200);
    const auto motor = background({.motor=1},4660);
    const auto radio = background({.radio=true,.radioPosition={2,0,0}},15500);
    for (const auto *stream : {&office,&courtyard,&washroom,&motor,&radio})
        assert(energy(*stream,150,1190) > 1e-8);
    assert(energy(radio,200,1190,true) > 8*energy(radio,200,1190));
    assert(energy(office,0,10) < .05*energy(office,500,680));
    // The sample after the loop point continues the splice. No zero padding or abrupt restart.
    const auto seam = [](const Samples &samples,unsigned i) {
        float largest = 0;
        for (unsigned j = i-400; j < i+400; ++j) {
            if (j != i) largest = std::max(largest,std::abs(samples[j].left-samples[j-1].left));
        }
        assert(largest > 0);
        assert(std::abs(samples[i].left-samples[i-1].left) <= largest*1.35f+.0001f);
    };
    seam(office,9570*ms);
    seam(radio,14928*ms);
    assert(energy(motor,3700,3900) > 1e-6);

    Mixer room(bank);
    room.scene({{},{.office=1,.busy=1,.radio=true,.grab=true,.alarm=true,.motor=1}});
    const auto playing = record(room,600);
    room.scene({});
    const auto tail = record(room,2450);
    assert(energy(playing,240,600) > .0001);
    assert(energy(tail,0,32) > .000001);
    assert(energy(tail,2100,2450) < 1e-12);
    assert(energy(background({.office=1,.busy=1},500,{.ambience=0}),0,500) == 0);
    assert(energy(background({.radio=true},500,{.radio=0}),0,500) == 0);
    assert(energy(background({.alarm=true},500,{.alerts=0}),0,500) == 0);
    assert(energy(background({.grab=true,.motor=1},500,{.effects=0}),0,500) == 0);
    assert(energy(cue(bank,{Sound::Gun},500,{},{.effects=0}),0,500) == 0);
    assert(energy(cue(bank,{Sound::Request},500,{},{.alerts=0}),0,500) == 0);
}

void mixdown(const Bank &bank) {
    Mixer crowded(bank);
    crowded.scene({{},{.office=1,.washroom=1,.busy=1,.radio=true,.grab=true,.alarm=true,.motor=1}});
    for (int i=0; i<128; ++i) crowded.start({Sound::Gun,{2,0,0},1,true});
    const auto barrage = record(crowded,25);
    float loudest = 0;
    for (auto s : barrage) loudest=std::max(loudest,std::abs(s.right));
    assert(loudest > .89f);
    assert(energy(barrage,0,25,true) > 5*energy(barrage,0,25));
    for (int i=0; i<128; ++i) crowded.start({Sound::Request});
    const auto replacement = record(crowded,500);
    assert(energy(replacement,150,360) > .001);
    const auto muted = record(crowded,400,{.master=0});
    assert(energy(muted,0,5) > 0 && energy(muted,315,400) == 0);

    Mixer music(bank), combined(bank), bell(bank);
    music.scene({{},{.radio=true}});
    combined.scene({{},{.radio=true}});
    auto original = record(music,500);
    record(combined,500);
    bell.start({Sound::Request});
    combined.start({Sound::Request});
    const auto clean = record(bell,550);
    const auto total = record(combined,550);
    original = record(music,550);
    Samples bed(total.size());
    for (size_t i=0; i<bed.size(); ++i) bed[i].left=total[i].left-clean[i].left;
    assert(energy(bed,15,250) < .8*energy(original,15,250));
}

void callback() {
    {
        Audio audio(true);
        device.wait([] { return device.playing; });
        audio.update({}, {});
        audio.sound(Sound::Gun);
        audio.volume({.master=.8f});
        {
            const std::lock_guard lock(device.mutex);
            std::array<float, 4096> silence;
            silence.fill(1);
            device.callback(silence.data(),silence.size()/2);
            assert(std::ranges::all_of(silence,[](float s) { return s==0; }));
            device.releasePlay = true;
            device.changed.notify_all();
        }
        // Only the device boundary needs a real worker. Signal checks above retain silent blocks.
        const auto limit = Clock::now()+5s;
        bool heard = false;
        while (!heard && Clock::now()<limit) {
            std::array<float,blockFrames*2> data;
            device.callback(data.data(),blockFrames);
            heard=std::ranges::any_of(data,[](float s) { return std::abs(s)>.001f; });
            std::this_thread::yield();
        }
        assert(heard);
    }
    device.wait([] { return device.closed == 2; });
}

} // namespace

// These symbols replace raylib's device calls so this suite never opens audio hardware.
void InitAudioDevice() {
    std::unique_lock lock(device.mutex);
    device.worker = std::this_thread::get_id();
    assert(device.worker != gameThread);
    ++device.opened;
    device.changed.notify_all();
    if (!device.changed.wait_for(lock, 5s, [] { return !device.holdInit; })) std::abort();
}

bool IsAudioDeviceReady() {
    const std::lock_guard lock(device.mutex);
    device.assertWorker();
    ++device.checked;
    device.changed.notify_all();
    return device.available;
}

void CloseAudioDevice() {
    const std::lock_guard lock(device.mutex);
    device.assertWorker();
    assert(!device.playing);
    assert(device.callback == nullptr);
    ++device.closed;
    device.changed.notify_all();
}

AudioStream LoadAudioStream(unsigned rate, unsigned size, unsigned channels) {
    const std::lock_guard lock(device.mutex);
    device.assertWorker();
    assert(device.available);
    assert(rate == 48000 && size == 32 && channels == 2);
    return {nullptr, nullptr, rate, size, channels};
}

bool IsAudioStreamValid(AudioStream stream) {
    const std::lock_guard lock(device.mutex);
    device.assertWorker();
    return stream.channels == 2;
}

void SetAudioStreamPan(AudioStream, float pan) {
    const std::lock_guard lock(device.mutex);
    device.assertWorker();
    assert(pan == 0.f);
}

void SetAudioStreamCallback(AudioStream, AudioCallback callback) {
    const std::lock_guard lock(device.mutex);
    device.assertWorker();
    device.callback = callback;
}

void PlayAudioStream(AudioStream) {
    std::unique_lock lock(device.mutex);
    device.assertWorker();
    device.playing = true;
    device.changed.notify_all();
    if (!device.changed.wait_for(lock, 5s, [] { return device.releasePlay; })) std::abort();
}

void StopAudioStream(AudioStream) {
    const std::lock_guard lock(device.mutex);
    device.assertWorker();
    device.playing = false;
}

void UnloadAudioStream(AudioStream) {
    const std::lock_guard lock(device.mutex);
    device.assertWorker();
    assert(!device.playing);
    assert(device.callback == nullptr);
}

int main() {
    SetTraceLogLevel(LOG_WARNING);
    disabledAudio();
    missingDevice();
    shutdownDuringInit();
    callback();
    materials();

    office::mix::Bank bank;
    std::atomic<bool> stop{true};
    assert(!bank.load(stop) && !bank.count());
    stop=false;
    assert(bank.load(stop));
    recordings(bank);
    repeatedShots(bank);
    positioning(bank);
    rooms(bank);
    mixdown(bank);
    std::printf("Audio: %zu recordings, %d cues, spatial mix, levels, loops and device shutdown passed.\n",
                bank.count(),int(office::Sound::Count));
}
