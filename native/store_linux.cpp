#include "building.hpp"
#ifdef __EMSCRIPTEN__
#include "database_web.hpp"
#else
#include "database_unix.hpp"
#endif

#include <sqlite3.h>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace office {
namespace {

constexpr int maxFloors = 4096;
constexpr int maxChanges = 4096;
constexpr int maxKey = 2048;
constexpr int maxProp = 128;
constexpr double maxPosition = 10000;

void require(bool valid, const char *message) {
    if (!valid) throw std::runtime_error(message);
}

void check(sqlite3 *db, int code) {
    if (code != SQLITE_OK) throw std::runtime_error(db ? sqlite3_errmsg(db) : sqlite3_errstr(code));
}

void exec(sqlite3 *db, const char *sql) {
    check(db, sqlite3_exec(db, sql, nullptr, nullptr, nullptr));
}

class Transaction {
public:
    explicit Transaction(sqlite3 *db) : db(db) { exec(db, "BEGIN IMMEDIATE"); }
    ~Transaction() {
        if (!committed) sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
    }
    void commit() {
        exec(db, "COMMIT");
        committed = true;
    }

private:
    sqlite3 *db;
    bool committed = false;
};

bool validText(string_view text, size_t max, bool allowEmpty = false) {
    return (allowEmpty || !text.empty()) && text.size() <= max && text.find('\0') == string_view::npos;
}

class Statement {
public:
    Statement(sqlite3 *db, const char *sql) : db(db) {
        sqlite3_stmt *raw = nullptr;
        int code = sqlite3_prepare_v2(db, sql, -1, &raw, nullptr);
        statement.reset(raw);
        check(db, code);
    }

