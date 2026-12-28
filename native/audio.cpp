#include "audio.hpp"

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
#include <vector>

namespace office {
namespace {

constexpr unsigned sampleRate = 48000;
constexpr unsigned blockFrames = 512;
constexpr float tau = 6.28318530718f;
constexpr auto soundCount = static_cast<std::size_t>(Sound::Count);

struct Stereo {
    float left = 0, right = 0;
};

float unit(float value) {
    return std::isfinite(value) ? std::clamp(value, 0.f, 1.f) : 0.f;
}

float wave(double phase) {
    return static_cast<float>(std::sin(tau * phase));
}

struct Noise {
    std::uint32_t seed;
    float low = 0, high = 0;

    float next() {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return float(seed >> 8) * (2.f / 16777216.f) - 1.f;
    }

    float band(float lower, float upper) {
        const float input = next();
        high += upper * (input - high);
        low += lower * (high - low);
        return high - low;
    }
};

float envelope(float t, float length, float attack, float decay) {
    const float fade = std::min(length * .25f, .022f);
    return unit(t / attack) * unit((length - t) / fade) * std::exp(-t / decay);
}

using Clip = std::vector<Stereo>;

struct Effect {
    std::vector<float> dry;
    Noise noise;

    Effect(float length, std::uint32_t seed)
        : dry(static_cast<unsigned>(length * sampleRate)), noise{seed} {}

    template<class Layer>
    void layer(float start, float length, float attack, float decay, float gain, Layer sample) {
        const auto first = static_cast<unsigned>(start * sampleRate);
        const auto end = std::min(dry.size(), std::size_t(first + length * sampleRate));
        for (auto i = std::size_t(first); i < end; ++i) {
            const float t = float(i - first) / sampleRate;
            dry[i] += gain * envelope(t, length, attack, decay) * sample(t);
        }
    }

    void tone(float start, float length, float gain, float from, float to,
              float decay, float attack = .002f, float bend = .035f) {
        layer(start, length, attack, decay, gain, [=](float t) {
            const float phase = to*t - (from-to)*bend*std::expm1(-t/bend);
            return wave(phase);
        });
    }

    void texture(float start, float length, float gain, float lower, float upper,
                 float attack, float decay, float flutter = 0.f) {
        noise.low = noise.high = 0;
        layer(start, length, attack, decay, gain, [&](float t) {
            return noise.band(lower, upper) * (.78f + .22f * wave(t*flutter + .25f));
        });
    }

    void droplet(float start, float gain, float pitch) {
        // The trapped air pocket rises in pitch as it shrinks.
        tone(start, .048f, gain, pitch, pitch*1.52f, .009f, .0007f, .013f);
        texture(start, .017f, gain*1.4f, .11f, .69f, .0004f, .004f);
    }

    void knock(float start, float gain, float body, float rim, float length) {
        tone(start, length, gain, body*1.35f, body, length*.21f);
        tone(start, length, gain*.31f, rim, rim*.95f, length*.29f);
        texture(start, length*.48f, gain*.66f, .05f, .72f, .001f, length*.09f);
    }

    void chime(float start, float gain, float pitch, float length) {
        tone(start, length, gain, pitch, pitch, length*.29f, .006f);
        tone(start, length*.7f, gain*.27f, pitch*2.01f, pitch*2.01f, length*.12f);
        tone(start, length*.5f, gain*.15f, pitch*3.47f, pitch*3.45f, length*.07f);
    }

