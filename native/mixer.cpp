#include "mixer.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace office::mix {
namespace {

struct Source {
    const char *name;
    unsigned takes = 1;
    unsigned overlapMs = 0;
};

constexpr Source sources[] = {
    {"pistol-1"}, {"pistol-2"}, {"shotgun-1"}, {"shotgun-2"}, {"rack"},
    {"casing-1"}, {"casing-2"}, {"glass",2}, {"metal",2},
    {"ricochet"}, {"electric"}, {"blast"},
    {"shoe",5}, {"carpet",4}, {"land"}, {"cloth"}, {"punch",2}, {"slap",2}, {"fall"},
    {"wood",3}, {"plastic",2}, {"scrape"}, {"grasp"},
    {"key",5}, {"page"}, {"switch"}, {"mouse"}, {"stamp"}, {"paper"}, {"door"},
    {"slider"}, {"printer"}, {"vending"}, {"bell"}, {"chime"}, {"latch"},
    {"mug",2}, {"pour"}, {"slosh",2}, {"splash",2}, {"sip"}, {"gulp"}, {"tap"},
    {"flush"}, {"dryer"}, {"mop"}, {"chuckle"},
    {"whoosh"}, {"reverse"}, {"charge"}, {"relay"},
    {"inside",1,430}, {"courtyard",1,670}, {"washroom",1,300}, {"typing",1,140},
    {"winch",1,135}, {"motor",1,240}, {"alarm",1,38}, {"radio",1,72}
};

struct Track {
    size_t index = 0;

    // Check names at compile time. No lookup or allocation during playback.
    consteval Track(const char *name) {
        while (index < std::size(sources) && std::string_view(sources[index].name) != name) ++index;
        if (index == std::size(sources)) throw "Unknown recording";
    }
};

constexpr unsigned frames(unsigned ms) { return ms * (sampleRate / 1000); }

struct Clip {
    std::vector<int16_t> pcm;

    bool load(const string &path, unsigned overlap) {
        Wave wave = LoadWave(path.c_str());
        struct Release {
            Wave &wave;
            ~Release() { if (wave.data) UnloadWave(wave); }
        } release{wave};
        if (!IsWaveValid(wave) || wave.channels != 1 || wave.sampleRate != sampleRate ||
            wave.sampleSize != 16 || wave.frameCount <= 2 * overlap + 1) {
            TraceLog(LOG_WARNING, "Cannot decode office recording: %s", path.c_str());
            return false;
        }
        auto data = static_cast<int16_t *>(wave.data);
        // Splice the tail onto the head once. Playback then wraps to the first unused head sample.
        for (unsigned i = 0; i < overlap; ++i) {
            auto &tail = data[wave.frameCount - overlap + i];
            const float weight = .5f - .5f * std::cos(PI * i / (overlap - 1));
            tail = static_cast<int16_t>(std::lerp(float(tail), float(data[i]), weight));
        }
        pcm.assign(data + overlap, data + wave.frameCount);
        if (overlap) pcm.push_back(pcm.front());
        return true;
    }

    float read(float position) const {
        const auto i = static_cast<unsigned>(position);
        return std::lerp(float(pcm[i]), float(pcm[i+1]), position - i) / 32768.f;
    }
};

struct Spatial {
    float gain = 1, pan = 0, filter = 1;
};

Spatial spatial(Pose listener, V position, float range) {
    const V local = listener.local(position);
    const float d2 = Vector3LengthSqr(local);
    if (!std::isfinite(d2)) return {0, 0, 1};
    const float distance = std::sqrt(.64f + d2);
    const float behind = std::max(0.f, local.z / distance);
    return {1.f / (1.f + d2 / (range * range)), std::clamp(local.x / distance, -1.f, 1.f),
            1.f / (1.f + .061f * distance + 1.65f * behind)};
}

Stereo balance(Spatial source) {
    return {source.gain * std::sqrt(1.f - source.pan), source.gain * std::sqrt(1.f + source.pan)};
}

void add(Stereo &output, Stereo input, float level) {
    output.left += input.left * level;
    output.right += input.right * level;
}

void approach(float &value, float target, float rate) {
    value += (target - value) * rate;
    if (std::abs(value - target) < .0000001f) value = target;
}

struct Envelope {
    float attack = .4f, decay = 50, sustain = .9f, release = 18;