    void bind(int index, const string &value) {
        check(db, sqlite3_bind_text(statement.get(), index, value.data(), int(value.size()), SQLITE_TRANSIENT));
    }
    void bind(int index, double value) {
        check(db, sqlite3_bind_double(statement.get(), index, value));
    }
    void bind(int index, int value) {
        check(db, sqlite3_bind_int(statement.get(), index, value));
    }
    void bind(int index, int64_t value) {
        check(db, sqlite3_bind_int64(statement.get(), index, value));
    }
    int64_t timestamp(int column) const {
        require(sqlite3_column_type(statement.get(), column) == SQLITE_INTEGER, "Invalid safety timestamp");
        return sqlite3_column_int64(statement.get(), column);
    }
    bool row() {
        int code = sqlite3_step(statement.get());
        if (code == SQLITE_ROW) return true;
        if (code != SQLITE_DONE) check(db, code);
        return false;
    }
    void run() {
        require(!row(), "Unexpected row in furnishings write");
    }
    void reset() {
        check(db, sqlite3_reset(statement.get()));
    }
    bool null(int column) const {
        return sqlite3_column_type(statement.get(), column) == SQLITE_NULL;
    }
    int integer(int column, int min, int max) const {
        require(sqlite3_column_type(statement.get(), column) == SQLITE_INTEGER, "Invalid stored integer type");
        auto value = sqlite3_column_int64(statement.get(), column);
        require(value >= min && value <= max, "Stored integer is out of range");
        return int(value);
    }
    bool flag(int column) const {
        return integer(column, 0, 1) != 0;
    }
    float number(int column, double min, double max) const {
        int type = sqlite3_column_type(statement.get(), column);
        require(type == SQLITE_FLOAT || type == SQLITE_INTEGER, "Invalid stored number type");
        double value = sqlite3_column_double(statement.get(), column);
        require(value >= min && value <= max, "Stored number is out of range");
        return float(value);
    }
    string text(int column, size_t max, bool allowEmpty = false) const {
        require(sqlite3_column_type(statement.get(), column) == SQLITE_TEXT, "Invalid stored text type");
        auto value = sqlite3_column_text(statement.get(), column);
        require(value != nullptr, "Cannot read stored text");
        string_view bytes(reinterpret_cast<const char *>(value), sqlite3_column_bytes(statement.get(), column));
        require(validText(bytes, max, allowEmpty), "Invalid stored text length or content");
        return string(bytes);
    }

private:
    sqlite3 *db;
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement{nullptr, sqlite3_finalize};
};

struct SettingNumber {
    float Settings::*field;
    float min, max;
};

constexpr SettingNumber settingNumbers[] = {
    {&Settings::sensitivity, 0.01f, 10},
    {&Settings::fov, 1, 179},
    {&Settings::volume, 0, 1},
    {&Settings::brightness, 0, 10},
    {&Settings::effectsVolume, 0, 1},
    {&Settings::ambienceVolume, 0, 1},
    {&Settings::radioVolume, 0, 1},
    {&Settings::alertVolume, 0, 1},
};

constexpr bool Settings::*settingFlags[] = {
    &Settings::bob, &Settings::effects, &Settings::lcd, &Settings::hints,
    &Settings::shadows, &Settings::invert, &Settings::fullscreen, &Settings::occlusion,
};

void validatePose(const Pose &pose) {
    for (double coordinate : {pose.pos.x, pose.pos.y, pose.pos.z}) {
        require(std::abs(coordinate) <= maxPosition, "Object position is out of range");
    }
    const auto &q = pose.rot;
    double lengthSquared = double(q.x) * q.x + double(q.y) * q.y
                         + double(q.z) * q.z + double(q.w) * q.w;
    require(std::abs(lengthSquared - 1) <= 0.02, "Object rotation is not a unit quaternion");
}

constexpr char schema[] = R"sql(
    CREATE TABLE IF NOT EXISTS settings (
        id INTEGER PRIMARY KEY CHECK (id = 1),
        sensitivity REAL NOT NULL, fov REAL NOT NULL, volume REAL NOT NULL, brightness REAL NOT NULL,
        bob INTEGER NOT NULL, effects INTEGER NOT NULL, lcd INTEGER NOT NULL, hints INTEGER NOT NULL,
        shadows INTEGER NOT NULL, invert INTEGER NOT NULL, fullscreen INTEGER NOT NULL,
        occlusion INTEGER NOT NULL, quality INTEGER NOT NULL, resolution INTEGER NOT NULL, frame_limit INTEGER NOT NULL,
        layout INTEGER NOT NULL DEFAULT 0
    ) STRICT;
    CREATE TABLE IF NOT EXISTS safety (
        building TEXT PRIMARY KEY NOT NULL, since INTEGER NOT NULL CHECK (since > 0)
    ) STRICT;
    CREATE TABLE IF NOT EXISTS desk (
        slot INTEGER PRIMARY KEY, feed INTEGER UNIQUE NOT NULL, x INTEGER NOT NULL,
        y INTEGER NOT NULL, extension INTEGER NOT NULL, height INTEGER NOT NULL
    ) STRICT;
    CREATE TABLE IF NOT EXISTS floors (
        key TEXT PRIMARY KEY NOT NULL, incidents INTEGER NOT NULL, lights INTEGER NOT NULL
    ) STRICT;
    CREATE TABLE IF NOT EXISTS changes (
        floor TEXT NOT NULL REFERENCES floors (key) ON DELETE CASCADE,
        ordinal INTEGER NOT NULL, key TEXT NOT NULL, prop TEXT NOT NULL, target TEXT NOT NULL,
        x REAL NOT NULL, y REAL NOT NULL, z REAL NOT NULL,
        qx REAL NOT NULL, qy REAL NOT NULL, qz REAL NOT NULL, qw REAL NOT NULL,
        removed INTEGER NOT NULL, switched INTEGER NOT NULL,
        PRIMARY KEY (floor, ordinal), UNIQUE (floor, key)
    ) STRICT, WITHOUT ROWID;
)sql";