    Clip stereo(float room) const {
        constexpr unsigned leftNear = 643, rightNear = 863;
        constexpr unsigned rightFar = 1489, leftFar = 2017;
        Clip clip(dry.size() + leftFar);
        float reflected = 0;
        for (unsigned i = 0; i < dry.size(); ++i) {
            const float direct = dry[i];
            reflected += .17f * (direct - reflected);
            clip[i].left += direct;
            clip[i].right += direct;
            clip[i + leftNear].left += room * reflected;
            clip[i + rightNear].right += room * reflected;
            clip[i + leftFar].left += .34f * room * reflected;
            clip[i + rightFar].right -= .49f * room * reflected;
        }
        return clip;
    }
};

Clip makeEffect(Sound sound) {
    constexpr std::array lengths{
        .20f, .19f, .23f, .30f, .22f, .22f, .48f, .45f, .69f, .31f,
        .33f, .23f, .32f, .19f, .86f, .54f, .13f, .59f, .39f, .76f, 1.08f,
        .35f, 1.42f, 2.92f, 1.18f, 1.71f, .16f, 1.35f, .76f, .49f, 1.40f,
        .25f, .57f, .13f, 1.57f, 1.30f, .18f, .35f, .32f, .45f, .23f, .19f,
        .258f, .80f, .20f, .31f, .16f, .28f, .74f, .34f, .65f
    };
    static_assert(lengths.size() == soundCount);
    const auto index = static_cast<unsigned>(sound);
    Effect e(lengths[index], 0x9186f435u + index*0x739c45u);
    float room = .16f;

    switch (sound) {
    case Sound::Step:
        e.knock(0, .35f, 90, 485, .10f);
        e.knock(.069f, .23f, 138, 790, .088f);
        e.texture(.039f, .14f, .30f, .086f, .60f, .032f, .049f, 29);
        break;
    case Sound::Carpet:
        e.knock(0, .19f, 71, 240, .09f);
        e.texture(0, .12f, .29f, .13f, .31f, .041f, .065f, 43);
        e.texture(.076f, .091f, .20f, .05f, .43f, .019f, .04f, 71);
        room = .07f;
        break;
    case Sound::Jump:
        e.knock(.036f, .25f, 140, 370, .085f);
        e.texture(0, .22f, .48f, .026f, .28f, .038f, .097f, 17);
        break;
    case Sound::Land:
        e.knock(0, .46f, 61, 305, .17f);
        e.knock(.046f, .25f, 98, 439, .095f);
        e.texture(0, .27f, .31f, .023f, .44f, .006f, .083f, 22);
        break;
    case Sound::Hit:
        e.knock(0, .34f, 236, 1473, .10f);
        e.texture(0, .095f, .63f, .24f, .88f, .001f, .025f);
        e.knock(.049f, .15f, 152, 715, .094f);
        break;
    case Sound::Punch:
        e.texture(0, .061f, .92f, .061f, .81f, .0006f, .012f);
        e.tone(0, .21f, .77f, 197, 65, .054f, .001f, .014f);
        e.tone(.003f, .115f, .28f, 395, 146, .025f, .001f, .011f);
        e.texture(.006f, .16f, .83f, .012f, .18f, .008f, .047f, 31);
        e.knock(.024f, .20f, 105, 524, .085f);
        room = .22f;
        break;
    case Sound::Slap:
        // The heel of the palm lands first. The fingers follow a few milliseconds apart.
        e.tone(0, .092f, .38f, 385, 154, .019f, .0006f, .009f);
        e.texture(0, .049f, .87f, .08f, .74f, .0003f, .010f);
        for (float start : {.002f, .0055f, .009f, .014f}) {
            e.texture(start, .027f, .78f, .24f, .97f, .0002f, .005f);
            e.tone(start, .029f, .14f, 1090 - start*34000, 465, .005f, .0003f, .004f);
        }
        e.texture(.012f, .14f, .56f, .055f, .43f, .002f, .028f);
        room = .26f;
        break;
    case Sound::Pump:
        e.texture(0,.35f,1.3f,.032f,.87f,.001f,.076f);
        e.tone(0,.29f,1.f,143,39,.047f,.001f,.056f);
        e.texture(.028f,.42f,.64f,.02f,.35f,.004f,.13f,37);
        for (float start:{.23f,.44f}) {
            e.texture(start,.12f,.47f,.18f,.76f,.015f,.05f);
            e.knock(start+.104f,.4f,483,2160,.095f);
        }
        room=.34f;
        break;
    case Sound::Charge:
        e.tone(0,.33f,.34f,119,927,.57f,.105f,.18f);
        e.tone(.03f,.30f,.19f,208,1840,.45f,.142f,.17f);
        break;
    case Sound::Impulse:
        e.tone(0,.48f,.94f,310,32,.09f,.002f,.105f);
        e.tone(.012f,.42f,.39f,1170,77,.031f,.001f,.086f);
        e.texture(0,.58f,.78f,.012f,.31f,.012f,.19f);
        room=.46f;
        break;
    case Sound::Gun:
        e.texture(0, .10f, 1.33f, .078f, .99f, .001f, .018f);
        e.tone(0, .17f, .79f, 207, 53, .046f, .001f, .022f);
        e.texture(.011f, .43f, .68f, .033f, .45f, .006f, .122f, 31);
        e.knock(.093f, .16f, 366, 2071, .073f);
        e.knock(.13f, .13f, 274, 1417, .097f);
        room = .39f;
        break;
    case Sound::Casing:
        e.chime(.017f, .31f, 1844, .11f);
        e.chime(.131f, .23f, 2016, .091f);
        e.chime(.204f, .18f, 1691, .082f);
        e.chime(.253f, .12f, 1813, .073f);
        e.chime(.285f, .085f, 2167, .056f);
        e.texture(.245f, .155f, .29f, .36f, .91f, .01f, .075f, 75);
        break;
    case Sound::Shatter:
        e.texture(0, .24f, 1.12f, .28f, 1, .001f, .072f, 40);
        e.knock(0, .32f, 389, 1491, .09f);
        for (unsigned shard = 0; shard < 19; ++shard) {
            const float offset = .038f + .49f * float(shard) / 19.f + .026f * e.noise.next();
            const float pitch = 1220.f + 1940.f * (e.noise.next() + 1.f);
            e.chime(offset, .12f / (1.f + .16f*shard), pitch, .12f);
        }
        room = .30f;
        break;
    case Sound::Thud:
        e.knock(0, .48f, 55, 389, .22f);
        e.knock(.043f, .22f, 112, 594, .19f);
        e.texture(.012f, .23f, .37f, .034f, .43f, .019f, .07f, 27);
        break;
    case Sound::Equip:
        e.texture(0, .21f, .48f, .12f, .68f, .035f, .07f, 29);
        e.knock(.061f, .25f, 283, 1421, .081f);
        e.knock(.131f, .35f, 421, 2390, .106f);
        e.knock(.221f, .20f, 215, 1878, .085f);
        break;
    case Sound::Grab:
        e.knock(0, .24f, 242, 1260, .048f);
        e.texture(.019f, .157f, .25f, .043f, .36f, .014f, .060f, 43);
        e.knock(.046f, .11f, 376, 1790, .027f);
        e.knock(.081f, .10f, 354, 1850, .026f);
        e.knock(.120f, .13f, 330, 1650, .035f);
        e.knock(.163f, .18f, 171, 750, .057f);
        room = .09f;
        break;
    case Sound::Drop:
        e.knock(0, .38f, 102, 747, .155f);
        e.knock(.086f, .23f, 234, 1032, .14f);
        e.texture(.061f, .22f, .41f, .10f, .65f, .03f, .072f, 42);
        break;
    case Sound::WinchRelease:
        e.knock(0, .27f, 189, 1250, .061f);
        e.texture(.008f, .115f, .27f, .079f, .52f, .007f, .039f, 62);
        e.knock(.029f, .13f, 441, 2300, .029f);
        e.knock(.055f, .10f, 382, 1950, .034f);
        e.knock(.109f, .19f, 157, 630, .070f);
        room = .10f;
        break;
    case Sound::Portal:
        e.texture(0, .74f, .49f, .022f, .42f, .18f, .38f, 7);
        e.tone(0, .34f, .26f, 94, 960, .28f, .045f, .21f);
        e.tone(.28f, .48f, .29f, 770, 73, .24f, .016f, .083f);
        e.chime(.49f, .13f, 587, .36f);
        e.chime(.56f, .08f, 881, .29f);
        room = .27f;
        break;
    case Sound::Page:
        e.texture(0, .40f, .66f, .14f, .71f, .11f, .32f, 18);
        e.texture(.081f, .27f, .49f, .40f, .94f, .05f, .19f, 47);
        e.texture(.319f, .15f, .55f, .20f, .88f, .006f, .035f, 42);
        e.knock(.392f, .15f, 266, 769, .092f);
        break;
    case Sound::Click:
        e.knock(0, .26f, 317, 1964, .054f);
        e.knock(.029f, .14f, 700, 2500, .061f);
        room = .06f;
        break;
    case Sound::Success:
        e.chime(0, .27f, 531, .22f);
        e.chime(.091f, .27f, 709, .31f);
        e.chime(.184f, .26f, 944, .39f);
        break;
    case Sound::Error:
        e.tone(0, .19f, .29f, 352, 278, .08f, .009f);
        e.tone(0, .19f, .20f, 371, 288, .08f, .009f);
        e.tone(.16f, .21f, .30f, 217, 168, .083f, .006f);
        e.texture(0, .34f, .19f, .03f, .37f, .012f, .092f, 38);
        break;
    case Sound::Request:
        e.chime(0, .29f, 774, .33f);
        e.chime(.073f, .22f, 594, .33f);
        e.chime(.32f, .29f, 774, .40f);
        break;
    case Sound::Lift:
        e.chime(0, .41f, 659, .74f);
        e.chime(.274f, .34f, 493, .79f);
        e.texture(.47f, .56f, .36f, .022f, .24f, .12f, .51f, 19);
        e.tone(.44f, .59f, .18f, 108, 76, .38f, .13f);
        room = .25f;
        break;
    case Sound::Mug:
        e.knock(0, .24f, 184, 675, .08f);
        e.chime(.003f, .30f, 981, .30f);
        e.chime(.058f, .13f, 1311, .22f);
        break;
    case Sound::Slosh:
        e.texture(0, .093f, .29f, .043f, .32f, .018f, .036f, 34);
        e.droplet(.019f, .15f, 1040);
        e.texture(.091f, .109f, .25f, .026f, .26f, .021f, .043f, 28);
        e.droplet(.114f, .13f, 628);
        room = .09f;
        break;
    case Sound::Spill:
        e.texture(0, .095f, .64f, .05f, .53f, .002f, .026f, 47);
        e.tone(0, .074f, .19f, 346, 167, .018f, .001f, .008f);
        e.droplet(.005f, .24f, 547);
        e.droplet(.023f, .17f, 919);
        for (unsigned i = 0; i < 17; ++i) {
            const float progress = (i + .4f*e.noise.next()) / 17.f;
            const float pitch = 1560 + 930*e.noise.next();
            e.droplet(.009f + .19f*progress*progress, .105f - .063f*progress, pitch);
        }
        e.droplet(.203f, .13f, 732);
        e.droplet(.262f, .083f, 1241);
        break;
    case Sound::Gulp:
        // A wet intake closes into a muffled throat sound, then the air returns.
        e.texture(0, .087f, .46f, .034f, .29f, .016f, .044f, 39);
        e.droplet(.029f, .12f, 714);
        e.tone(.045f, .078f, .21f, 256, 485, .028f, .006f, .022f);
        e.tone(.103f, .136f, .32f, 239, 91, .036f, .003f, .017f);
        e.tone(.104f, .081f, .15f, 557, 310, .019f, .002f, .014f);
        e.texture(.099f, .083f, .62f, .026f, .25f, .004f, .021f);
        e.texture(.158f, .122f, .26f, .018f, .17f, .028f, .056f, 18);
        room = .065f;
        break;
    case Sound::Coffee:
        e.knock(0, .23f, 193, 875, .11f);
        e.tone(.063f, 1.22f, .22f, 93, 154, .79f, .18f, .21f);
        e.texture(.18f, 1.16f, .44f, .11f, .48f, .24f, .82f, 38);
        e.texture(.33f, .99f, .31f, .02f, .29f, .27f, .76f, 13);
        e.knock(1.24f, .16f, 213, 871, .11f);
        break;
    case Sound::Flush:
        e.knock(0, .33f, 200, 1252, .098f);
        e.texture(.057f, 1.64f, 1.04f, .065f, .67f, .19f, .91f, 11);
        e.texture(.096f, 2.73f, .92f, .009f, .22f, .31f, 1.37f, 7);
        e.texture(.64f, 1.47f, .76f, .035f, .40f, .28f, 1.13f, 17);
        e.tone(.81f, 1.35f, .32f, 99, 47, .77f, .26f, .37f);
        e.texture(1.77f, 1.13f, .38f, .27f, .85f, .13f, .65f, 29);
        e.tone(2.07f, .16f, .12f, 240, 498, .06f, .022f);
        e.tone(2.37f, .16f, .09f, 384, 516, .06f, .021f);
        room = .42f;
        break;
    case Sound::Water:
        e.knock(0, .19f, 163, 642, .08f);
        e.texture(.033f, 1.04f, .89f, .17f, .84f, .075f, .76f, 49);
        e.texture(.077f, .98f, .61f, .051f, .47f, .11f, .92f, 24);
        e.tone(1.045f, .115f, .16f, 541, 990, .038f, .002f);
        room = .33f;
        break;
    case Sound::Dryer:
        e.knock(0, .25f, 304, 786, .092f);
        e.tone(.028f, 1.58f, .23f, 75, 193, 1.36f, .14f, .19f);
        e.tone(.053f, 1.46f, .16f, 158, 388, 1.15f, .21f, .20f);
        e.texture(.034f, 1.54f, .87f, .029f, .56f, .23f, 1.26f, 51);
        e.tone(1.28f, .39f, .15f, 191, 61, .24f, .04f, .12f);
        room = .27f;
        break;
    case Sound::Switch:
        e.knock(0, .20f, 361, 2660, .046f);
        e.knock(.039f, .19f, 190, 1320, .081f);
        break;
    case Sound::Vending:
        e.knock(0, .22f, 279, 1196, .12f);
        e.tone(.073f, .77f, .27f, 139, 229, .45f, .055f, .11f);
        e.texture(.094f, .74f, .50f, .075f, .56f, .077f, .44f, 37);
        e.knock(.69f, .55f, 92, 472, .22f);
        e.knock(.85f, .32f, 143, 589, .22f);
        e.knock(.99f, .18f, 116, 856, .23f);
        break;
    case Sound::Bell:
        e.knock(0, .21f, 272, 1387, .12f);
        e.chime(.006f, .48f, 1019, .74f);
        e.tone(.007f, .66f, .13f, 1393, 1388, .26f);
        break;
    case Sound::Bin:
        e.knock(0, .34f, 187, 596, .18f);
        e.texture(.04f, .26f, .54f, .086f, .57f, .07f, .15f, 26);
        e.knock(.25f, .31f, 122, 313, .19f);
        break;
    case Sound::Copier:
        e.knock(0, .26f, 163, 1034, .11f);
        e.tone(.079f, .90f, .22f, 104, 173, .63f, .10f, .13f);
        e.texture(.11f, .81f, .44f, .096f, .54f, .093f, .75f, 24);
        e.chime(.58f, .12f, 712, .13f);
        e.texture(.76f, .52f, .63f, .16f, .79f, .073f, .30f, 31);
        e.knock(1.07f, .26f, 299, 764, .22f);
        break;
    case Sound::Stamp:
        e.knock(0, .64f, 128, 593, .151f);
        e.texture(0, .055f, .69f, .034f, .48f, .001f, .017f);
        e.knock(.011f, .37f, 357, 1880, .064f);
        e.tone(.012f, .104f, .115f, 1273, 1252, .029f, .0005f);
        e.texture(.074f, .049f, .39f, .11f, .64f, .018f, .031f);
        e.knock(.112f, .34f, 426, 2144, .095f);
        e.knock(.126f, .16f, 283, 1131, .069f);
        e.tone(.113f, .137f, .087f, 1457, 1473, .035f, .001f);
        break;
    case Sound::Door:
        e.knock(0, .25f, 223, 681, .083f);
        e.tone(.074f, .34f, .19f, 777, 183, .17f, .073f, .12f);
        e.texture(.026f, .39f, .55f, .042f, .46f, .039f, .19f, 13);
        e.knock(.342f, .46f, 80, 320, .21f);
        break;
    case Sound::Key:
        e.knock(0, .21f, 446, 1839, .038f);
        e.texture(0, .051f, .37f, .34f, .80f, .001f, .013f);
        e.knock(.055f, .15f, 524, 2388, .063f);
        room = .06f;
        break;
    case Sound::Printer:
        e.knock(0, .18f, 211, 1054, .1f);
        for (unsigned stroke = 0; stroke < 4; ++stroke) {
            const float start = .12f + .27f*stroke;
            e.tone(start, .24f, .23f, 245 + 31*stroke, 172, .15f, .018f, .14f);
            e.texture(start, .22f, .54f, .14f, .72f, .027f, .18f, 63);
            e.knock(start + .167f, .18f, 301, 1571, .081f);
        }
        e.texture(1.15f, .39f, .60f, .20f, .88f, .068f, .19f, 23);
        break;
    case Sound::Alarm:
        for (float start : {0.f, .38f, .76f}) {
            e.tone(start, .37f, .33f, 511, 1070, .30f, .031f, .099f);
            e.tone(start, .33f, .14f, 1031, 2143, .23f, .036f, .10f);
            e.texture(start, .37f, .25f, .19f, .52f, .06f, .25f, 27);
        }
        room = .30f;
        break;
    case Sound::WinchPush:
        e.knock(0, .23f, 146, 960, .078f);
        e.texture(.005f, .089f, .27f, .072f, .46f, .005f, .027f);
        e.knock(.063f, .13f, 314, 1430, .042f);
        room = .10f;
        break;
    case Sound::DoorFit:
        e.texture(0, .126f, .22f, .079f, .38f, .016f, .059f);
        e.knock(.048f, .21f, 139, 640, .079f);
        e.knock(.127f, .28f, 113, 475, .096f);
        e.texture(.18f, .087f, .16f, .17f, .54f, .011f, .033f);
        e.knock(.238f, .17f, 312, 1720, .059f);
        break;
    case Sound::DoorUnfit:
        e.knock(0, .16f, 335, 1700, .051f);
        e.knock(.047f, .12f, 230, 1140, .058f);
        e.texture(.061f, .180f, .26f, .058f, .42f, .023f, .082f);
        e.knock(.19f, .22f, 126, 580, .099f);
        break;
    case Sound::Chuckle: {
        struct Pulse { float start, length, pitch, firstFormant, secondFormant, gain; };
        constexpr std::array pulses{
            Pulse{0, .126f, 205, 615, 1630, .38f},
            Pulse{.127f, .123f, 228, 675, 1700, .36f},
            Pulse{.25f, .160f, 242, 560, 1900, .27f}
        };
        for (const auto &pulse : pulses) {
            std::array<float, 13> harmonics{};
            float total = 0;
            const auto resonance = [](float frequency, float center, float width) {
                const float distance = (frequency - center) / width;
                return std::exp(-.5f * distance * distance);
            };
            for (unsigned i = 0; i < harmonics.size(); ++i) {
                const float harmonic = float(i + 1);
                const float frequency = pulse.pitch * harmonic;
                harmonics[i] = (.23f + resonance(frequency, pulse.firstFormant, 145.f) +
                               .66f * resonance(frequency, pulse.secondFormant, 240.f)) / harmonic;
                total += harmonics[i];
            }
            // A breath opens each pulse before the vowel sounds.
            e.texture(pulse.start, .071f, .21f, .047f, .38f, .006f, .024f);
            e.layer(pulse.start + .016f, pulse.length, .014f, .077f, pulse.gain / total, [&](float t) {
                const float arc = (1.f - std::cos(tau * t / pulse.length)) / tau;
                const float phase = pulse.pitch * t + 21.f * pulse.length * arc;
                float voice = 0;
                for (unsigned i = 0; i < harmonics.size(); ++i)
                    voice += harmonics[i] * wave(phase * (i + 1));
                return voice;
            });
        }
        room = .12f;
        break;
    }
    case Sound::Mop:
        e.texture(0, .204f, .35f, .024f, .23f, .043f, .122f, 17);
        e.texture(.022f, .168f, .21f, .13f, .56f, .028f, .082f, 39);
        e.texture(.098f, .119f, .17f, .011f, .10f, .022f, .066f, 24);
        room = .08f;
        break;
    case Sound::Cups:
        e.tone(0, .139f, .116f, 1940, 1940, .039f, .0008f);
        e.tone(0, .083f, .072f, 3080, 3080, .020f, .0006f);
        e.tone(0, .051f, .041f, 4490, 4490, .010f, .0005f);
        e.texture(0, .016f, .12f, .20f, .74f, .001f, .003f);
        e.tone(.058f, .119f, .093f, 2205, 2205, .033f, .0008f);
        e.tone(.058f, .065f, .060f, 3476, 3476, .017f, .0006f);
        e.tone(.061f, .041f, .025f, 4911, 4911, .009f, .0006f);
        e.knock(.096f, .063f, 251, 980, .041f);
        room = .13f;
        break;
    case Sound::ShortCircuit: {
        e.texture(0, .046f, .43f, .16f, .78f, .0005f, .009f);
        e.tone(0, .049f, .18f, 2810, 420, .012f, .0006f, .009f);
        // Let the last sparks cut through the tail of the shot.
        e.texture(.012f, .246f, .18f, .09f, .46f, .016f, .097f, 83);
        for (float start : {.034f, .053f, .088f, .10f, .146f, .202f}) {
            const float gain = .21f - .54f * start;
            const float pitch = 1830.f + 740.f * e.noise.next();
            e.texture(start, .022f, gain*1.6f, .21f, .81f, .0004f, .005f);
            e.tone(start, .035f, gain*.72f, pitch, pitch*.48f, .009f, .0008f, .007f);
        }
        room = .09f;
        break;
    }
    case Sound::Defibrillator: {
        e.tone(0, .322f, .088f, 330, 2050, .64f, .044f, .22f);
        e.tone(.31f, .065f, .15f, 988, 988, .093f, .005f);

        constexpr float contact = .42f;
        e.texture(contact, .04f, .46f, .12f, .78f, .0005f, .009f);
        e.tone(contact, .055f, .23f, 2200, 160, .014f, .0006f, .006f);
        e.texture(contact + .034f, .082f, .38f, .06f, .58f, .001f, .018f);
        e.tone(contact + .034f, .12f, .24f, 480, 92, .029f, .001f, .011f);

        e.chime(.565f, .17f, 659, .154f);
        e.chime(.64f, .18f, 880, .16f);
        room = .12f;
        break;
    }
    case Sound::Count:
        break;
    }
    return e.stereo(room);
}

struct Spatial {
    float gain = 1, pan = 0;
};

Spatial spatial(Pose listener, V position, float range) {
    const V local = listener.local(position);
    const float distanceSquared = Vector3LengthSqr(local);
    if (!std::isfinite(distanceSquared)) return {0, 0};
    const float pan = std::clamp(local.x / std::sqrt(distanceSquared + .64f), -1.f, 1.f);
    const float gain = 1.f / (1.f + distanceSquared / (range*range));
    return {gain, pan};
}

Stereo balance(Spatial source) {
    return {
        source.gain * std::sqrt(1.f - source.pan),
        source.gain * std::sqrt(1.f + source.pan)
    };
}

struct Room {
    Ambience level;
    Noise left{0x33172adeu}, right{0xf93bdcc3u};
    Noise air{0x22f3d9b1u}, water{0xdf738c9au}, staticNoise{0x113c5f20u}, winch{0x50c999b1u};
    float radioPan = 0, active = 0, radio = 0, grab = 0, alarm = 0;
    std::uint64_t frame = 0;

