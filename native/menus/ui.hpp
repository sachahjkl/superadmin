#pragma once

#include "../text.hpp"
#include "core.hpp"
#include "gamepad.hpp"
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
#include "../device.hpp"
#elif defined(__APPLE__)
#include "dictation.hpp"
#else
#include "../../desktop/dictation_linux.hpp"
#endif
#include <cstdio>

namespace office::menus {

constexpr Color paper = rgb(0xf6f3eb);
constexpr Color muted = rgb(0xd0cec7);
constexpr Color quiet = rgb(0xb9b8b4);
constexpr Color amber = rgb(0xffcd80);
constexpr Color danger = rgb(0xffa995);
constexpr Color shell = rgb(0x424242);
constexpr Color deep = rgb(0x202124);
constexpr Color well = rgb(0x2c2d30);
constexpr Color tile = rgb(0x515151);
constexpr Color highlight = rgb(0x626262);
constexpr Color focusFill = rgb(0x595959);

using Rect = Rectangle;
inline bool contains(Rect rect, Vector2 p) { return CheckCollisionPointRec(p, rect); }
inline Rect inset(Rect rect, float padding) {
    return {rect.x + padding, rect.y + padding, rect.width - 2 * padding, rect.height - 2 * padding};
}

// Snap endpoints together so adjacent controls share a boundary at fractional scales.
inline Rect pixels(Rect r) {
    const float left = std::round(r.x), top = std::round(r.y);
    return {left, top, std::round(r.x + r.width) - left, std::round(r.y + r.height) - top};
}

struct Focus {
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    Dictation dictation;
#endif
    string id;
    vector<string> previous, current;
    bool advance = false;

    void reset() {
        id.clear();
        previous.clear();
        current.clear();
    }

    void start(bool tab, bool reverse) {
        current.clear();
        advance = tab;
        if (!tab || previous.empty()) return;
        const auto found = std::ranges::find(previous, id);
        if (found == previous.end()) id = reverse ? previous.back() : previous.front();
        else {
            const size_t n = previous.size();
            const size_t at = size_t(found - previous.begin());
            id = previous[(at + (reverse ? n - 1 : 1)) % n];
        }
    }

    bool activate(const string &key, bool pointed, bool enter) {
        if (pointed) id = key;
        return pointed || (enter && !key.empty() && id == key);
    }

    void end() { previous.swap(current); }
};

struct UI {
    struct DraftTarget {
        Runtime &runtime;
        const Binding &binding;
        bool targeted;
    };
    static constexpr float width = 1200, height = 660;
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    static constexpr bool deviceInput = true;
#else
    static constexpr bool deviceInput = false;
#endif
    const Type &type;
    Focus &focus;
    Touch &touch;
    MenuPad &pad;
    const bool touchLayout;
    float scale, x, y;
    Vector2 mouse;
    bool click, shift, ctrl, alt;
    bool armed, enter, pointerDown, editorOpened = false;
    bool dictating = false;
    std::optional<Rect> clip;