void addGraphicsSettings(sqlite3 *db) {
    Statement column(db, "SELECT 1 FROM pragma_table_info('settings') WHERE name = 'quality'");
    if (column.row()) return;

    constexpr Settings defaults;
    const string sql =
        "ALTER TABLE settings ADD COLUMN quality INTEGER NOT NULL DEFAULT " + std::to_string(defaults.quality) +
        "; ALTER TABLE settings ADD COLUMN resolution INTEGER NOT NULL DEFAULT " + std::to_string(defaults.resolution) +
        "; ALTER TABLE settings ADD COLUMN frame_limit INTEGER NOT NULL DEFAULT " + std::to_string(defaults.frameLimit) +
        "; ALTER TABLE settings ADD COLUMN occlusion INTEGER NOT NULL DEFAULT " + std::to_string(defaults.occlusion);
    exec(db, sql.c_str());
}

void addLayoutSetting(sqlite3 *db) {
    Statement column(db, "SELECT 1 FROM pragma_table_info('settings') WHERE name = 'layout'");
    if (!column.row()) exec(db, "ALTER TABLE settings ADD COLUMN layout INTEGER NOT NULL DEFAULT 0");
}

void addAudioSettings(sqlite3 *db) {
    Statement column(db, "SELECT 1 FROM pragma_table_info('settings') WHERE name = 'effects_volume'");
    if (column.row()) return;
    exec(db, R"sql(
        ALTER TABLE settings ADD COLUMN effects_volume REAL NOT NULL DEFAULT 1;
        ALTER TABLE settings ADD COLUMN ambience_volume REAL NOT NULL DEFAULT 1;
        ALTER TABLE settings ADD COLUMN radio_volume REAL NOT NULL DEFAULT 1;
        ALTER TABLE settings ADD COLUMN alert_volume REAL NOT NULL DEFAULT 1;
    )sql");
}

void addLcdSettings(sqlite3 *db) {
    Statement column(db, "SELECT 1 FROM pragma_table_info('settings') WHERE name = 'aberration'");
    if (column.row()) return;
    constexpr Settings defaults;
    const string sql =
        "ALTER TABLE settings ADD COLUMN aberration INTEGER NOT NULL DEFAULT " + std::to_string(defaults.aberration.enabled) +
        "; ALTER TABLE settings ADD COLUMN vibration INTEGER NOT NULL DEFAULT " + std::to_string(defaults.vibration.enabled) +
        "; ALTER TABLE settings ADD COLUMN aberration_strength INTEGER NOT NULL DEFAULT " + std::to_string(defaults.aberration.strength) +
        "; ALTER TABLE settings ADD COLUMN vibration_strength INTEGER NOT NULL DEFAULT " + std::to_string(defaults.vibration.strength);
    exec(db, sql.c_str());
}

} // namespace

struct Store::Impl {
    std::unique_ptr<sqlite3, decltype(&sqlite3_close)> database{nullptr, sqlite3_close};
    mutable string error;
#ifdef __EMSCRIPTEN__
    bool persistent = false;
#endif

    explicit Impl(bool ephemeral) {
        try {
#ifdef __EMSCRIPTEN__
            persistent = !ephemeral;
            sqlite3 *raw = nullptr;
            int code = sqlite3_open(":memory:", &raw);
            database.reset(raw);
            check(raw, code);
            if (persistent) web::restore(raw, web::Furnishings);
#else
            string path = ephemeral ? ":memory:" : privateDatabase("furnishings.sqlite").string();
            int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_NOFOLLOW;
            if (ephemeral) flags |= SQLITE_OPEN_CREATE;
            sqlite3 *raw = nullptr;
            int code = sqlite3_open_v2(path.c_str(), &raw, flags, nullptr);
            database.reset(raw);
            check(raw, code);
#endif
            check(raw, sqlite3_busy_timeout(raw, 250));
            check(raw, sqlite3_db_config(raw, SQLITE_DBCONFIG_DEFENSIVE, 1, nullptr));
            check(raw, sqlite3_db_config(raw, SQLITE_DBCONFIG_TRUSTED_SCHEMA, 0, nullptr));
            sqlite3_limit(raw, SQLITE_LIMIT_LENGTH, 64 * 1024);
            exec(raw, "PRAGMA foreign_keys = ON; PRAGMA synchronous = FULL");
            Transaction transaction(raw);
            exec(raw, schema);
            addGraphicsSettings(raw);
            addLayoutSetting(raw);
            addLcdSettings(raw);
            addAudioSettings(raw);
            transaction.commit();
        } catch (const std::runtime_error &failure) {
#ifdef __EMSCRIPTEN__
            if (persistent) web::disable();
#endif
            error = string("Open furnishings: ") + failure.what();
            database.reset();
        }
    }