    static float radioTune(double time) {
        struct Note { float start, pitch, bass; };
        constexpr std::array notes{
            Note{0.f, 349.23f, 174.61f}, Note{.19f, 493.88f, 0.f},
            Note{.38f, 440.f, 0.f}, Note{.76f, 587.33f, 146.83f},
            Note{.95f, 523.25f, 0.f}, Note{1.14f, 329.63f, 164.81f},
            Note{1.52f, 392.f, 130.81f}, Note{1.90f, 349.23f, 174.61f}
        };
        float sound = 0;
        for (auto note : notes) {
            const float t = static_cast<float>(time) - note.start;
            if (t < 0.f || t >= .38f) continue;
            const float attack = envelope(t, .38f, .006f, .10f);
            const float wobble = .018f * wave(t*5.7f);
            sound += attack * (.099f * wave(t*note.pitch + wobble) +
                               .038f * wave(t*note.pitch*2.f) +
                               .016f * wave(t*note.pitch*3.01f));
            if (note.bass != 0.f)
                sound += .034f * attack * wave(t*note.bass);
        }
        return sound;
    }

    Stereo next(const Ambience &target, Spatial radioSource) {
        constexpr float move = .00026f;
        level.office += move * (target.office - level.office);
        level.outside += move * (target.outside - level.outside);
        level.washroom += move * (target.washroom - level.washroom);
        active += move * (target.busy - active);
        radio += move * ((target.radio ? radioSource.gain : 0.f) - radio);
        radioPan += move * (radioSource.pan - radioPan);
        grab += move * (float(target.grab) - grab);
        level.motor += move * (target.motor - level.motor);
        alarm += move * (float(target.alarm) - alarm);

        const double t = double(frame++) / sampleRate;
        const float fan = air.band(.0005f, .086f);
        const float vent = .36f + .64f * wave(.22*t) * wave(.22*t);
        const float roomTone = level.office * (
            .018f * wave(t*58.4 + .017f * wave(t*1.9)) +
            .008f * wave(t*119.1) +
            fan * (.067f + .021f * wave(t*12.6)) +
            active * (.020f * wave(t*47.7) + .022f * fan * wave(t*33.8)));

        const float wind = .62f + .30f * wave(t*.19) + .08f * wave(t*.63);
        const float breeze = level.outside * .19f * wind * fan;
        const double birdTime = std::fmod(t, 11.7);
        float bird = 0;
        if (birdTime > 3.1 && birdTime < 3.8) {
            const float chirp = static_cast<float>(std::fmod(birdTime - 3.1, .232));
            const float rise = chirp * (1880.f + 1270.f * chirp);
            bird = level.outside * .053f * envelope(chirp, .126f, .026f, .062f) *
                   (wave(rise) + .27f * wave(rise * 1.51f));
        }

        const float waterRush = water.band(.038f, .31f);
        const float drip = static_cast<float>(std::fmod(t, 2.93));
        const auto drop = [](float delay) {
            if (delay < 0.f || delay > .14f) return 0.f;
            return envelope(delay, .14f, .003f, .031f) * wave(delay * (970.f + 540.f*delay));
        };
        const float wash = level.washroom * (.031f * wave(t*89.4) +
                           .048f * vent * fan + .032f * waterRush + .033f * drop(drip));
        const float washEcho = level.washroom * .017f * drop(drip - .039f);
        const float stereoAir = .055f * level.outside + .025f * level.office;

        const float strain = winch.band(.009f, .095f);
        const float gear = .62f + .27f * wave(t*26.3) + .11f * wave(t*29.7);
        const float held = grab * gear * (.063f * strain + .009f * wave(t*75.2));
        const float sirenTime = static_cast<float>(std::fmod(t, 1.66));
        const float siren = alarm * envelope(sirenTime, 1.21f, .07f, .77f) *
                            (.080f * wave(t*484 + 30.f * wave(t*.72)) +
                             .035f * wave(t*970 + 60.f * wave(t*.72)));

        const double tuneTime = std::fmod(t, 6.8);
        const float hiss = staticNoise.band(.12f, .49f);
        const float broadcast = radio * (radioTune(tuneTime) * (.92f + .08f * wave(t*19.3)) +
                                         .017f * hiss);
        const float radioEcho = .13f * radio * radioTune(tuneTime - .036);
        const Stereo panned = balance({broadcast, radioPan});
        const float motor=level.motor*(.059f*wave(t*78)+.022f*wave(t*157)+.04f*strain);
        const float common = roomTone + breeze + wash + held + siren + motor;
        return {
            common + stereoAir * left.band(.004f, .29f) + .77f * bird +
                panned.left + radioEcho,
            common + stereoAir * right.band(.004f, .26f) + .35f * bird +
                panned.right + washEcho - .6f*radioEcho
        };
    }
};

// The render thread, mixer and device callback each own one end of a queue.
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

struct SceneAudio {
    Pose listener;
    Ambience ambience;
};

struct Event {
    Sound sound;
    V pos;
    float gain;
    bool positioned;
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
    std::atomic<float> gain{1.f};
    Queue<SceneAudio, 16> scenes;
    Queue<Event, 128> events;
#ifdef __EMSCRIPTEN__
    Pcm &pcm = speaker;
#else
    Pcm pcm;
#endif
};

struct Voice {
    const Clip *clip = nullptr;
    Event event{};
    Stereo gain;
    float frame = 0, pitch = 1, priority = 0;
};

struct Mixer {
    std::array<Clip, soundCount> effects;
    std::array<Voice, 40> voices;
    SceneAudio scene;
    Room room;
    Noise random{0xd22843c9u};
    Noise hardwareVariation{0x9fec2a47u};
    Noise playerVariation{0x681fd27bu};
    std::array<Stereo, blockFrames> block;
    float gain = 1, typing = .4f;
    bool typingRight = false;