    UI(const Type &type, Focus &focus, Touch &touch, PressGate &pressGate, bool touchLayout, MenuPad &pad)
        : type(type), focus(focus), touch(touch), pad(pad), touchLayout(touchLayout),
          scale(std::max(0.1f, std::min(GetScreenWidth() / 1280.f, GetScreenHeight() / 720.f))),
          x((GetScreenWidth() - width * scale) / 2), y((GetScreenHeight() - height * scale) / 2),
          mouse{(GetMouseX() - x) / scale, (GetMouseY() - y) / scale},
          click(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)),
          shift(IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)),
          ctrl(IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)),
          alt(IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) {
        const bool held = !deviceInput && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        armed = pressGate.accept(held || IsKeyDown(KEY_ENTER));
        enter = armed && IsKeyPressed(KEY_ENTER);
        pointerDown = armed && held;
        click = armed && click;
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
        if (device::cancelled() || !armed) touch.cancel();
        const auto points = device::touches();
        const Vector2 p = points.size() == 1 ? points.front().position : Vector2{};
        touch.update(int(points.size()), points.size() == 1 ? points.front().id : -1,
                     (p.x - x) / scale, (p.y - y) / scale);
        if (touch.finger >= 0 || touch.tapped) mouse = {touch.x, touch.y};
#if defined(__ANDROID__)
        else mouse = {-1, -1};
#endif
        click = armed && touch.tapped;
#endif
        if (click || pointerDown || touch.finger >= 0 || enter || shift || ctrl || alt || IsKeyPressed(KEY_TAB) ||
            IsKeyDown(KEY_UP) || IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_RIGHT) ||
            GetMouseWheelMove() != 0) pad.usePointerOrKeyboard();
    }

    float legible(float size) const { return std::max(touchLayout ? 25.f : 15.f, size); }

    static void copy(const string &text) {
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
        device::copy(text);
#else
        SetClipboardText(text.c_str());
#endif
    }

    Rect screen(Rect r) const { return {x + r.x * scale, y + r.y * scale, r.width * scale, r.height * scale}; }
    void fill(Rect r, Color color) const { DrawRectangleRec(pixels(screen(r)), color); }
    static void scissor(Rect p) {
        BeginScissorMode(int(p.x), int(p.y), int(std::max(0.f, p.width)), int(std::max(0.f, p.height)));
    }
    void cut(Rect r) {
        clip = r;
        scissor(pixels(screen(r)));
    }
    void uncut() {
        EndScissorMode();
        clip.reset();
    }
    float measure(Font font, const string &text, float size) const {
        size = legible(size);
        return office::width(font, text, size * scale) / scale;
    }
    void text(Font font, const string &value, float left, float top, float size, Color color) const {
        size = legible(size);
        office::write(font, value, x + left * scale, y + top * scale, size * scale, color);
    }
    void label(const string &value, float left, float top, Color color = quiet, float size = 14) const {
        text(type.mono, value, left, top, size, color);
    }
    string fit(Font font, string_view value, float size, float available) const {
        if (value.empty() || available < 12) return {};
        const size_t maxBytes = size_t(std::max(12.f, available * 20 / size));
        const auto newline = value.substr(0, maxBytes).find_first_of("\r\n");
        if (newline != string_view::npos) value = value.substr(0, newline);
        auto bytes = std::min(maxBytes, value.size());
        while (bytes < value.size() && (static_cast<unsigned char>(value[bytes]) & 0xc0) == 0x80) --bytes;
        string shown(value.substr(0, bytes));
        if (bytes == value.size() && measure(font, shown, size) <= available) return shown;
        const float allowed = available - measure(font, "…", size);
        if (allowed < 0) return {};
        size_t first = 0, last = bytes;
        while (first < last) {
            size_t middle = (first + last + 1) / 2;
            if (middle < bytes && (static_cast<unsigned char>(shown[middle]) & 0xc0) == 0x80)
                middle = nextCodepoint(shown, middle);
            if (measure(font, shown.substr(0, middle), size) <= allowed) first = middle;
            else last = previousCodepoint(shown, middle);
        }
        shown.resize(first);
        return shown + "…";
    }
    void one(Font font, string_view value, Rect r, float size, Color color = paper) const {
        size = legible(size);
        text(font, fit(font, value, size, r.width), r.x, r.y + (r.height - size) / 2, size, color);
    }
    void path(string_view value, Rect r, float size, Color tint) const {
        // Keep the project name visible even when two worktrees share a long prefix.
        const int cells = columns(r.width, size);
        size_t start = value.size();
        for (int i = 0; i < cells && start; ++i) start = previousCodepoint(value, start);
        if (!start) one(type.mono, value, r, size, tint);
        else {
            start = nextCodepoint(value, start);
            one(type.mono, "…" + string(value.substr(start)), r, size, tint);
        }
    }
    // Work in screen pixels from here. Each rim consumes exactly one pixel per side.
    static void rim(Rect p, Color upper, Color lower) {
        DrawRectangleRec({p.x, p.y, p.width - 1, 1}, upper);
        DrawRectangleRec({p.x, p.y + 1, 1, p.height - 2}, upper);
        DrawRectangleRec({p.x + p.width - 1, p.y, 1, p.height - 1}, lower);
        DrawRectangleRec({p.x, p.y + p.height - 1, p.width, 1}, lower);
    }
    static void surface(Rect p, Color face, bool recessed, bool focused = false, bool enabled = true) {
        if (p.width <= 0 || p.height <= 0) return;
        if (std::min(p.width, p.height) < 3) {
            DrawRectangleRec(p, face);
            return;
        }
        const Color light = !enabled ? rgb(0x696969) : focused ? rgb(0xe0e0e0) : rgb(0xa0a0a0);
        const Color shade = enabled ? rgb(0x131313) : rgb(0x282828);
        const bool doubleRim = std::min(p.width, p.height) >= 8;
        if (doubleRim) {
            if (recessed) rim(p, rgb(0x292929), focused ? light : rgb(0x797979));
            else rim(p, rgb(0x202020), shade);
            p = inset(p, 1);
        }
        if (recessed) rim(p, shade, !doubleRim ? light : focused ? rgb(0x999999) : rgb(0x414141));
        else rim(p, light, enabled ? rgb(0x343434) : rgb(0x303030));
        p = inset(p, 1);
        if (recessed || !enabled) DrawRectangleRec(p, face);
        else DrawRectangleGradientV(int(p.x), int(p.y), int(p.width), int(p.height),
                                    ColorBrightness(face, .045f), ColorBrightness(face, -.09f));
    }
    void bevel(Rect r, Color face, bool insetEdge = false) const {
        surface(pixels(screen(r)), face, insetEdge);
    }
    void panel(Rect r) const { bevel(r, well, true); }
    void badge(Rect r, const string &value, Color tint = paper, float size = 16) const {
        bevel(r, deep, true);
        center(type.bold, value, inset(r, 3), size, tint);
    }
    void lamp(Rect r, Color color) const {
        const auto bounds = pixels(screen(r));
        const int x = int(bounds.x + bounds.width * .5f), y = int(bounds.y + bounds.height * .5f);
        const float radius = std::max(3.f, std::round((touchLayout ? 6 : 5) * scale));
        DrawCircle(x, y, radius + 1, deep);
        DrawCircle(x, y, radius, color);
        DrawCircle(x - int(radius * .3f), y - int(radius * .3f), radius * .35f, rgb(0xffffff, 160));
    }
    void groove(float left, float top, float width) const {
        const Rect p = pixels(screen({left, top, width, 0}));
        DrawRectangleRec({p.x, p.y, p.width, 1}, rgb(0x202020));
        DrawRectangleRec({p.x, p.y + 1, p.width, 1}, rgb(0x696969));
    }
    void window(Rect r, float barHeight, Icon icon) const {
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), rgb(0x101115, 145));
        fill({r.x + 5, r.y + 7, r.width, r.height}, rgb(0x0e0e10, 178));
        const Rect frame = pixels(screen(r));
        rim(frame, rgb(0x181818), rgb(0x0c0c0c));
        rim(inset(frame, 1), rgb(0xb1b1b1), rgb(0x252525));
        DrawRectangleRec(inset(frame, 2), shell);
        const Rect bar{r.x + 5, r.y + 5, r.width - 10, barHeight};
        const Rect title = pixels(screen(bar));
        DrawRectangleRec({title.x, title.y, title.width, 1}, rgb(0x757575));
        DrawRectangleRec({title.x, title.y + 1, 1, title.height - 2}, rgb(0x757575));
        DrawRectangleRec({title.x + title.width - 1, title.y, 1, title.height - 1}, rgb(0x141414));
        DrawRectangleGradientV(int(title.x) + 1, int(title.y) + 1, int(title.width) - 2, int(title.height) - 2,
                               rgb(0x3b3c3e), rgb(0x232426));
        groove(bar.x, bar.y + bar.height - 1 / scale, bar.width);
        // Keep the grip clear of the footer even on short screens.
        const int right = int(frame.x + frame.width) - 4, bottom = int(frame.y + frame.height) - 4;
        for (int length = 3; length <= std::min(18.f, 14 * scale); length += 4) {
            DrawLine(right - length, bottom, right, bottom - length, rgb(0x202020));
            DrawLine(right - length + 1, bottom, right, bottom - length + 1, rgb(0x888888));
        }
        const float side = std::min(52.f, barHeight - 12);
        type.icons.draw(icon, screen({bar.x + 9, bar.y, side, barHeight}));
    }
    void center(Font font, const string &value, Rect r, float size, Color tint) const {
        const string shown = fit(font, value, size, r.width);
        text(font, shown, r.x + (r.width - measure(font, shown, size)) / 2,
             r.y + (r.height - legible(size)) / 2, size, tint);
    }
    bool over(Rect r) const { return (!clip || contains(*clip, mouse)) && contains(r, mouse); }

    bool padTarget(Rect r, string_view id, string_view identity = {}, PadControl kind = PadControl::Button,
                   bool selectable = true) {
        if (clip && (r.x < clip->x || r.x + r.width > clip->x + clip->width ||
                     r.y < clip->y || r.y + r.height > clip->y + clip->height)) return false;
        return pad.control(r, id, identity, kind, selectable);
    }

    void finishPad() {
        if (const auto *bounds = pad.finish()) {
            const Rect outline = inset(pixels(screen(*bounds)), 2);
            const int thickness = std::max(2, int(std::round(2 * scale)));
            if (std::min(outline.width, outline.height) > 2 * (thickness + 1)) {
                for (int i = 0; i < thickness; ++i) rim(inset(outline, i), paper, paper);
                rim(inset(outline, thickness), deep, deep);
            }
        }
    }

    bool target(Rect r, const string &id, bool enabled = true, bool activate = true, const string &pointerID = {},
                std::optional<string_view> padID = {}, string_view padIdentity = {}) {
        if (!enabled) return false;
        if (!id.empty() && (!clip || (r.y >= clip->y && r.y + r.height <= clip->y + clip->height)))
            focus.current.push_back(id);
        bool pointed = click && over(r);
        if constexpr (deviceInput) {
            if (over(r) && (touch.started || pointed)) {
                pointed = touch.target(pointerID.empty() ? id : pointerID) && pointed;
                if (pointed) click = false;
            }
        }
        const bool keyboardOrPointer = focus.activate(id, pointed, activate && enter);
        const bool controller = (activate || padID) && padTarget(r, padID.value_or(id), padIdentity);
        return keyboardOrPointer || controller;
    }
    bool held(Rect r, const string &id) const {
        return over(r) && (deviceInput ? touch.finger >= 0 && !touch.dragged && touch.control == id :
                           pointerDown && focus.id == id);
    }
    bool button(Rect r, const string &name, const string &id = {}, bool enabled = true, bool primary = false,
                 bool selected = false, Icon icon = Icon::Count, std::optional<size_t> count = {},
                 string_view padIdentity = {}) {
        const string &key = id.empty() ? name : id;
        const bool action = target(r, id, enabled, true, key, key, padIdentity);
        const bool focused = enabled && !id.empty() && focus.id == id;
        const bool down = enabled && (action || held(r, deviceInput ? key : id));
        const bool hovered = enabled && over(r);
        const Color face = !enabled ? rgb(0x3c3c3c) : down ? deep : selected ? (hovered ? shell : well) :
            hovered ? highlight : focused ? focusFill : primary ? rgb(0x5c5c5c) : tile;
        surface(pixels(screen(r)), face, down || selected, focused, enabled);
        const float offset = down ? 1.f / scale : 0;
        const float pad = (r.width < 100 || touchLayout) ? 7 : 10;
        Rect label{r.x + pad + offset, r.y + offset, r.width - 2 * pad, r.height};
        if (icon != Icon::Count) {
            const float size = std::min(r.height - 6, touchLayout ? 44.f : 34.f);
            type.icons.draw(icon, screen({label.x, label.y, size, r.height}), enabled ? WHITE : rgb(0xaaaaaa));
            label.x += size + 5;
            label.width -= size + 5;
        }
        if (count) {
            const string number = std::to_string(*count);
            const float size = std::max(27.f, measure(type.bold, number, 15) + 12);
            const float height = legible(15) + 9;
            if (size + 5 + measure(type.bold, name, 17) <= label.width) {
                badge({label.x + label.width - size, label.y + (label.height - height) * .5f, size, height},
                      number, selected ? amber : muted, 15);
                label.width -= size + 5;
            }
        }
        one(type.bold, name, label, 17, !enabled ? rgb(0xa6a6a6) : selected ? amber : paper);
        return action;
    }
    void scrollbar(Rect r, size_t top, size_t visible, size_t total) const {
        if (total <= visible || !visible) return;
        const Rect p = pixels(screen(r));
        const float width = std::max(3.f, std::round(10 * scale) - 2);
        const Rect track{p.x + p.width - width - 2, p.y + 2, width, p.height - 4};
        if (track.height < 3) return;
        const float bar = std::min(track.height, std::max(std::round(14 * scale),
            std::round(track.height * float(visible) / float(total))));
        const float offset = std::round((track.height - bar) * float(std::min(top, total - visible)) / float(total - visible));
        DrawRectangleRec(track, deep);
        surface({track.x, track.y + offset, width, bar}, rgb(0x808080), false);
    }
    void scroll(Rect r, size_t &top, size_t visible, size_t total, const string &id = {}, bool keys = true,
                 float step = 0, string_view padID = {}, bool padFocus = true) {
        const size_t limit = total > visible ? total - visible : 0;
        const int wheel = over(r) ? int(std::round(GetMouseWheelMove() * 3)) : 0;
        if (!id.empty()) {
            if constexpr (deviceInput) focus.current.push_back(id);
            else target(r, id, true, false);
            if (focus.id == id) {
                const Rect body = inset(pixels(screen(r)), 2);
                if (body.width > 0 && body.height > 0) DrawRectangleRec(body, rgb(0x363739));
            }
        }
        const Rect strip{r.x + r.width - 10, r.y, 10, r.height};
        if (!deviceInput && limit && click && over(strip)) {
            const float fraction = std::clamp((mouse.y - r.y) / r.height, 0.f, 1.f);
            top = size_t(std::round(fraction * limit));
        }
        int delta = -wheel;
        if (deviceInput && limit && touch.finger >= 0 && touch.dragged && contains(r, {touch.startX, touch.startY}))
            delta = touch.steps(step > 0 ? step : r.height / std::max<size_t>(1, visible));
        if (keys && !id.empty() && focus.id == id) {
            if (pressed(KEY_DOWN)) ++delta;
            if (pressed(KEY_UP)) --delta;
            if (pressed(KEY_PAGE_DOWN)) delta += int(std::max<size_t>(1, visible - 1));
            if (pressed(KEY_PAGE_UP)) delta -= int(std::max<size_t>(1, visible - 1));
            if (IsKeyPressed(KEY_HOME)) top = 0;
            if (IsKeyPressed(KEY_END)) top = limit;
        }
        if (limit) {
            const auto view = padID.empty() ? string_view(id) : padID;
            padTarget(r, view, {}, padFocus ? PadControl::Scroll : PadControl::List, false);
            delta += pad.scroll(view, int(std::max<size_t>(1, visible - 1)));
        }
        top = size_t(std::clamp<int64_t>(int64_t(top) + delta, 0, int64_t(limit)));
    }

    static bool pressed(int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); }

    int columns(float available, float size) const {
        return std::max(4, int(available / std::max(1.f, measure(type.mono, "M", size))));
    }

    void block(string_view content, Rect r, float size, Color color, size_t maxLines) const {
        size = legible(size);
        const size_t cap = std::min(content.size(), size_t(columns(r.width, size)) * (maxLines + 1) * 4);
        const auto shown = content.substr(0, cap);
        const auto rows = lines(shown, columns(r.width - 5, size));
        for (size_t i = 0; i < std::min(rows.size(), maxLines); ++i) {
            const auto part = shown.substr(rows[i].begin, rows[i].end - rows[i].begin);
            string value(part);
            if (i + 1 == maxLines && (i + 1 < rows.size() || cap < content.size())) value += "…";
            one(type.mono, value, {r.x, r.y + i * (size + 5), r.width, size + 5}, size, color);
        }
    }

    bool input(Rect r, Edit &edit, const string &id, const string &placeholder,
               bool multiline = false, size_t limit = 16000, bool enabled = true,
               std::optional<DraftTarget> draft = {});
};