    float gain(float elapsed, float remaining) const {
        const float transient = std::min(1.f, elapsed / attack);
        const float body = std::lerp(1.f, sustain, std::clamp((elapsed - attack) / decay, 0.f, 1.f));
        return transient * body * std::min(1.f, remaining / release);
    }
};

// All times are in milliseconds. Cuts start and end on the playback clock.
struct Layer {
    float rate = 1, variation = .035f;
    unsigned delay = 0, offset = 0, duration = 0;
    Envelope envelope{};
};

constexpr Envelope impact{.15f, 85, .79f, 35};
constexpr Envelope sustained{12, 180, .96f, 110};
constexpr Envelope machinery{4, 105, .78f, 54};

bool alert(Sound sound) {
    return sound == Sound::Request || sound == Sound::Success || sound == Sound::Error ||
           sound == Sound::Alarm || sound == Sound::Lift;
}

struct Voice {
    const Clip *clip = nullptr;
    Event event{};
    Layer layer{};
    Stereo gain{};
    float filter = 1, filtered = 0, pitch = 1, position = 0, priority = 0;
    int age = 0, length = 0;

    Spatial locate(Pose listener) const {
        const auto sound = event.sound;
        const bool loud = sound == Sound::Gun || sound == Sound::Pump || sound == Sound::Impulse ||
                          sound == Sound::Alarm || sound == Sound::Shatter;
        Spatial source = event.positioned ? spatial(listener, event.pos, loud ? 13.f : 5.f) : Spatial{};
        if (sound == Sound::Portal && !event.positioned) {
            const float ms = float(age) / frames(1) + layer.delay;
            source.pan = std::clamp((ms - 300) / 243.f, -.78f, .78f) * unit((840 - ms) / 255.f);
        }
        source.gain *= event.gain;
        return source;
    }

    void play(Block &output, Pose listener, bool retire = false) {
        if (!clip) return;
        const Spatial source = locate(listener);
        const Stereo target = balance(source);
        const float dl = (target.left - gain.left) / blockFrames;
        const float dr = (target.right - gain.right) / blockFrames;
        const float df = (source.filter - filter) / blockFrames;
        const unsigned end = retire ? frames(4) : blockFrames;
        for (unsigned i = 0; i < end; ++i, ++age) {
            if (age < 0) continue;
            if (age >= length || position >= float(clip->pcm.size() - 1)) {
                clip = nullptr;
                break;
            }
            float level = layer.envelope.gain(float(age) / frames(1), float(length - age) / frames(1));
            if (retire) level *= 1.f - float(i) / end;
            filtered += filter * (clip->read(position) - filtered);
            add(output[i], gain, filtered * level);
            gain.left += dl;
            gain.right += dr;
            filter += df;
            position += pitch;
        }
        priority *= .982f;
    }
};

struct Loop {
    float position = 0, speed = 1, filtered = 0;
    Stereo gain{};

    void play(Block &output, const Clip &clip, Spatial source, float attackMs, float releaseMs,
              unsigned stereoOffset = 0, float rate = 1) {
        if (clip.pcm.empty()) return;
        const Stereo target = balance(source);
        if (gain.left == 0 && gain.right == 0 && source.gain == 0) return;
        const float span = float(clip.pcm.size() - 1);
        const float attack = 1.f / (frames(1) * attackMs);
        const float release = 1.f / (frames(1) * releaseMs);
        for (auto &sample : output) {
            approach(gain.left, target.left, target.left > gain.left ? attack : release);
            approach(gain.right, target.right, target.right > gain.right ? attack : release);
            approach(speed, rate, .0008f);
            filtered += source.filter * (clip.read(position) - filtered);
            sample.left += gain.left * filtered;
            float other = position + stereoOffset;
            if (other >= span) other -= span;
            sample.right += gain.right * (stereoOffset ? clip.read(other) : filtered);
            position += speed;
            if (position >= span) position -= span;
        }
    }
};

// Different path lengths keep reflections off the centre of the stereo image.
struct Room {
    std::array<float, 1051> left{};
    std::array<float, 1559> right{};
    unsigned l = 0, r = 0;
    float lowLeft = 0, lowRight = 0, send = 0, feedback = 0;