    template<class Operation>
    void run(const char *action, Operation operation) const {
        if (!database) return;
        error.clear();
        try {
            operation(database.get());
        } catch (const std::runtime_error &failure) {
            error = string(action) + ": " + failure.what();
        }
    }
};

Store::Store(bool ephemeral) : impl(std::make_unique<Impl>(ephemeral)) {}
Store::~Store() = default;

Settings Store::settings() const {
    Settings result;
    impl->run("Read settings", [&](sqlite3 *db) {
        Statement query(db, R"sql(
            SELECT sensitivity, fov, volume, brightness, effects_volume, ambience_volume, radio_volume, alert_volume,
                   bob, effects, lcd, hints, shadows, invert, fullscreen,
                   occlusion, quality, resolution, frame_limit, layout, aberration, vibration,
                   aberration_strength, vibration_strength
            FROM settings WHERE id = 1
        )sql");
        if (!query.row()) return;
        Settings loaded;
        int column = 0;
        for (const auto &number : settingNumbers) {
            loaded.*number.field = query.number(column++, number.min, number.max);
        }
        for (auto flag : settingFlags) loaded.*flag = query.flag(column++);
        loaded.quality = query.integer(column++, 0, 2);
        loaded.resolution = query.integer(column++, Settings::minResolution, Settings::maxResolution);
        loaded.frameLimit = query.integer(column++, 0, Settings::frameLimits.back());
        require(Settings::validFrameLimit(loaded.frameLimit), "Invalid stored frame limit");
        loaded.layout = Settings::Layout(query.integer(column++, int(Settings::Layout::Auto), int(Settings::Layout::Touch)));
        loaded.aberration.enabled = query.flag(column++);
        loaded.vibration.enabled = query.flag(column++);
        loaded.aberration.strength = query.integer(column++, 0, 100);
        loaded.vibration.strength = query.integer(column, 0, 100);
        result = loaded;
        Statement mounts(db,"SELECT slot,feed,x,y,extension,height FROM desk ORDER BY slot");
        Desk desk;
        int i=0;
        while (mounts.row()) {
            require(mounts.integer(0,0,Desk::count-1)==i,"Invalid desk position");
            desk.mounts[i++]={mounts.integer(1,0,Desk::count-1),mounts.integer(2,-2,2),
                              mounts.integer(3,-2,2),mounts.integer(4,0,Desk::travel)};
            desk.height=mounts.integer(5,0,Desk::rise);
        }
        require(!i || (i==Desk::count && desk.valid()),"Invalid desk layout");
        result.desk=desk;
    });
    return result;
}

