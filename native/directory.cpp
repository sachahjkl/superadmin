#include "directory.hpp"
#ifdef __EMSCRIPTEN__
#include "database_web.hpp"
#else
#include "database_unix.hpp"
#endif

#include <sqlite3.h>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>

namespace office {
#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE unsigned char *sa_web_seed(int key, int size) {
    if (key<0 || key>=int(std::size(web::initial)) || size<=0 || web::initial[key].load()) return nullptr;
    auto image = std::make_unique<web::Image>();
    image->size = size;
    auto data = image->data = static_cast<unsigned char *>(sqlite3_malloc(size));
    if (data) web::initial[key] = image.release();
    return data;
}

extern "C" EMSCRIPTEN_KEEPALIVE void sa_web_storage(int active) {
    web::enabled = active;
    if (!active) {
        for (auto &image : web::initial) delete image.exchange(nullptr);
    }
}

extern "C" EMSCRIPTEN_KEEPALIVE void sa_web_drain() {
    for (int key = 0; key < 2; ++key) {
        std::unique_ptr<web::Image> image(web::pending[key].exchange(nullptr));
        if (image && web::enabled) {
            EM_ASM({ Module['storageSave']($0, HEAPU8.slice($1, $1 + $2)); },
                   key, image->data, int(image->size));
        }
    }
}
#endif

namespace {

using Rooms = std::map<string, std::map<string, int>>;
using Pins = std::array<string, 9>;

void check(int result, int expected = SQLITE_OK) {
    if (result != expected) throw std::runtime_error("Office state database operation failed");
}

void exec(sqlite3 *db, const char *sql) {
    check(sqlite3_exec(db, sql, nullptr, nullptr, nullptr));
}

class Statement {
public:
    Statement(sqlite3 *db, const char *sql) {
        check(sqlite3_prepare_v2(db, sql, -1, &stmt_, nullptr));
    }
    ~Statement() { sqlite3_finalize(stmt_); }
    Statement(const Statement &) = delete;
    Statement &operator=(const Statement &) = delete;
    void bind(int index, const string &value) {
        check(sqlite3_bind_text64(stmt_, index, value.data(), value.size(), SQLITE_TRANSIENT, SQLITE_UTF8));
    }
    void bind(int index, int value) { check(sqlite3_bind_int(stmt_, index, value)); }
    bool row() {
        const auto result = sqlite3_step(stmt_);
        if (result == SQLITE_ROW) return true;
        check(result, SQLITE_DONE);
        return false;
    }
    void apply() {
        check(sqlite3_step(stmt_), SQLITE_DONE);
        check(sqlite3_reset(stmt_));
        check(sqlite3_clear_bindings(stmt_));
    }
    string text(int column) const {
        const auto value = sqlite3_column_text(stmt_, column);
        if (!value) return {};
        return {reinterpret_cast<const char *>(value), static_cast<size_t>(sqlite3_column_bytes(stmt_, column))};
    }
    int number(int column) const { return sqlite3_column_int(stmt_, column); }

private:
    sqlite3_stmt *stmt_ = nullptr;
};

void assign(Rooms &rooms, vector<RoomAddress> &roots, const vector<RoomAddress> &shared) {
    std::map<string, std::map<string, int>> overrides;
    std::map<string, std::set<int>> occupied;
    std::map<string, int> highest;
    vector<RoomAddress> displaced;
    for (const auto &room : shared) {
        occupied[room.project].insert(room.slot);
        overrides[room.project][room.id] = room.slot;
    }
    for (auto &[project, slots] : rooms) {
        auto &used = occupied[project];
        auto &reserved = overrides[project];
        int &last = highest.try_emplace(project, -1).first->second;
        for (auto it = slots.begin(); it != slots.end();) {
            const auto &[id, slot] = *it;
            last = std::max(last, slot);
            if (reserved.contains(id)) {
                it = slots.erase(it);
            } else if (!used.insert(slot).second) {
                displaced.push_back({project, id});
                it = slots.erase(it);
            } else {
                ++it;
            }
        }
    }
    for (const auto &[project, reserved] : overrides) {
        auto &slots = rooms[project];
        slots.insert(reserved.begin(), reserved.end());
        const auto &used = occupied[project];
        if (!used.empty()) {
            auto &last = highest.try_emplace(project, -1).first->second;
            last = std::max(last, *used.rbegin());
        }
    }
    const auto reserve = [&](RoomAddress &room) {
        auto &slots = rooms[room.project];
        const auto existing = slots.find(room.id);
        if (existing != slots.end()) {
            room.slot = existing->second;
            return;
        }
        auto &last = highest.try_emplace(room.project, -1).first->second;
        if (last == std::numeric_limits<int>::max()) return;
        room.slot = ++last;
        slots.emplace(room.id, room.slot);
    };
    for (auto &room : displaced) reserve(room);
    for (auto &room : roots) reserve(room);
}

} // namespace

struct Directory::Impl {
    sqlite3 *db = nullptr;
    bool failed = false;
    std::map<string, Rooms> roomCache;
    std::map<string, Pins> pinCache;

