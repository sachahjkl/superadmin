#pragma once

#include "../forms.hpp"

namespace office::menus {

inline size_t nextCodepoint(string_view text, size_t at) {
    if (at >= text.size()) return text.size();
    do ++at; while (at < text.size() && (static_cast<unsigned char>(text[at]) & 0xc0) == 0x80);
    return at;
}

inline size_t previousCodepoint(string_view text, size_t at) {
    if (!at) return 0;
    do --at; while (at && (static_cast<unsigned char>(text[at]) & 0xc0) == 0x80);
    return at;
}

inline bool blank(string_view text) {
    return text.find_first_not_of(" \t\r\n") == string_view::npos;
}

inline bool absoluteDirectory(string_view text) {
    return text.starts_with('/') && text.find_first_of("\r\n") == string_view::npos &&
        text.find('\0') == string_view::npos;
}

struct Edit {
    string text;
    size_t cursor = 0, anchor = 0, top = 0;

    void set(string value) {
        text = std::move(value);
        cursor = anchor = text.size();
        top = 0;
    }

    void move(size_t position, bool extend) {
        cursor = position;
        if (!extend) anchor = cursor;
    }

    size_t first() const { return std::min(cursor, anchor); }
    size_t last() const { return std::max(cursor, anchor); }

    void insert(string_view input, bool multiline, size_t limit = 16000) {
        const size_t base = text.size() - (last() - first());
        string value;
        size_t at = 0;
        while (at < input.size()) {
            const unsigned char byte = input[at];
            const size_t start = at;
            const size_t bytes = forms::utf8Length(input, at);
            at += std::max<size_t>(1, bytes);
            if (!bytes) continue;
            if (byte == '\r' && at < input.size() && input[at] == '\n') ++at;
            if (byte == '\r' || byte == '\n' || byte == '\t') {
                if (base + value.size() >= limit) break;
                value += multiline ? (byte == '\r' ? '\n' : char(byte)) : ' ';
                continue;
            }
            if (byte < 32 || byte == 127) continue;
            if (base + value.size() + at - start > limit) break;
            value.append(input.substr(start, at - start));
        }
        const size_t start = first();
        text.replace(start, last() - start, value);
        move(start + value.size(), false);
    }

    void erase(bool backward) {
        if (cursor == anchor) {
            anchor = backward ? previousCodepoint(text, cursor) : nextCodepoint(text, cursor);
        }
        insert({}, true);
    }
};

struct Line { size_t begin, end; };

struct EquipmentGrid {
    static constexpr int columns = 4, capacity = columns * 2;
    static constexpr int toolColumns = 7, touchColumns = 5;
    static constexpr string_view descriptions[] = {
        "Use switches, doors and office equipment.",
        "Aim, then fire to interrupt the targeted execution.",
        "Pick up chairs. Choose Sit down to take a seat.",
        "Pick a session and fit a door to a wall.",
        "Prepare a note for the session you target.",
        "Drink to sprint or offer coffee to an employee.",
        "Leave an ACCEPTÉ or REFUSÉ stamp on a surface.",
        "Aim for a tighter spread. Sessions keep running.",
        "Push staff and props. Sessions keep running.",
        "Hold to fire a row of staples.",
        "Bounce bands around corners.",
        "Aim high for a longer glide.",
        "Hold to spray foam and push loose items."
    };
    int selected = 0;

    int first() const { return selected / capacity * capacity; }
    void move(int delta, int count) {
        selected = std::clamp(selected + delta, 0, count - 1);
    }
    void page(int delta, int count) {
        const int start = first() + delta * capacity;
        if (start >= 0 && start < count) selected = start;
    }
    string id(bool props) const {
        return (props ? "prop." : "tool.") + std::to_string(selected);
    }
};

struct PressGate {
    bool blocked = false;

    void cancel() { blocked = true; }

    bool accept(bool held) {
        if (!held) blocked = false;
        return !blocked;
    }
};

struct Touch {
    bool blocked = true, started = false, tapped = false, dragged = false;
    int finger = -1;
    float startX = 0, startY = 0, x = 0, y = 0, scroll = 0;
    string control;