    Stereo reflect(Stereo input, const Ambience &scene) {
        approach(send, .11f * scene.office + .09f * scene.washroom, .0006f);
        approach(feedback, .32f * scene.office + .30f * scene.washroom, .0006f);
        approach(lowLeft, left[l], .42f);
        approach(lowRight, right[r], .37f);
        left[l] = (.72f * input.right + .28f * input.left) * send + lowRight * feedback;
        right[r] = (.72f * input.left + .28f * input.right) * send + lowLeft * feedback;
        if (++l == left.size()) l = 0;
        if (++r == right.size()) r = 0;
        return {lowLeft, lowRight};
    }
};

float peak(Stereo s) { return std::max(std::abs(s.left), std::abs(s.right)); }

} // namespace

struct Bank::Data {
    std::array<std::vector<Clip>, std::size(sources)> groups;
};

Bank::Bank() : data(std::make_unique<Data>()) {}
Bank::~Bank() = default;

bool Bank::load(const std::atomic<bool> &stop) {
    for (size_t i = 0; i < std::size(sources); ++i) {
        const auto &source = sources[i];
        auto &clips = data->groups[i];
        clips.resize(source.takes);
        for (unsigned t = 0; t < source.takes; ++t) {
            if (stop.load(std::memory_order_acquire)) return false;
            string name = string(SA_ASSET_DIRECTORY "/") + source.name;
            if (source.takes > 1) name += "-" + std::to_string(t + 1);
            if (!clips[t].load(name + ".ogg", frames(source.overlapMs))) return false;
        }
    }
    return true;
}

size_t Bank::count() const {
    size_t n = 0;
    for (const auto &group : data->groups)
        for (const auto &clip : group) n += !clip.pcm.empty();
    return n;
}

struct Mixer::Impl {
    const Bank::Data &bank;
    Volumes levels;
    Scene scene;
    std::array<uint8_t, std::size(sources)> last{};
    std::array<Voice, 40> voices{};
    Block effects{}, alerts{}, dry{}, background{}, radio{}, output{};
    Loop inside, outside, washroom, typing, player, alarm, winch, motor;
    Room room;
    float duck = 1, ceiling = 1;
    uint32_t seed = 0xd22843c9u;

    Impl(const Bank::Data &bank, Volumes levels) : bank(bank), levels(levels) {}

    unsigned random() {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 8;
    }

    const Clip &take(Track track) {
        const auto &group = bank.groups[track.index];
        auto &previous = last[track.index];
        if (group.size() > 1)
            previous = (previous + 1 + random() % (group.size() - 1)) % group.size();
        return group[previous];
    }

    Block &bus(const Event &event) {
        if (alert(event.sound)) return alerts;
        if (event.sound == Sound::Page || event.sound == Sound::Click) return dry;
        return effects;
    }

    void launch(Event event, Track track, float level, Layer layer) {
        Voice v;
        v.event = event;
        v.event.gain *= level;
        v.layer = layer;
        v.age = -int(frames(layer.delay));
        auto source = v.locate(scene.listener);
        if (source.gain < .001f) return;
        v.priority = source.gain * (alert(event.sound) ? 3.f : 1.f);
        Voice *weakest = &voices[0];
        for (auto &active : voices) {
            if (!active.clip) { weakest = &active; break; }
            if (active.priority < weakest->priority) weakest = &active;
        }
        if (weakest->clip && weakest->priority > v.priority) return;

        v.gain = balance(source);
        v.filter = source.filter;
        v.clip = &take(track);
        v.pitch = layer.rate * (1.f + layer.variation * (random() / 8388608.f - 1.f));
        v.position = float(frames(layer.offset));
        v.length = int((float(v.clip->pcm.size() - 1) - v.position) / v.pitch);
        if (layer.duration) v.length = std::min(v.length, int(frames(layer.duration)));
        if (v.length <= 0) return;
        if (weakest->clip && weakest->age > 0) weakest->play(bus(weakest->event), scene.listener, true);
        *weakest = v;
    }