    bool prepare(const std::atomic<bool> &stop) {
        for (unsigned i = 0; i < effects.size(); ++i) {
            if (stop.load(std::memory_order_acquire)) return false;
            effects[i] = makeEffect(static_cast<Sound>(i));
        }
        return true;
    }

    Spatial locate(Event event) const {
        const bool loud = event.sound == Sound::Gun || event.sound == Sound::Alarm;
        auto source = event.positioned ? spatial(scene.listener, event.pos, loud ? 13.f : 5.f) : Spatial{};
        source.gain *= event.gain;
        return source;
    }

    void start(Event event) {
        auto source = locate(event);
        if (source.gain < .006f) return;
        const Clip &clip = effects[static_cast<unsigned>(event.sound)];
        const bool notification = event.sound == Sound::Request || event.sound == Sound::Error ||
                                  event.sound == Sound::Success || event.sound == Sound::Lift;
        const float priority = source.gain * (notification ? 2.f : 1.f);
        auto weakest = voices.begin();
        for (auto voice = voices.begin(); voice != voices.end(); ++voice) {
            if (!voice->clip) {
                weakest = voice;
                break;
            }
            if (voice->priority < weakest->priority) weakest = voice;
        }
        if (weakest->clip && weakest->priority > priority) return;

        const bool varied = event.sound == Sound::Step || event.sound == Sound::Carpet ||
                            event.sound == Sound::Key || event.sound == Sound::Hit ||
                            event.sound == Sound::Casing || event.sound == Sound::Thud ||
                            event.sound == Sound::ShortCircuit;
        float pitch = varied ? 1.f + .087f * random.next() : 1.f;
        switch (event.sound) {
        case Sound::Slosh:
        case Sound::Spill:
        case Sound::Slap:
        case Sound::Gulp:
        case Sound::Punch:
            pitch += .098f * playerVariation.next();
            break;
        case Sound::Stamp:
            pitch += .035f * playerVariation.next();
            break;
        case Sound::Grab:
        case Sound::WinchRelease:
        case Sound::WinchPush:
        case Sound::DoorFit:
        case Sound::DoorUnfit:
            pitch += .061f * hardwareVariation.next();
            break;
        default:
            break;
        }
        *weakest = {&clip, event, balance(source), 0.f, pitch, priority};
    }