inline size_t codepoints(string_view text, size_t start, size_t end) {
    size_t cells = 0;
    for (size_t at = start; at < end; at = nextCodepoint(text, at)) ++cells;
    return cells;
}

inline size_t cellOffset(string_view text, Line line, size_t cells) {
    size_t at = line.begin;
    while (at < line.end && cells--) at = nextCodepoint(text, at);
    return at;
}

inline bool UI::input(Rect r, Edit &edit, const string &id, const string &placeholder,
                      bool multiline, size_t limit, bool enabled, [[maybe_unused]] std::optional<DraftTarget> draft) {
    const float size = legible(16), rowHeight = size + 5;
    bool changed = false;
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    if (draft) {
        auto &voice = focus.dictation;
        voice.visible = true;
        auto live = draft->runtime.view();
        const bool available = enabled && live && !draft->runtime.closing() &&
            Dictation::valid(draft->binding, draft->targeted, *live);
        if (voice.active && (!available || !voice.matches(id, edit, limit, draft->binding, draft->targeted)))
            voice.cancel();
        const float h = touchLayout ? 54 : 38;
        Rect control{r.x + r.width - 116, r.y + (r.height - h) / 2, 116, h};
        r.width -= 122;
        if (!voice.active) {
            if (button(control, "Dictate", "voice.start", available && edit.text.size() < limit)) {
                voice.start(id, edit, limit, draft->binding, draft->targeted);
                dictating = true;
            }
        } else {
            dictating = true;
            auto &job = *voice.active;
            const auto phase = job.phase.load();
            if (button(control, phase == Recording::Finished && job.error ? "Dismiss" : "Cancel", "voice.cancel")) {
                voice.cancel();
            } else if (phase == Recording::Finished) {
                changed = voice.append(edit);
                if (!changed) {
                    block(job.error, r, 15, amber, 2);
                    return false;
                }
            } else {
                control.x -= 164;
                control.width = 158;
                r.width -= 164;
                const bool listening = phase == Recording::Listening && !job.stop;
                if (button(control, listening ? "Stop" : phase == Recording::Starting ? "Starting…" : "Transcribing…",
                           "voice.stop", listening, true)) job.stop = true;
            }
        }
    }
#endif
    const bool pointed = target(r, id, enabled, false);
    const bool selected = enabled && padTarget(r, id);
    if (selected) focus.id = id;
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    editorOpened = false;
    if (enabled) {
        if (auto result = device::takeEdit(id)) {
            Edit updated;
            updated.insert(*result, multiline, limit);
            changed = updated.text != edit.text;
            if (changed) edit = std::move(updated);
        }
        if (pointed || selected || (focus.id == id && enter)) {
            device::DraftCheck current;
            if (draft) {
                // Only the runtime outlives the editor. Freeze the execution at the opening gesture.
                current = [&runtime = draft->runtime, owner = draft->binding, targeted = draft->targeted] {
                    auto state = runtime.view();
                    if (!state || runtime.closing()) return false;
                    if (!targeted) return owner.connection(*state);
                    auto person = owner.validate(*state);
                    return person && !person->archived;
                };
            }
            device::edit(id, edit.text, placeholder, multiline, limit, std::move(current));
            editorOpened = true;
            enter = false;
        }
    }
#endif
    const float cell = std::max(1.f, measure(type.mono, "M", size));
    const auto columnsVisible = size_t(columns(r.width - (multiline ? 26 : 22), size));
    const size_t visible = multiline ? size_t(std::max(1.f, std::floor((r.height - 12) / rowHeight))) : 1;
    auto rows = [&] { return multiline ? lines(edit.text, int(columnsVisible), false) : vector<Line>{{0, edit.text.size()}}; };
    auto layout = rows();
    const bool active = !deviceInput && enabled && focus.id == id;
    if (!deviceInput && pointed) {
        const auto column = size_t(std::max(0.f, std::round((mouse.x - r.x - 10) / cell)));
        const auto row = size_t(std::max(0.f, std::floor((mouse.y - r.y - 6) / rowHeight)));
        const size_t hit = multiline ? std::min(edit.top + row, layout.size() - 1) : 0;
        edit.move(cellOffset(edit.text, layout[hit], column + (multiline ? 0 : edit.top)), shift);
    }
    bool moved = pointed || selected || focus.advance;
    if (active) {
        if (ctrl && IsKeyPressed(KEY_A)) {
            edit.anchor = 0;
            edit.cursor = edit.text.size();
            moved = true;
        }
        if (ctrl && (IsKeyPressed(KEY_C) || IsKeyPressed(KEY_X)) && edit.first() != edit.last()) {
            copy(edit.text.substr(edit.first(), edit.last() - edit.first()));
            if (IsKeyPressed(KEY_X)) { edit.insert({}, multiline); changed = true; }
        }
        if (ctrl && IsKeyPressed(KEY_V)) {
            if (const char *paste = GetClipboardText()) { edit.insert(paste, multiline, limit); changed = true; }
        }
        if (pressed(KEY_BACKSPACE)) { edit.erase(true); changed = true; }
        if (pressed(KEY_DELETE)) { edit.erase(false); changed = true; }
        if (pressed(KEY_LEFT)) {
            const size_t previous = !shift && edit.first() != edit.last() ? edit.first() :
                previousCodepoint(edit.text, edit.cursor);
            edit.move(previous, shift);
            moved = true;
        }
        if (pressed(KEY_RIGHT)) {
            const size_t next = !shift && edit.first() != edit.last() ? edit.last() :
                nextCodepoint(edit.text, edit.cursor);
            edit.move(next, shift);
            moved = true;
        }
        if (pressed(KEY_HOME) || pressed(KEY_END) || (multiline && (pressed(KEY_UP) || pressed(KEY_DOWN)))) {
            if (changed) layout = rows();
            const size_t row = rowAt(layout, edit.cursor);
            size_t to = edit.cursor;
            if (pressed(KEY_HOME)) to = ctrl ? 0 : layout[row].begin;
            if (pressed(KEY_END)) to = ctrl ? edit.text.size() : layout[row].end;
            if (multiline && pressed(KEY_UP) && row)
                to = cellOffset(edit.text, layout[row - 1], codepoints(edit.text, layout[row].begin, edit.cursor));
            if (multiline && pressed(KEY_DOWN) && row + 1 < layout.size())
                to = cellOffset(edit.text, layout[row + 1], codepoints(edit.text, layout[row].begin, edit.cursor));
            edit.move(to, shift);
            moved = true;
        }
        if (multiline && !ctrl && armed && (enter || IsKeyPressedRepeat(KEY_ENTER))) {
            edit.insert("\n", true, limit);
            changed = true;
        }
        for (int ch = GetCharPressed(); ch > 0; ch = GetCharPressed()) {
            if (ch < 32 || ch == 127 || ctrl || alt) continue;
            int bytes = 0;
            const char *codepoint = CodepointToUTF8(ch, &bytes);
            edit.insert(string_view(codepoint, bytes), multiline, limit);
            changed = true;
        }
    }
    if (changed) {
        pad.cancelPress();
        layout = rows();
    }
    const size_t caretRow = rowAt(layout, edit.cursor);
    const size_t caretColumn = codepoints(edit.text, layout[caretRow].begin, edit.cursor);
    if (multiline) {
        const size_t maxTop = layout.size() > visible ? layout.size() - visible : 0;
        if (maxTop) {
            const string scrollID = "edit.scroll." + id;
            padTarget(r, scrollID, {}, PadControl::List, false);
            const int delta = pad.scroll(scrollID, int(std::max<size_t>(1, visible - 1)));
            edit.top = size_t(std::clamp<int64_t>(int64_t(edit.top) + delta, 0, int64_t(maxTop)));
        }
        if (over(r)) {
            const auto delta = int(std::round(-GetMouseWheelMove() * 2));
            edit.top = size_t(std::clamp<int64_t>(int64_t(edit.top) + delta, 0, int64_t(maxTop)));
        }
        if (changed || (active && moved)) {
            if (caretRow < edit.top) edit.top = caretRow;
            if (caretRow >= edit.top + visible) edit.top = caretRow - visible + 1;
        }
        edit.top = std::min(edit.top, maxTop);
    } else {
        if (caretColumn < edit.top) edit.top = caretColumn;
        if (caretColumn >= edit.top + columnsVisible) edit.top = caretColumn - columnsVisible + 1;
    }
    const Rect field = pixels(screen(r));
    const bool focused = enabled && focus.id == id;
    surface(field, !enabled ? well : focused ? rgb(0x303134) : over(r) ? rgb(0x27282a) : deep, true, focused, enabled);
    // A partially visible form field must also respect the sheet's scissor.
    const Rect body = inset(field, 2);
    scissor(clip ? GetCollisionRec(body, pixels(screen(*clip))) : body);
    const float top = multiline ? r.y + 6 : r.y + (r.height - size) / 2;
    if (edit.text.empty()) one(type.regular, placeholder, {r.x + 10, top, r.width - 20, size}, size, quiet);
    const size_t firstRow = multiline ? edit.top : 0;
    const size_t firstCell = multiline ? 0 : edit.top;
    for (size_t row = firstRow; row < layout.size() && row < firstRow + visible; ++row) {
        const auto span = layout[row];
        const size_t begin = cellOffset(edit.text, span, firstCell);
        const size_t end = cellOffset(edit.text, span, firstCell + columnsVisible);
        const float baseline = top + (row - firstRow) * rowHeight;
        if (active && edit.first() < end && edit.last() > begin) {
            const float a = codepoints(edit.text, begin, std::max(begin, edit.first())) * cell;
            const float b = codepoints(edit.text, begin, std::min(end, edit.last())) * cell;
            fill({r.x + 10 + a, baseline - 1, b - a, size + 4}, highlight);
        }
        string segment = edit.text.substr(begin, end - begin);
        std::ranges::replace(segment, '\t', ' ');
        one(type.mono, segment, {r.x + 10, baseline, r.width - 17, size}, size, enabled ? paper : quiet);
        if (active && caretRow == row && caretColumn >= firstCell && caretColumn - firstCell <= columnsVisible) {
            fill({r.x + 10 + (caretColumn - firstCell) * cell, baseline, 2, size + 1}, amber);
        }
    }
    if (multiline) scrollbar(r, edit.top, visible, layout.size());
    if (clip) scissor(pixels(screen(*clip)));
    else EndScissorMode();
    return changed;
}

} // namespace office::menus