    void cancel() { *this = {}; }

    void update(int count, int id, float nextX, float nextY) {
        started = tapped = false;
        if (count > 1 || (count == 1 && finger >= 0 && finger != id)) cancel();
        if (blocked) {
            if (count == 0) blocked = false;
            return;
        }
        if (count == 0) {
            tapped = finger >= 0 && !dragged;
            finger = -1;
            return;
        }
        if (finger < 0) {
            finger = id;
            startX = x = nextX;
            startY = y = nextY;
            started = true;
            dragged = false;
            scroll = 0;
            control.clear();
            return;
        }
        const float dx = nextX - startX, dy = nextY - startY;
        constexpr float slop = 15;
        if (!dragged && dx * dx + dy * dy > slop * slop) {
            dragged = true;
            y = startY;
        }
        if (dragged) scroll += y - nextY;
        x = nextX;
        y = nextY;
    }

    bool target(const string &key) {
        if (started) control = key;
        return tapped && !key.empty() && control == key;
    }

    int steps(float stride) {
        const int rows = int(scroll / stride);
        scroll -= rows * stride;
        return rows;
    }
};

inline vector<Line> lines(string_view input, int columns, bool wordWrap = true) {
    vector<Line> result;
    size_t start = 0, at = 0, space = string_view::npos;
    int cells = 0;
    columns = std::max(4, columns);
    while (at < input.size()) {
        const char ch = input[at];
        const size_t after = nextCodepoint(input, at);
        if (ch == '\n') {
            result.push_back({start, at});
            start = at = after;
            space = string_view::npos;
            cells = 0;
            continue;
        }
        if (cells >= columns) {
            const size_t split = wordWrap && space != string_view::npos ? space : at;
            result.push_back({start, split});
            start = at = split;
            space = string_view::npos;
            cells = 0;
            continue;
        }
        cells += ch == '\t' ? 4 : 1;
        if (ch == ' ' && at != start) space = after;
        at = after;
    }
    result.push_back({start, at});
    return result;
}

inline size_t rowAt(const vector<Line> &rows, size_t position) {
    const auto after = std::upper_bound(rows.begin(), rows.end(), position,
        [](size_t offset, const Line &row) { return offset < row.begin; });
    return after == rows.begin() ? 0 : size_t(after - rows.begin() - 1);
}

inline string asciiFold(string_view text) {
    string key(text);
    for (char &ch : key) if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
    return key;
}

inline vector<string> terms(string_view query) {
    vector<string> result;
    size_t at = 0;
    while ((at = query.find_first_not_of(" \t\r\n", at)) != string_view::npos) {
        const size_t after = query.find_first_of(" \t\r\n", at);
        result.push_back(asciiFold(query.substr(at, after == string_view::npos ? after : after - at)));
        if (after == string_view::npos) break;
        at = after;
    }
    return result;
}

inline bool matches(string_view text, const vector<string> &query) {
    return std::ranges::all_of(query, [text](const string &word) {
        return text.find(word) != string_view::npos;
    });
}

enum class Filter { All, Attention, Running, Standby, History, Count };

struct Binding {
    string id, server;
    int64_t epoch = 0, run = 0;
    string directory{};

    static Binding capture(const Snapshot &snapshot, const Person &person) {
        return {person.id, snapshot.serverKey, snapshot.epoch, person.run, person.directory};
    }

    bool connection(const Snapshot &snapshot) const {
        return snapshot.online && snapshot.epoch == epoch && snapshot.serverKey == server;
    }

    std::optional<string> takeNote(const Snapshot &snapshot, Edit &draft) const {
        auto note = std::move(draft.text);
        draft = {};
        if (!connection(snapshot) || blank(note)) return std::nullopt;
        return note;
    }

    const Person *validate(const Snapshot &snapshot) const {
        if (!connection(snapshot)) return nullptr;
        const auto *person = snapshot.find(id);
        return person && person->run == run && person->directory == directory ? person : nullptr;
    }
};

using forms::Json;

} // namespace office::menus
