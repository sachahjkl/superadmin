#include "audio.hpp"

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
    audio.update({}, {.office=1.f, .radio=true}, 0.f);
    audio.sound(Sound::Request);
    audio.at(Sound::Gun, {2.f, 1.f, -1.f});
    audio.volume(.5f);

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
        audio.update({}, {.outside=1.f}, .1f);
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

constexpr unsigned blockFrames = 512;

template<class Start>
std::vector<float> capture(Start start, unsigned blocks) {
    std::vector<float> samples;
    unsigned before;
    {
        const std::lock_guard lock(device.mutex);
        before = device.closed;
        device.releasePlay = false;
    }
    {
        Audio audio(true);
        device.wait([] { return device.playing; });
        start(audio);
        const auto limit = Clock::now() + 5s;
        {
            const std::lock_guard lock(device.mutex);
            device.releasePlay = true;
            device.changed.notify_all();
        }

        for (unsigned block = 0; block < blocks;) {
            std::array<float, 2 * blockFrames> data;
            {
                const std::lock_guard lock(device.mutex);
                assert(device.callback);
                device.callback(data.data(), blockFrames);
            }
            if (std::ranges::any_of(data, [](float sample) { return sample != 0.f; })) {
                samples.insert(samples.end(), data.begin(), data.end());
                ++block;
            }
            if (Clock::now() >= limit) std::abort();
            std::this_thread::yield();
        }
    }
    device.wait([before] { return device.closed > before; });
    return samples;
}

double energy(const std::vector<float> &samples, unsigned first, unsigned end, unsigned channel) {
    double sum = 0;
    assert(end * 2 <= samples.size());
    for (unsigned i = first; i < end; ++i) {
        const float sample = samples[2*i + channel];
        assert(std::isfinite(sample));
        assert(std::abs(sample) < 1.f);
        sum += sample*sample;
    }
    return sum / (end - first);
}

void envelopes() {
    const auto fire = [](Audio &audio) { audio.sound(Sound::Gun); };
    const auto gun = capture(fire, 40);
    assert(gun == capture(fire, 40));
    assert(gun[0] == 0.f);
    assert(energy(gun, 0, 1440, 0) > .02);
    assert(energy(gun, 14500, 18500, 0) < .001);
    assert(energy(gun, 660, 850, 0) != energy(gun, 660, 850, 1));
    const auto quiet = capture([fire](Audio &audio) { audio.volume(.25f); fire(audio); }, 12);
    const double ratio = energy(quiet, 4500, 6000, 0) / energy(gun, 4500, 6000, 0);
    assert(ratio > .06 && ratio < .07);

    const auto step = capture([](Audio &audio) { audio.sound(Sound::Step); }, 12);
    const auto carpet = capture([](Audio &audio) { audio.sound(Sound::Carpet); }, 12);
    assert(energy(step, 0, 2400, 0) > 2 * energy(carpet, 0, 2400, 0));

    const auto flush = capture([](Audio &audio) { audio.sound(Sound::Flush); }, 250);
    const double rush = energy(flush, 15000, 24000, 0);
    assert(rush > .007);
    assert(energy(flush, 101000, 112000, 0) > .00002);
    assert(energy(flush, 118000, 126000, 0) < rush * .18);
}

