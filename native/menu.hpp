#pragma once
#include "text.hpp"
#include "desk.hpp"
#include "forks.hpp"
#include "gamepad.hpp"
#include <array>
#include <deque>

namespace office {
#if defined(__EMSCRIPTEN__)
namespace web { bool coarsePointer(); }
#endif

enum class Page { Closed, Dispatch, Inspect, Spawn, Note, Queue, Coffee, Tools, ChooseDoor, Copy, Forks, ChooseSource, Help, Settings };
enum class Action { None, Visit, Landmark, Equip, DoorTarget, Prop, Note, Quit, Reset, Rebuild, Training };
struct Decision {
    Action action = Action::None;
    string value;
    int number = 0;
};
struct Settings {
    enum class Preset { Economy, Balanced, High, Custom };
    enum class Layout { Auto, Desktop, Touch };

    struct Graphics {
        int quality, resolution;
        bool shadows, occlusion, effects;
        constexpr bool operator==(const Graphics &) const = default;
    };

    static constexpr int minResolution = 50;
    static constexpr int maxResolution = 100;
    static constexpr std::array frameLimits{0, 30, 60, 90, 120, 144, 165};
    static constexpr std::array<Graphics, 3> graphicsPresets{{
        {0, 50, false, true, false},
        {1, 70, true, true, false},
        {2, 100, true, true, true},
    }};
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    static constexpr Preset defaultPreset = Preset::Balanced;
    static constexpr int defaultFrameLimit = 60;
#else
    static constexpr Preset defaultPreset = Preset::High;
    static constexpr int defaultFrameLimit = 165;
#endif
    static constexpr Graphics defaultGraphics = graphicsPresets[static_cast<int>(defaultPreset)];

    float sensitivity = 1.0f;
    float fov = 69.0f;
    float volume = 0.65f;
    float brightness = 1.0f;
    bool bob = true, effects = defaultGraphics.effects, lcd = true, hints = true, shadows = defaultGraphics.shadows;
    bool invert = false, fullscreen = false;
    int quality = defaultGraphics.quality;
    int resolution = defaultGraphics.resolution;
    int frameLimit = defaultFrameLimit;
    bool occlusion = defaultGraphics.occlusion;
    Layout layout = Layout::Auto;
    struct LcdEffect {
        bool enabled;
        int strength;
        constexpr float amount() const { return enabled ? strength * .01f : 0.f; }
        constexpr bool operator==(const LcdEffect &) const = default;
    };
    LcdEffect aberration{true, 20}, vibration{true, 15};
    Desk desk;
    float effectsVolume = 1, ambienceVolume = 1, radioVolume = 1, alertVolume = 1;

    constexpr void resetMix() {
        effectsVolume = ambienceVolume = radioVolume = alertVolume = 1;
    }

    constexpr bool touchLayout() const {
#if defined(__ANDROID__)
        return layout == Layout::Auto || layout == Layout::Touch;
#elif defined(__EMSCRIPTEN__)
        return layout == Layout::Touch || (layout == Layout::Auto && web::coarsePointer());
#else
        return layout == Layout::Touch;
#endif
    }

    constexpr void applyPreset(Preset preset) {
        if (preset == Preset::Custom) return;
        const auto &graphics = graphicsPresets[static_cast<int>(preset)];
        quality = graphics.quality;
        resolution = graphics.resolution;
        shadows = graphics.shadows;
        occlusion = graphics.occlusion;
        effects = graphics.effects;
    }

    constexpr Preset preset() const {
        const Graphics graphics{quality, resolution, shadows, occlusion, effects};
        for (size_t i = 0; i < graphicsPresets.size(); ++i) {
            if (graphics == graphicsPresets[i]) return static_cast<Preset>(i);
        }
        return Preset::Custom;
    }

    static constexpr bool validFrameLimit(int limit) {
        for (int value : frameLimits) {
            if (value == limit) return true;
        }
        return false;
    }
};

struct Toast {
    string text;
    double until;
    bool error;
};

inline const Toast *menuNotice(const std::deque<Toast> &notifications, double clock) {
    const Toast *latest = nullptr;
    for (auto it = notifications.rbegin(); it != notifications.rend(); ++it) {
        if (it->until < clock) continue;
        if (it->error) return &*it;
        if (!latest) latest = &*it;
    }
    return latest;
}

// Only the game toggles cursor capture. Opening a menu suppresses all tool input.
class Menu {
public:
    Menu();
    ~Menu();
    Page page() const;
    bool ready() const;
    void open(Page page, const Snapshot &snapshot, const string &id);
    ForkView forks(const Snapshot &snapshot) const;
    void forkResult(const Snapshot &snapshot,const Notice &notice);
    void clearForks();
    void showLcdSettings(Settings::Layout layout);
    void showAudioSettings(Settings::Layout layout);
    void close();
    Decision draw(const Type &type, Runtime &runtime, const std::shared_ptr<const Snapshot> &snapshot,
                  const Level *level, const string &focus, Settings &settings, const Toast *notice = nullptr,
                  const PadFrame &pad = {});
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace office