    explicit Impl(bool training) {
        if (training) return;
        try {
#ifdef __EMSCRIPTEN__
            check(sqlite3_open(":memory:", &db));
            web::restore(db, web::Directory);
#else
            const auto file = privateDatabase("office.sqlite");
            check(sqlite3_open_v2(file.c_str(), &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_NOFOLLOW, nullptr));
#endif
            check(sqlite3_busy_timeout(db, 1500));
            exec(db, "CREATE TABLE IF NOT EXISTS suites ("
                     "server TEXT NOT NULL, project TEXT NOT NULL, id TEXT NOT NULL, "
                     "slot INTEGER NOT NULL CHECK (slot >= 0), "
                     "PRIMARY KEY (server, project, id), UNIQUE (server, project, slot));"
                     "CREATE TABLE IF NOT EXISTS pins ("
                     "server TEXT NOT NULL, number INTEGER NOT NULL CHECK (number BETWEEN 0 AND 8), id TEXT NOT NULL, "
                     "PRIMARY KEY (server, number));");
        } catch (const std::exception &) {
#ifdef __EMSCRIPTEN__
            web::disable();
#endif
            if (db) sqlite3_close(db);
            db = nullptr;
            failed = true;
        }
    }

    ~Impl() { if (db) sqlite3_close(db); }

    Rooms readRooms(const string &server) {
        Rooms rooms;
        Statement query(db, "SELECT project, id, slot FROM suites WHERE server = ?");
        query.bind(1, server);
        while (query.row()) rooms[query.text(0)].emplace(query.text(1), query.number(2));
        return rooms;
    }

    void saveRooms(const string &server, const Rooms &before, const Rooms &after) {
        Statement remove(db, "DELETE FROM suites WHERE server = ? AND project = ? AND id = ?");
        Statement insert(db, "INSERT INTO suites (server, project, id, slot) VALUES (?, ?, ?, ?)");
        for (const auto &[project, slots] : before) {
            for (const auto &[id, slot] : slots) {
                if (after.at(project).at(id) == slot) continue;
                remove.bind(1, server);
                remove.bind(2, project);
                remove.bind(3, id);
                remove.apply();
            }
        }
        for (const auto &[project, slots] : after) {
            const auto oldProject = before.find(project);
            for (const auto &[id, slot] : slots) {
                if (oldProject != before.end()) {
                    const auto old = oldProject->second.find(id);
                    if (old != oldProject->second.end() && old->second == slot) continue;
                }
                insert.bind(1, server);
                insert.bind(2, project);
                insert.bind(3, id);
                insert.bind(4, slot);
                insert.apply();
            }
        }
    }

    Pins readPins(const string &server) {
        Pins result;
        Statement query(db, "SELECT number, id FROM pins WHERE server = ?");
        query.bind(1, server);
        while (query.row()) result.at(query.number(0)) = query.text(1);
        return result;
    }

    void savePins(const string &server, const Pins &pins) {
        Statement remove(db, "DELETE FROM pins WHERE server = ?");
        remove.bind(1, server);
        remove.apply();
        Statement insert(db, "INSERT INTO pins (server, number, id) VALUES (?, ?, ?)");
        for (size_t index = 0; index < pins.size(); ++index) {
            if (pins[index].empty()) continue;
            insert.bind(1, server);
            insert.bind(2, static_cast<int>(index));
            insert.bind(3, pins[index]);
            insert.apply();
        }
    }

    template <class Action> bool transaction(Action action) {
        if (!db) return false;
        try {
#ifdef __EMSCRIPTEN__
            auto before = sqlite3_total_changes64(db);
#endif
            exec(db, "BEGIN IMMEDIATE");
            action();
            exec(db, "COMMIT");
#ifdef __EMSCRIPTEN__
            if (sqlite3_total_changes64(db) != before) web::publish(db, web::Directory);
#endif
            failed = false;
            return true;
        } catch (const std::exception &) {
            sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
            failed = true;
            return false;
        }
    }
};

Directory::Directory(bool training) : impl(std::make_unique<Impl>(training)) {}
Directory::~Directory() = default;

void Directory::allocate(const string &server, vector<RoomAddress> &roots, const vector<RoomAddress> &shared) {
    auto &cache = impl->roomCache[server];
    Rooms rooms;
    const bool saved = impl->transaction([&] {
        const auto before = impl->readRooms(server);
        rooms = before;
        assign(rooms, roots, shared);
        impl->saveRooms(server, before, rooms);
    });
    if (saved) cache = std::move(rooms);
    else assign(cache, roots, shared);
}

Pins Directory::pins(const string &server) {
    auto &cache = impl->pinCache[server];
    if (!impl->db) return cache;
    try {
        cache = impl->readPins(server);
    } catch (const std::exception &) {
        impl->failed = true;
    }
    return cache;
}

Pins Directory::togglePin(const string &server, size_t index, const string &id) {
    const auto toggle = [&](Pins &pins) {
        const bool remove = pins.at(index) == id;
        for (auto &pin : pins) {
            if (pin == id) pin.clear();
        }
        if (!remove) pins.at(index) = id;
    };
    auto &cache = impl->pinCache[server];
    Pins updated;
    const bool saved = impl->transaction([&] {
        updated = impl->readPins(server);
        toggle(updated);
        impl->savePins(server, updated);
    });
    if (saved) cache = std::move(updated);
    else toggle(cache);
    return cache;
}

bool Directory::unavailable() const { return impl->failed; }

} // namespace office