void playerSounds() {
    constexpr unsigned ms = 48;
    const auto check = [](const char *name, const std::vector<float> &samples,
                          float low, float high, unsigned earliest, unsigned latest) {
        float peak = 0;
        unsigned last = 0;
        bool stereo = false;
        for (unsigned i = 0; i < samples.size(); ++i) {
            const float level = std::abs(samples[i]);
            assert(std::isfinite(level));
            peak = std::max(peak, level);
            if (level > .001f) last = i/2;
            if (i%2 && samples[i] != samples[i-1]) stereo = true;
        }
        if (std::getenv("AUDIO_METRICS"))
            std::printf("%s peak %.3f, last sample above -60 dBFS %.1f ms\n", name, peak, last/48.f);
        assert(stereo && peak > low && peak < high);
        assert(last > earliest*ms && last < latest*ms);
        assert(last + ms < samples.size()/2);
    };
    const auto play = [](Sound sound, unsigned blocks) {
        return capture([sound](Audio &audio) { audio.sound(sound); }, blocks);
    };
    const auto pump = play(Sound::Pump, 63);
    const auto charge = play(Sound::Charge, 35);
    const auto impulse = play(Sound::Impulse, 58);
    check("pump", pump, .12f, .98f, 530, 790);
    check("charge", charge, .06f, .98f, 260, 390);
    check("impulse", impulse, .12f, .98f, 340, 700);
    assert(energy(pump, 540*ms, 570*ms, 0) > energy(pump, 390*ms, 415*ms, 0));
    const auto slosh = play(Sound::Slosh, 22);
    const auto spill = play(Sound::Spill, 31);
    const auto gulp = play(Sound::Gulp, 29);
    const auto slap = play(Sound::Slap, 18);
    const auto punch = play(Sound::Punch, 23);
    const auto stamp = play(Sound::Stamp, 27);
    const auto portal = play(Sound::Portal, 66);
    assert(energy(portal, 70*ms, 170*ms, 0) > 2*energy(portal, 70*ms, 170*ms, 1));
    assert(energy(portal, 470*ms, 570*ms, 1) > 2*energy(portal, 470*ms, 570*ms, 0));
    check("slosh", slosh, .08f, .29f, 130, 220);
    check("spill", spill, .14f, .47f, 245, 330);
    check("gulp", gulp, .18f, .45f, 180, 300);
    check("slap", slap, .31f, .64f, 75, 190);
    check("punch", punch, .35f, .65f, 145, 245);
    check("stamp", stamp, .32f, .62f, 175, 280);

    const double gap = energy(slosh, 73*ms, 85*ms, 0);
    assert(energy(slosh, 16*ms, 32*ms, 0) > 8*gap);
    assert(energy(slosh, 105*ms, 122*ms, 0) > 8*gap);
    assert(energy(spill, 245*ms, 255*ms, 0) > .0001);
    assert(energy(gulp, 97*ms, 120*ms, 0) > 5*energy(gulp, 78*ms, 90*ms, 0));
    assert(energy(punch, 20*ms, 65*ms, 0) > 4*energy(slap, 20*ms, 65*ms, 0));
    assert(energy(stamp, 110*ms, 130*ms, 0) > 4*energy(stamp, 72*ms, 90*ms, 0));

    const auto running = capture([](Audio &audio) {
        audio.sound(Sound::Land);
        audio.sound(Sound::Slosh);
        audio.at(Sound::Spill, {.6f, -1.f, -.5f});
    }, 31);
    const auto strike = capture([](Audio &audio) {
        audio.sound(Sound::Punch);
        audio.at(Sound::ShortCircuit, {-.4f, 0.f, -1.f});
        audio.at(Sound::Thud, {-.5f, -.6f, -1.f});
    }, 27);
    check("landing with spill", running, .26f, .7f, 230, 330);
    check("robot strike", strike, .32f, .73f, 200, 330);
}

void repairs() {
    const auto hit = capture([](Audio &audio) { audio.sound(Sound::ShortCircuit); }, 28);
    const auto rescue = capture([](Audio &audio) { audio.sound(Sound::Defibrillator); }, 79);
    const auto overlap = capture([](Audio &audio) {
        audio.sound(Sound::Gun);
        for (unsigned i = 0; i < 4; ++i) {
            audio.sound(Sound::ShortCircuit);
            audio.sound(Sound::Defibrillator);
        }
    }, 79);

    for (auto *cue : {&hit, &rescue})
        assert(std::ranges::all_of(*cue, [](float sample) { return std::abs(sample) < .40f; }));
    assert(std::ranges::all_of(overlap, [](float sample) { return std::abs(sample) < .80f; }));

    constexpr unsigned ms = 48;
    assert(energy(hit, 0, 10*ms, 0) > .003);
    assert(energy(hit, 135*ms, 210*ms, 0) > .0001);
    assert(energy(hit, 260*ms, 290*ms, 0) < .000001);
    assert(hit.back() == 0.f && rescue.back() == 0.f);

    assert(energy(rescue, 60*ms, 290*ms, 0) > .001);
    assert(energy(rescue, 320*ms, 350*ms, 0) > .003);
    // The discharge starts at contact with a zero attack sample.
    constexpr unsigned contact = 420*ms;
    assert(energy(rescue, contact - ms, contact + 1, 0) < 1e-12);
    assert(std::abs(rescue[2*(contact + 1)]) > .0001f);
    const double gap = energy(rescue, 446*ms, 454*ms, 0);
    assert(energy(rescue, contact, 430*ms, 0) > 5 * gap);
    assert(energy(rescue, 454*ms, 464*ms, 0) > 5 * gap);
    assert(energy(rescue, 570*ms, 690*ms, 0) > .001);
    assert(energy(rescue, 810*ms, 842*ms, 0) < .000001);
}