    void start(Event event) {
        const auto play = [&](Track track, float level, Layer layer = {}) { launch(event, track, level, layer); };
        const auto weapon = [&](Track track, float level, Layer layer = {}) {
            layer.variation = .006f;
            launch(event, track, level, layer);
        };
        switch (event.sound) {
        case Sound::Step: play("shoe", .66f); break;
        case Sound::Carpet: play("carpet", .31f); break;
        case Sound::Jump: play("cloth", .38f, {.rate=1.16f}); break;
        case Sound::Land:
            play("land", .66f, {.envelope=impact});
            play("cloth", .26f, {.rate=.88f, .delay=45});
            break;
        case Sound::Swing: play("whoosh", .54f, {.rate=1.18f, .offset=48}); break;
        case Sound::Punch:
            play("punch", .91f, {.variation=.071f, .envelope=impact});
            play("cloth", .23f, {.delay=21});
            break;
        case Sound::Slap: play("slap", .94f, {.variation=.069f, .envelope=impact}); break;
        case Sound::Gun:
            // Keep the close crack up front. Fade in only the room sound from the second take.
            weapon("pistol-1", .91f, {.envelope=impact});
            weapon("pistol-2", .095f, {.envelope={52,120,.72f,55}});
            weapon("relay", .21f, {.rate=1.29f, .delay=28});
            break;
        case Sound::Pump:
            weapon("shotgun-1", .76f, {.rate=.93f, .envelope=impact});
            weapon("shotgun-2", .24f, {.rate=.93f, .envelope=impact});
            weapon("blast", .42f, {.rate=.73f, .delay=6, .envelope=impact});
            break;
        case Sound::Rack: weapon("rack", .67f, {.rate=1.08f, .envelope=machinery}); break;
        case Sound::Casing:
            weapon("casing-1", .46f);
            weapon("casing-2", .12f, {.duration=165, .envelope=impact});
            break;
        case Sound::Ricochet: play("ricochet", .48f, {.variation=.12f}); break;
        case Sound::Shatter: play("glass", .88f, {.envelope=impact}); break;
        case Sound::Thud: play("fall", .69f, {.variation=.083f, .envelope=impact}); break;
        case Sound::Metal: play("metal", .52f, {.variation=.075f, .envelope={.15f,140,.53f,70}}); break;
        case Sound::Plastic: play("plastic", .60f, {.variation=.065f}); break;
        case Sound::Wood: play("wood", .59f, {.variation=.087f}); break;
        case Sound::Paper: play("paper", .84f, {.duration=680, .envelope=machinery}); break;
        case Sound::Scrape: play("scrape", .33f, {.envelope=machinery}); break;
        case Sound::Equip: play("cloth", .34f); play("grasp", .33f, {.delay=47}); break;
        case Sound::Grab: play("grasp", .55f); play("latch", .39f, {.rate=1.22f}); break;
        case Sound::Drop: play("grasp", .54f, {.rate=.79f}); break;
        case Sound::WinchRelease:
            play("relay", .74f);
            play("whoosh", .48f, {.rate=.84f, .offset=65});
            break;
        case Sound::WinchPush:
            play("relay", .52f, {.rate=1.32f});
            play("blast", .56f, {.rate=1.21f, .delay=29});
            break;
        case Sound::Portal:
            play("reverse", .48f, {.variation=0, .offset=2120, .envelope={22,120,1,25}});
            play("charge", .35f, {.rate=1.37f, .offset=460, .duration=805, .envelope={38,230,.86f,201}});
            play("whoosh", .58f, {.rate=1.13f, .delay=342, .envelope=sustained});
            play("blast", .48f, {.rate=.87f, .delay=387, .envelope=impact});
            play("chime", .14f, {.rate=1.49f, .delay=647, .duration=825, .envelope=sustained});
            break;
        case Sound::Page: play("page", .39f); break;
        case Sound::Click: play("mouse", .31f); break;
        case Sound::Success: play("chime", .36f, {.rate=1.64f, .variation=0, .duration=780, .envelope=sustained}); break;
        case Sound::Error:
            play("latch", .64f, {.rate=.75f, .variation=0});
            play("bell", .44f, {.rate=.58f, .variation=0, .delay=64, .duration=372, .envelope=machinery});
            break;
        case Sound::Request:
            play("bell", .66f, {.rate=1.23f, .variation=0});
            play("bell", .49f, {.rate=1.54f, .variation=0, .delay=168});
            break;
        case Sound::Lift: play("chime", .42f, {.variation=0, .envelope=sustained}); break;
        case Sound::Slider: play("slider", .57f, {.rate=1.49f, .duration=932, .envelope=machinery}); break;
        case Sound::Fold:
            play("latch", .65f, {.rate=1.23f});
            play("slider", .39f, {.rate=1.64f, .delay=48, .offset=312, .duration=519, .envelope=machinery});
            break;
        case Sound::Door: play("door", .45f, {.rate=1.06f}); break;
        case Sound::DoorFit:
            play("grasp", .49f);
            play("relay", .55f, {.rate=.85f, .delay=54});
            play("paper", .57f, {.rate=1.41f, .duration=436, .envelope=machinery});
            break;
        case Sound::DoorUnfit: play("latch", .55f); play("page", .53f, {.rate=.78f}); break;
        case Sound::Mug: play("mug", .43f); break;
        case Sound::Coffee: play("pour", .86f, {.envelope=sustained}); break;
        case Sound::Sip: play("sip", .58f, {.rate=1.2f, .duration=596, .envelope={24,250,.84f,126}}); break;
        case Sound::Gulp: play("gulp", .47f, {.offset=99, .envelope=machinery}); break;
        case Sound::Slosh: play("slosh", .45f, {.variation=.086f, .duration=565, .envelope=sustained}); break;
        case Sound::Spill: play("splash", .65f, {.variation=.08f}); break;
        case Sound::Flush: play("flush", .58f, {.envelope=sustained}); break;
        case Sound::Water: play("tap", .31f, {.envelope=sustained}); break;
        case Sound::Dryer: play("dryer", .48f, {.envelope=sustained}); break;
        case Sound::Switch: play("switch", .63f); break;
        case Sound::Vending: play("vending", .44f); break;
        case Sound::Bell: play("bell", .55f); break;
        case Sound::Bin: play("paper", .83f); play("plastic", .27f, {.delay=94}); break;
        case Sound::Copier: play("printer", .54f, {.envelope=machinery}); break;
        case Sound::Stamp: play("stamp", .64f); play("page", .19f, {.rate=1.32f, .delay=93}); break;
        case Sound::Key: play("key", .69f, {.variation=.062f}); break;
        case Sound::Printer:
            play("printer", .49f, {.rate=1.27f, .offset=206, .duration=1084, .envelope=machinery});
            play("paper", .48f, {.rate=1.3f, .delay=350, .duration=800, .envelope=sustained});
            break;
        case Sound::Alarm: play("relay", .53f, {.rate=.78f}); break;
        case Sound::Chuckle: play("chuckle", .49f, {.rate=1.12f, .variation=.023f}); break;
        case Sound::Mop: play("mop", .81f, {.envelope=machinery}); break;
        case Sound::Cups: play("mug", .44f); play("mug", .29f, {.rate=1.29f, .delay=87}); break;
        case Sound::ShortCircuit:
            play("electric", .62f, {.variation=.072f, .envelope={.19f,75,.72f,55}});
            play("metal", .27f, {.rate=1.38f, .duration=345, .envelope=impact});
            break;
        case Sound::Defibrillator:
            play("charge", .36f, {.rate=1.52f, .variation=0, .offset=431, .duration=404, .envelope={15,161,1,40}});
            play("grasp", .39f, {.rate=.81f});
            break;
        case Sound::Shock:
            play("electric", .78f, {.rate=.94f, .envelope=impact});
            play("relay", .67f, {.rate=.91f, .offset=25});
            play("chime", .17f, {.rate=1.37f, .delay=150, .duration=685, .envelope=sustained});
            break;
        case Sound::Charge:
            weapon("charge", .47f, {.rate=1.36f, .offset=610, .duration=330, .envelope={16,100,1,18}});
            play("reverse", .32f, {.rate=1.23f, .variation=0, .offset=2094, .envelope={31,180,1,12}});
            break;
        case Sound::Impulse:
            weapon("blast", .90f, {.rate=.69f, .envelope=impact});
            weapon("electric", .47f, {.rate=.76f, .delay=16});
            weapon("whoosh", .46f, {.rate=.69f, .delay=37});
            break;
        case Sound::Count: break;
        }
    }