    void mix(Voice &voice) {
        if (!voice.clip) return;
        Event emitter = voice.event;
        const float time = voice.frame / sampleRate;
        if (emitter.sound == Sound::Lift) {
            // The chime stays at the door while the lift motor recedes into the shaft.
            emitter.pos.y += 3.f * unit((time - .44f) / .64f);
        }
        Spatial source = locate(emitter);
        if (emitter.sound == Sound::Portal) {
            // Cross the listener at the scan reversal, then settle in the centre.
            source.pan = .77f * wave((time-.30f)/1.04f) * unit((.83f-time)/.29f);
        }
        if (emitter.sound == Sound::Printer) {
            const float carriage = unit((time - .10f) / .08f) * unit((1.17f - time) / .12f);
            source.pan = std::clamp(source.pan + .12f * carriage * wave(time / .27f), -1.f, 1.f);
        }
        const Stereo target = balance(source);
        const float leftStep = (target.left - voice.gain.left) / blockFrames;
        const float rightStep = (target.right - voice.gain.right) / blockFrames;
        const auto &clip = *voice.clip;

        for (auto &sample : block) {
            const auto i = static_cast<unsigned>(voice.frame);
            if (i + 1 >= clip.size()) {
                voice.clip = nullptr;
                break;
            }
            const float fraction = voice.frame - i;
            sample.left += std::lerp(clip[i].left, clip[i+1].left, fraction) * voice.gain.left;
            sample.right += std::lerp(clip[i].right, clip[i+1].right, fraction) * voice.gain.right;
            voice.gain.left += leftStep;
            voice.gain.right += rightStep;
            voice.frame += voice.pitch;
        }
        voice.priority *= .978f;
    }