void positionAndRooms() {
    const auto local = capture([](Audio &audio) { audio.sound(Sound::Lift); }, 8);
    const auto nearRight = capture([](Audio &audio) {
        audio.at(Sound::Lift, {4.f, 0.f, 0.f});
    }, 8);
    const auto farRight = capture([](Audio &audio) {
        audio.at(Sound::Lift, {12.f, 0.f, 0.f});
    }, 8);
    const auto turn = capture([](Audio &audio) {
        audio.update({{}, office::ry(PI)}, {}, .01f);
        audio.at(Sound::Lift, {4.f, 0.f, 0.f});
    }, 8);
    assert(energy(local, 40, 630, 0) == energy(local, 40, 630, 1));
    assert(energy(nearRight, 40, 630, 1) > 10 * energy(nearRight, 40, 630, 0));
    assert(energy(nearRight, 40, 630, 1) > 3 * energy(farRight, 40, 630, 1));
    assert(energy(turn, 40, 630, 0) > 10 * energy(turn, 40, 630, 1));

    const auto office = capture([](Audio &audio) { audio.update({}, {.office=1.f}, .01f); }, 12);
    const auto courtyard = capture([](Audio &audio) { audio.update({}, {.outside=1.f}, .01f); }, 12);
    const auto washroom = capture([](Audio &audio) { audio.update({}, {.washroom=1.f}, .01f); }, 12);
    const auto radio = capture([](Audio &audio) {
        audio.update({}, {.radio=true, .radioPosition={2.f, 0.f, 0.f}}, .01f);
    }, 12);
    assert(office != courtyard && courtyard != washroom && washroom != office);
    assert(energy(radio, 1000, 6000, 1) > 5 * energy(radio, 1000, 6000, 0));
}

void hardware() {
    constexpr std::array cues{
        Sound::Grab, Sound::WinchRelease, Sound::WinchPush, Sound::DoorFit, Sound::DoorUnfit
    };
    std::array<std::vector<float>, cues.size()> samples;
    for (unsigned i = 0; i < cues.size(); ++i) {
        samples[i] = capture([sound = cues[i]](Audio &audio) { audio.sound(sound); }, 12);
        assert(samples[i].front() == 0.f);
        const double level = energy(samples[i], 0, 5500, 0);
        assert(level > .00008 && level < .014);
        for (unsigned previous = 0; previous < i; ++previous)
            assert(samples[i] != samples[previous]);
    }

    const auto held = capture([](Audio &audio) { audio.update({}, {.grab=true}, .01f); }, 20);
    const double level = energy(held, 4500, 9500, 0);
    assert(level > .000002 && level < .00015);
}

void grumbo() {
    const auto play = [](Sound sound, unsigned blocks) {
        return capture([sound](Audio &audio) { audio.sound(sound); }, blocks);
    };
    const auto laugh = play(Sound::Chuckle, 38);
    const auto swish = play(Sound::Mop, 18);
    const auto clinks = play(Sound::Cups, 14);
    for (const auto *cue : {&laugh, &swish, &clinks}) {
        const double level = energy(*cue, 0, 6200, 0);
        assert(level > .00008 && level < .025);
        assert(std::ranges::all_of(*cue, [](float sample) { return std::abs(sample) < .40f; }));
    }

    // The laugh has three separate voiced pulses.
    for (unsigned first : {0u, 6080u, 12000u}) {
        const double pulse = energy(laugh, first + 1200, first + 2600, 0);
        const double opening = energy(laugh, first, first + 700, 0);
        assert(pulse > 2 * opening);
        assert(pulse > .00020);
    }
    // The swish builds with the stroke. The cups strike immediately and again after a gap.
    assert(energy(swish, 1920, 3360, 0) > 5 * energy(swish, 0, 480, 0));
    const double gap = energy(clinks, 2040, 2640, 0);
    assert(energy(clinks, 72, 600, 0) > 4 * gap);
    assert(energy(clinks, 2880, 3400, 0) > 4 * gap);

    // Measure the faster sample changes of the cloth hiss against the voiced vowel.
    const auto roughness = [](const std::vector<float> &samples) {
        constexpr unsigned first = 1680, end = 2400;
        double changes = 0;
        for (unsigned i = first; i < end; ++i) {
            const float delta = samples[2*i] - samples[2*(i-1)];
            changes += delta*delta;
        }
        return changes / ((end - first) * energy(samples, first, end, 0));
    };
    assert(roughness(swish) > 3 * roughness(laugh));

    const auto nearby = capture([](Audio &audio) { audio.at(Sound::Chuckle, {4.f, 0.f, 0.f}); }, 10);
    const auto distant = capture([](Audio &audio) { audio.at(Sound::Chuckle, {12.f, 0.f, 0.f}); }, 10);
    assert(energy(nearby, 800, 3600, 1) > 10 * energy(nearby, 800, 3600, 0));
    assert(energy(nearby, 800, 3600, 1) > 3 * energy(distant, 800, 3600, 1));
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
    disabledAudio();
    missingDevice();
    shutdownDuringInit();
    envelopes();
    playerSounds();
    repairs();
    positionAndRooms();
    hardware();
    grumbo();
}