    void sustain() {
        const auto &a = scene.ambience;
        inside.play(background, take("inside"), {.047f*a.office}, 120, 151, frames(41));
        outside.play(background, take("courtyard"), {.128f*a.outside}, 158, 194, frames(24));
        washroom.play(background, take("washroom"), {.29f*a.washroom}, 101, 182, frames(19));
        auto desk = spatial(scene.listener, a.typingPosition, 5.f);
        desk.gain *= .39f * a.busy * a.office;
        typing.play(background, take("typing"), desk, 115, 160);
        auto speaker = spatial(scene.listener, a.radioPosition, 3.1f);
        speaker.gain *= a.radio ? .27f : 0;
        player.play(radio, take("radio"), speaker, 41, 46);
        winch.play(effects, take("winch"), {a.grab ? .143f : 0.f}, 26, 50);
        motor.play(effects, take("motor"), {.149f*a.motor}, 48, 77, 0, .68f+.41f*a.motor);
        alarm.play(alerts, take("alarm"), {a.alarm ? .21f : 0.f}, 16, 95);
    }

    const Block &render(Volumes target) {
        sustain();
        for (auto &voice : voices)
            if (voice.clip) voice.play(bus(voice.event), scene.listener);
        for (unsigned i = 0; i < blockFrames; ++i) {
            // Ramp all buses, including mute. Let alerts and transients clear space in the room.
            approach(levels.master, target.master, .004f);
            approach(levels.effects, target.effects, .004f);
            approach(levels.ambience, target.ambience, .004f);
            approach(levels.radio, target.radio, .004f);
            approach(levels.alerts, target.alerts, .004f);

            Stereo sample = effects[i];
            add(sample, room.reflect(sample, scene.ambience), 1);
            add(sample, dry[i], 1);
            sample.left *= levels.effects;
            sample.right *= levels.effects;
            const float priority = std::max(peak(alerts[i]) * levels.alerts * 6.f, peak(sample));
            const float bed = 1.f - .58f * unit((priority - .09f) * 2.8f);
            approach(duck, bed, bed < duck ? .028f : .00009f);
            add(sample, alerts[i], levels.alerts);
            add(sample, radio[i], levels.radio * duck);
            add(sample, background[i], levels.ambience * duck);

            // Link both channels. A close impact on one side must preserve the stereo image.
            const float level = peak(sample);
            const float limit = level > .91f ? .91f / level : 1.f;
            ceiling = std::min(limit, ceiling + (1.f - ceiling) * .00016f);
            const float gain = levels.master * ceiling;
            output[i] = {sample.left * gain, sample.right * gain};
        }
        effects.fill({});
        dry.fill({});
        alerts.fill({});
        background.fill({});
        radio.fill({});
        return output;
    }
};

Mixer::Mixer(const Bank &bank, Volumes levels) : impl(std::make_unique<Impl>(*bank.data, levels)) {}
Mixer::~Mixer() = default;
void Mixer::scene(Scene scene) { impl->scene = scene; }
void Mixer::start(Event event) { impl->start(event); }
const Block &Mixer::render(Volumes levels) { return impl->render(levels); }

} // namespace office::mix