    void render(AudioState &state) {
        const Ambience &a = scene.ambience;
        const auto radioSource = spatial(scene.listener, a.radioPosition, 3.1f);
        for (auto &sample : block) sample = room.next(a, radioSource);

        // A sparse keyboard bed fills active offices without counting individual desks.
        typing -= blockFrames / float(sampleRate);
        if (typing <= 0 && a.office * a.busy > .04f) {
            const V pos = scene.listener.point({typingRight ? 4.2f : -4.6f, -.8f, -4.f});
            start({Sound::Key, pos, (.12f + .05f * random.next()) * a.office * a.busy, true});
            typingRight = !typingRight;
            const float burst = random.next();
            typing = burst > -.52f ? .078f + .025f * burst : .31f + .55f * (1.f - a.busy);
        }
        for (auto &voice : voices) mix(voice);

        const float target = state.gain.load(std::memory_order_relaxed);
        const auto limit = [](float value) { return value / (1.f + std::abs(value)); };
        for (auto &sample : block) {
            gain += .002f * (target - gain);
            sample.left = gain * limit(sample.left);
            sample.right = gain * limit(sample.right);
        }
        state.pcm.push(block);
    }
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

    Mixer mixer;
    mixer.gain = state.gain.load(std::memory_order_relaxed);
    if (!mixer.prepare(state.stop)) return;

#ifndef __EMSCRIPTEN__
    const auto stream = LoadAudioStream(sampleRate, 32, 2);
    if (!IsAudioStreamValid(stream)) return;
    const Stream streamOwner{stream};
    SetAudioStreamPan(stream, 0.f);
    callbackQueue.store(&state.pcm, std::memory_order_release);
    SetAudioStreamCallback(stream, fillStream);
#endif