void Store::saveSettings(const Settings &settings) {
    impl->run("Save settings", [&](sqlite3 *db) {
        require(settings.desk.valid(),"Invalid desk layout");
        Transaction transaction(db);
        require(settings.quality >= 0 && settings.quality <= 2, "Quality is out of range");
        require(settings.resolution >= Settings::minResolution && settings.resolution <= Settings::maxResolution,
                "Resolution is out of range");
        require(Settings::validFrameLimit(settings.frameLimit), "Invalid frame limit");
        const int layout = int(settings.layout);
        require(layout >= int(Settings::Layout::Auto) && layout <= int(Settings::Layout::Touch), "Invalid layout");
        for (auto effect : {settings.aberration, settings.vibration})
            require(effect.strength >= 0 && effect.strength <= 100, "LCD strength is out of range");
        Statement write(db, R"sql(
            REPLACE INTO settings
            (id, sensitivity, fov, volume, brightness, effects_volume, ambience_volume, radio_volume, alert_volume,
                 bob, effects, lcd, hints, shadows, invert, fullscreen,
                 occlusion, quality, resolution, frame_limit, layout, aberration, vibration,
                 aberration_strength, vibration_strength)
            VALUES (1, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
        )sql");
        int index = 1;
        for (const auto &number : settingNumbers) {
            float value = settings.*number.field;
            require(value >= number.min && value <= number.max, "Setting is out of range");
            write.bind(index++, double(value));
        }
        for (auto flag : settingFlags) write.bind(index++, int(settings.*flag));
        write.bind(index++, settings.quality);
        write.bind(index++, settings.resolution);
        write.bind(index++, settings.frameLimit);
        write.bind(index++, layout);
        write.bind(index++, int(settings.aberration.enabled));
        write.bind(index++, int(settings.vibration.enabled));
        write.bind(index++, settings.aberration.strength);
        write.bind(index, settings.vibration.strength);
        write.run();
        exec(db,"DELETE FROM desk");
        Statement mount(db,"INSERT INTO desk VALUES (?,?,?,?,?,?)");
        int slot=0;
        for (auto m:settings.desk.mounts) {
            mount.bind(1,slot++);
            mount.bind(2,m.feed);
            mount.bind(3,m.x);
            mount.bind(4,m.y);
            mount.bind(5,m.extension);
            mount.bind(6,settings.desk.height);
            mount.run();
            mount.reset();
        }
        transaction.commit();
#ifdef __EMSCRIPTEN__
        if (impl->persistent) web::publish(db, web::Furnishings);
#endif
    });
}

SavedFloor Store::read(const string &key) const {
    SavedFloor result;
    result.key = key;
    impl->run("Read floor", [&](sqlite3 *db) {
        require(validText(key, maxKey), "Invalid floor key");
        Statement query(db, R"sql(
            SELECT f.incidents, f.lights, c.ordinal, c.key, c.prop, c.target,
                   c.x, c.y, c.z, c.qx, c.qy, c.qz, c.qw, c.removed, c.switched
            FROM floors AS f LEFT JOIN changes AS c ON c.floor = f.key
            WHERE f.key = ? ORDER BY c.ordinal LIMIT ?
        )sql");
        query.bind(1, key);
        query.bind(2, maxChanges + 1);
        if (!query.row()) return;

        int incidents = query.integer(0, 0, std::numeric_limits<int>::max());
        bool lights = query.flag(1);
        vector<Change> changes;
        if (!query.null(2)) {
            do {
                int ordinal = query.integer(2, 0, maxChanges - 1);
                require(ordinal == int(changes.size()), "Invalid order or number of stored changes");
                Change change;
                change.key = query.text(3, maxKey);
                change.prop = query.text(4, maxProp, true);
                change.target = query.text(5, maxKey, true);
                change.pose = {
                    {query.number(6, -maxPosition, maxPosition),
                     query.number(7, -maxPosition, maxPosition),
                     query.number(8, -maxPosition, maxPosition)},
                    {query.number(9, -1.01, 1.01), query.number(10, -1.01, 1.01),
                     query.number(11, -1.01, 1.01), query.number(12, -1.01, 1.01)},
                };
                validatePose(change.pose);
                change.removed = query.flag(13);
                change.switched = query.flag(14);
                changes.push_back(std::move(change));
            } while (query.row());
        }
        result = {key, std::move(changes), incidents, lights};
    });
    return result;
}

void Store::save(const SavedFloor &floor) {
    saveAll({{floor.key,floor}});
}

void Store::saveAll(const std::unordered_map<string,SavedFloor> &floors) {
    if (floors.empty()) return;
    impl->run("Save floor", [&](sqlite3 *db) {
        Transaction transaction(db);
        const auto write = [&](const SavedFloor &floor) {
            require(validText(floor.key, maxKey), "Invalid floor key");
            require(floor.incidents >= 0, "Negative incident count");
            require(floor.changes.size() <= maxChanges, "Too many changes on one floor");
            for (const auto &change : floor.changes) {
                require(validText(change.key, maxKey), "Invalid object key");
                require(validText(change.prop, maxProp, true), "Invalid prop name");
                require(validText(change.target, maxKey, true), "Invalid shortcut target");
                validatePose(change.pose);
            }

            Statement metadata(db, R"sql(
                INSERT INTO floors (key, incidents, lights) SELECT ?1, ?2, ?3
                WHERE EXISTS (SELECT 1 FROM floors WHERE key = ?1)
                   OR NOT EXISTS (SELECT 1 FROM floors LIMIT 1 OFFSET ?4)
                ON CONFLICT (key) DO UPDATE SET incidents = excluded.incidents, lights = excluded.lights
            )sql");
            metadata.bind(1, floor.key);
            metadata.bind(2, floor.incidents);
            metadata.bind(3, int(floor.lights));
            metadata.bind(4, maxFloors - 1);
            metadata.run();
            require(sqlite3_changes(db) == 1, "Too many saved floors");

            Statement clear(db, "DELETE FROM changes WHERE floor = ?");
            clear.bind(1, floor.key);
            clear.run();

            Statement insert(db, R"sql(
                INSERT INTO changes (floor, ordinal, key, prop, target, x, y, z, qx, qy, qz, qw, removed, switched)
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )sql");
            insert.bind(1, floor.key);
            int ordinal = 0;
            for (const auto &change : floor.changes) {
                insert.bind(2, ordinal++);
                insert.bind(3, change.key);
                insert.bind(4, change.prop);
                insert.bind(5, change.target);
                insert.bind(6, double(change.pose.pos.x));
                insert.bind(7, double(change.pose.pos.y));
                insert.bind(8, double(change.pose.pos.z));
                insert.bind(9, double(change.pose.rot.x));
                insert.bind(10, double(change.pose.rot.y));
                insert.bind(11, double(change.pose.rot.z));
                insert.bind(12, double(change.pose.rot.w));
                insert.bind(13, int(change.removed));
                insert.bind(14, int(change.switched));
                insert.run();
                insert.reset();
            }
        };
        // One ride removes cargo from the departure floor and adds it to the landing.
        for (const auto &[key, floor] : floors) write(floor);
        transaction.commit();
#ifdef __EMSCRIPTEN__
        if (impl->persistent) web::publish(db, web::Furnishings);
#endif
    });
}

Safety Store::safety(const string &building, int64_t now, bool training) const {
    Safety record{building, training ? now - 127 * Safety::day : now};
    impl->run("Read safety board", [&](sqlite3 *db) {
        require(validText(building, maxKey), "Invalid building key");
        Statement query(db, "SELECT since FROM safety WHERE building = ?");
        query.bind(1, building);
        if (query.row()) {
            record.since = query.timestamp(0);
            return;
        }
        Statement insert(db, "INSERT INTO safety VALUES (?, ?)");
        insert.bind(1, building);
        insert.bind(2, record.since);
        insert.run();
#ifdef __EMSCRIPTEN__
        if (impl->persistent) web::publish(db, web::Furnishings);
#endif
    });
    return record;
}

void Store::saveSafety(const Safety &record) {
    impl->run("Save safety board", [&](sqlite3 *db) {
        require(validText(record.building, maxKey), "Invalid building key");
        Statement update(db, "INSERT OR REPLACE INTO safety VALUES (?, ?)");
        update.bind(1, record.building);
        update.bind(2, record.since);
        update.run();
#ifdef __EMSCRIPTEN__
        if (impl->persistent) web::publish(db, web::Furnishings);
#endif
    });
}

string Store::lastError() const { return impl->error; }

} // namespace office