    const auto readScene = [&](unsigned, SceneAudio scene) { mixer.scene = scene; };
    const auto readEvent = [&](unsigned, Event event) { mixer.start(event); };
    state.scenes.pop(16, readScene);
    mixer.render(state);
    mixer.render(state);
    if (state.stop.load(std::memory_order_acquire)) return;
    state.accepting.store(true, std::memory_order_release);
#ifndef __EMSCRIPTEN__
    PlayAudioStream(stream);
#endif

    while (!state.stop.load(std::memory_order_acquire)) {
        state.scenes.pop(16, readScene);
        state.events.pop(128, readEvent);
        if (state.pcm.space() >= 2*blockFrames)
            mixer.render(state);
        else
            std::this_thread::sleep_for(2ms);
    }
}

} // namespace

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
        if (static_cast<unsigned>(event.sound) >= soundCount || event.gain <= 0.f) return;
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

void Audio::update(Pose listener, Ambience ambience, float) {
    if (!impl) return;
    ambience.office = unit(ambience.office);
    ambience.outside = unit(ambience.outside);
    ambience.washroom = unit(ambience.washroom);
    ambience.busy = unit(ambience.busy);
    const SceneAudio scene{listener, ambience};
    impl->state->scenes.push(std::span{&scene, 1});
}

void Audio::sound(Sound sound, float volume) {
    if (impl) impl->play({sound, {}, unit(volume), false});
}

void Audio::at(Sound sound, V pos, float volume) {
    if (impl) impl->play({sound, pos, unit(volume), true});
}

void Audio::volume(float gain) {
    if (impl) impl->state->gain.store(unit(gain), std::memory_order_relaxed);
}

} // namespace office
