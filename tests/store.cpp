#include "building.hpp"
#include "directory.hpp"

#include <sqlite3.h>
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <sys/stat.h>

using namespace office;

namespace {
namespace fs = std::filesystem;

void setup(bool success, const char *description) {
    if (!success) throw std::runtime_error(description);
}

class TempState {
public:
    TempState() {
        const char *temp = std::getenv("TMPDIR");
        fs::path directory = temp && temp[0] == '/' ? temp : "/tmp/opencode";
        string pattern = (directory / "superadmin-store-XXXXXX").string();
        setup(mkdtemp(pattern.data()) != nullptr, "Create isolated test directory");
        root = pattern;
        setup(setenv("HOME", root.c_str(), 1) == 0, "Set isolated HOME");
        use("state");
    }
    ~TempState() {
        std::error_code error;
        fs::remove_all(root, error);
    }

    void use(const char *name) {
        fs::path state = root / name;
        setup(setenv("XDG_STATE_HOME", state.c_str(), 1) == 0, "Set isolated state directory");
        database = state / "superadmin/furnishings.sqlite";
    }

    fs::path root, database;
};

const SavedFloor furnished{
    "floor/server/O'Brien; --",
    {
        {"visitor chair", "", "", {{-2.25f, 0.75f, 3.125f}, {0.5f, -0.5f, 0.5f, -0.5f}}},
        {"glass panel", "", "", {}, true},
        {"lamp", "", "", {}, false, true},
        {"player/1", "plant", "", {{-12, 0, 6}, identity}},
        {"player/2", "door", "session_exact_target", {{-8, 1, 5}, identity}},
    },
    17, false
};

const SavedFloor another{"floor/second", {{"floor mat", "", "", {{1, 0, 2}, identity}}}, 3, true};
const Settings adjusted{1.25f, 82.0f, 0.25f, 1.5f, false, false, false, false, false, true, true, 1, 83, 0, false,
                        Settings::Layout::Touch, {false, 78}, {true, 43}, {}, 0, .35f, .72f, .91f};

void expectSettings(const Settings &actual, const Settings &expected) {
    assert(actual.desk==expected.desk);
    assert(actual.sensitivity == expected.sensitivity);
    assert(actual.fov == expected.fov);
    assert(actual.volume == expected.volume);
    assert(actual.effectsVolume == expected.effectsVolume);
    assert(actual.ambienceVolume == expected.ambienceVolume);
    assert(actual.radioVolume == expected.radioVolume);
    assert(actual.alertVolume == expected.alertVolume);
    assert(actual.brightness == expected.brightness);
    assert(actual.bob == expected.bob);
    assert(actual.effects == expected.effects);
    assert(actual.lcd == expected.lcd);
    assert(actual.hints == expected.hints);
    assert(actual.shadows == expected.shadows);
    assert(actual.invert == expected.invert);
    assert(actual.fullscreen == expected.fullscreen);
    assert(actual.quality == expected.quality);
    assert(actual.resolution == expected.resolution);
    assert(actual.frameLimit == expected.frameLimit);
    assert(actual.occlusion == expected.occlusion);
    assert(actual.layout == expected.layout);
    assert(actual.aberration == expected.aberration);
    assert(actual.vibration == expected.vibration);
}

void presets() {
    using Preset = Settings::Preset;
    constexpr Settings defaults;
#if defined(__ANDROID__)
    static_assert(defaults.preset() == Preset::Balanced && defaults.frameLimit == 60);
#else
    static_assert(defaults.preset() == Preset::High && defaults.frameLimit == 165);
#endif

    Settings settings = adjusted;
    assert(settings.preset() == Preset::Custom);
    const auto checkPreset = [&](Preset preset, int quality, int resolution, bool shadows, bool effects) {
        Settings expected = adjusted;
        expected.quality = quality;
        expected.resolution = resolution;
        expected.shadows = shadows;
        expected.occlusion = true;
        expected.effects = effects;
        settings.applyPreset(preset);
        expectSettings(settings, expected);
        assert(settings.preset() == preset);
    };
    checkPreset(Preset::Economy, 0, 50, false, false);
    checkPreset(Preset::Balanced, 1, 70, true, false);
    checkPreset(Preset::High, 2, 100, true, true);

    const auto high = settings;
    settings.quality = 1;
    assert(settings.preset() == Preset::Custom);
    settings = high;
    settings.resolution = 99;
    assert(settings.preset() == Preset::Custom);
    settings = high;
    settings.shadows = false;
    assert(settings.preset() == Preset::Custom);
    settings = high;
    settings.occlusion = false;
    assert(settings.preset() == Preset::Custom);
    settings = high;
    settings.effects = false;
    assert(settings.preset() == Preset::Custom);
    settings.effects = true;
    assert(settings.preset() == Preset::High);
}

void expectFloor(const SavedFloor &actual, const SavedFloor &expected) {
    assert(actual.key == expected.key);
    assert(actual.incidents == expected.incidents);
    assert(actual.lights == expected.lights);
    assert(actual.changes.size() == expected.changes.size());
    for (size_t i = 0; i < expected.changes.size(); ++i) {
        const auto &a = actual.changes[i];
        const auto &e = expected.changes[i];
        assert(a.key == e.key);
        assert(a.prop == e.prop);
        assert(a.target == e.target);
        assert(a.pose.pos.x == e.pose.pos.x);
        assert(a.pose.pos.y == e.pose.pos.y);
        assert(a.pose.pos.z == e.pose.pos.z);
        assert(a.pose.rot.x == e.pose.rot.x);
        assert(a.pose.rot.y == e.pose.rot.y);
        assert(a.pose.rot.z == e.pose.rot.z);
        assert(a.pose.rot.w == e.pose.rot.w);
        assert(a.removed == e.removed);
        assert(a.switched == e.switched);
    }
}

void durable(TempState &temp) {
    Settings arranged=adjusted;
    arranged.desk.height=Desk::rise;
    arranged.desk.adjust(0,2,-1,Desk::travel);
    std::swap(arranged.desk.mounts[0].feed,arranged.desk.mounts[14].feed);
    {
        Store store;
        assert(store.lastError().empty());
        expectSettings(store.settings(), {});
        expectFloor(store.read(furnished.key), {furnished.key});
        assert(store.lastError().empty());
        store.saveSettings(arranged);
        assert(store.lastError().empty());
        store.save(furnished);
        assert(store.lastError().empty());
        store.save(another);
        assert(store.lastError().empty());
    }
    struct stat status{};
    setup(stat(temp.database.c_str(), &status) == 0, "Inspect isolated database permissions");
    assert((status.st_mode & 0777) == 0600);
    {
        Store store;
        expectSettings(store.settings(), arranged);
        expectFloor(store.read(furnished.key), furnished);
        expectFloor(store.read(another.key), another);
        assert(store.lastError().empty());
        store.save({furnished.key, {}, 0, true});
        assert(store.lastError().empty());
    }
    {
        Store store;
        expectFloor(store.read(furnished.key), {furnished.key});
        expectFloor(store.read(another.key), another);
        expectSettings(store.settings(), arranged);
        assert(store.lastError().empty());
    }
}

void statePaths(TempState &temp) {
    fs::create_directory(temp.root / "private");
    fs::create_directory_symlink(temp.root / "private", temp.root / "alias");
    temp.use("alias");
#if defined(__ANDROID__)
    // Android supplies a path through /data/user/0, which can be a system symlink.
    durable(temp);
#else
    assert(!Store().lastError().empty());
    assert(Directory(false).unavailable());
    temp.use("private");
#endif
    {
        Directory directory(false);
        vector<RoomAddress> rooms{{"project", "first"}, {"project", "second"}};
        directory.allocate("server", rooms, {});
        directory.togglePin("server", 0, "session");
        assert(!directory.unavailable());
    }
    {
        Directory reopened(false);
        vector<RoomAddress> rooms{{"project", "second"}};
        reopened.allocate("server", rooms, {});
        assert(rooms.front().slot == 1);
        assert(reopened.pins("server")[0] == "session");
        assert(!reopened.unavailable());
    }
    struct stat status{};
    const auto office = temp.database.parent_path() / "office.sqlite";
    setup(stat(office.parent_path().c_str(), &status) == 0, "Inspect state directory permissions");
    assert((status.st_mode & 0777) == 0700);
    setup(stat(office.c_str(), &status) == 0, "Inspect office database permissions");
    assert((status.st_mode & 0777) == 0600);

    temp.use("linked-directory");
    fs::create_directory(temp.root / "linked-directory");
    fs::create_directory_symlink(office.parent_path(), temp.database.parent_path());
    assert(!Store().lastError().empty());
    assert(Directory(false).unavailable());

    temp.use("linked-files");
    fs::create_directories(temp.database.parent_path());
    fs::create_symlink(office, temp.database);
    fs::create_symlink(office, temp.database.parent_path() / "office.sqlite");
    assert(!Store().lastError().empty());
    assert(Directory(false).unavailable());

#if !defined(__ANDROID__)
    // Android denies hard link creation even inside the private app directory.
    temp.use("hard-links");
    fs::create_directories(temp.database.parent_path());
    fs::create_hard_link(office, temp.database);
    fs::create_hard_link(office, temp.database.parent_path() / "office.sqlite");
    assert(!Store().lastError().empty());
    assert(Directory(false).unavailable());
#endif
}

void ephemeral(TempState &temp) {
    temp.use("memory-must-not-write");
    Store first(true);
    first.save(furnished);
    assert(first.lastError().empty());
    first.saveSettings(adjusted);
    assert(first.lastError().empty());
    expectFloor(first.read(furnished.key), furnished);
    expectSettings(first.settings(), adjusted);

    Store second(true);
    expectFloor(second.read(furnished.key), {furnished.key});
    expectSettings(second.settings(), {});
    assert(second.lastError().empty());
    assert(!fs::exists(temp.database.parent_path().parent_path()));
}

void homeFallback(TempState &temp) {
    setup(setenv("XDG_STATE_HOME", "relative-state", 1) == 0, "Set relative state directory");
    const auto fallback = temp.root / ".local/state/superadmin/furnishings.sqlite";
    {
        Store store;
        store.save(furnished);
        assert(store.lastError().empty());
    }
    assert(fs::exists(fallback));
    Store reopened;
    expectFloor(reopened.read(furnished.key), furnished);
    assert(reopened.lastError().empty());
}

void legacySettings(TempState &temp) {
    temp.use("legacy-settings");
    fs::create_directories(temp.database.parent_path());
    {
        sqlite3 *raw = nullptr;
        const int code = sqlite3_open(temp.database.c_str(), &raw);
        std::unique_ptr<sqlite3, decltype(&sqlite3_close)> database(raw, sqlite3_close);
        setup(code == SQLITE_OK, "Open isolated database for legacy settings");
        setup(sqlite3_exec(raw, R"sql(
            CREATE TABLE settings (
                id INTEGER PRIMARY KEY CHECK (id = 1),
                sensitivity REAL NOT NULL, fov REAL NOT NULL, volume REAL NOT NULL, brightness REAL NOT NULL,
                bob INTEGER NOT NULL, effects INTEGER NOT NULL, lcd INTEGER NOT NULL, hints INTEGER NOT NULL,
                shadows INTEGER NOT NULL, invert INTEGER NOT NULL, fullscreen INTEGER NOT NULL
            ) STRICT;
            INSERT INTO settings VALUES (1, 1.25, 82, 0.25, 1.5, 0, 0, 0, 0, 0, 1, 1);
        )sql", nullptr, nullptr, nullptr) == SQLITE_OK, "Write legacy settings");
    }

    {
        Store store;
        const Settings original{1.25f, 82.0f, 0.25f, 1.5f, false, false, false, false, false, true, true};
        expectSettings(store.settings(), original);
        assert(store.lastError().empty());
        store.saveSettings(adjusted);
        assert(store.lastError().empty());
    }
    Store reopened;
    expectSettings(reopened.settings(), adjusted);
    assert(reopened.lastError().empty());
}

void lcdSettings(TempState &temp) {
    temp.use("lcd");
    {
        Store store;
        store.saveSettings(adjusted);
        store.save(furnished);
        assert(store.lastError().empty());
    }
    {
        sqlite3 *raw = nullptr;
        const int code = sqlite3_open(temp.database.c_str(), &raw);
        std::unique_ptr<sqlite3, decltype(&sqlite3_close)> database(raw, sqlite3_close);
        setup(code == SQLITE_OK, "Open isolated database for LCD migration");
        setup(sqlite3_exec(raw, "ALTER TABLE settings DROP COLUMN aberration;"
                                "ALTER TABLE settings DROP COLUMN vibration;"
                                "ALTER TABLE settings DROP COLUMN aberration_strength;"
                                "ALTER TABLE settings DROP COLUMN vibration_strength;",
                           nullptr, nullptr, nullptr) == SQLITE_OK, "Restore pre-LCD settings");
    }
    Settings expected = adjusted;
    expected.aberration = Settings{}.aberration;
    expected.vibration = Settings{}.vibration;
    {
        Store store;
        expectSettings(store.settings(), expected);
        expectFloor(store.read(furnished.key), furnished);
        assert(!expected.lcd && !expected.effects);
        assert(expected.aberration.amount() > 0 && expected.vibration.amount() > 0);
        expected.aberration.enabled = false;
        assert(expected.aberration.amount() == 0 && expected.vibration.amount() > 0);
        expected.aberration = {true, 100};
        expected.vibration.strength = 0;
        assert(expected.aberration.amount() == 1 && expected.vibration.amount() == 0);
        expected.aberration.strength = 0;
        assert(expected.aberration.amount() == 0);
        expected.vibration = {false, 100};
        assert(expected.vibration.amount() == 0);
        store.saveSettings(expected);
        assert(store.lastError().empty());
    }
    Store reopened;
    expectSettings(reopened.settings(), expected);
    expectFloor(reopened.read(furnished.key), furnished);
}

void audioSettings(TempState &temp) {
    temp.use("audio");
    Settings saved = adjusted;
    saved.desk.height = Desk::rise;
    saved.desk.adjust(0, 2, -1, Desk::travel);
    std::swap(saved.desk.mounts[0].feed, saved.desk.mounts[14].feed);
    {
        Store store;
        store.saveSettings(saved);
        assert(store.lastError().empty());
    }
    {
        sqlite3 *raw = nullptr;
        const int code = sqlite3_open(temp.database.c_str(), &raw);
        std::unique_ptr<sqlite3, decltype(&sqlite3_close)> database(raw, sqlite3_close);
        setup(code == SQLITE_OK, "Open isolated database for audio migration");
        setup(sqlite3_exec(raw, "ALTER TABLE settings DROP COLUMN effects_volume;"
                                "ALTER TABLE settings DROP COLUMN ambience_volume;"
                                "ALTER TABLE settings DROP COLUMN radio_volume;"
                                "ALTER TABLE settings DROP COLUMN alert_volume;",
                           nullptr, nullptr, nullptr) == SQLITE_OK, "Restore pre-mixer settings");
    }
    {
        Store store;
        Settings expected = saved;
        expected.resetMix();
        expectSettings(store.settings(), expected);
        store.saveSettings(saved);
        assert(store.lastError().empty());
    }
    Store reopened;
    expectSettings(reopened.settings(), saved);
}

void layouts(TempState &temp) {
    temp.use("layouts");
    Settings settings = adjusted;
    for (const auto layout : {Settings::Layout::Touch, Settings::Layout::Desktop, Settings::Layout::Auto}) {
        settings.layout = layout;
        {
            Store store;
            store.saveSettings(settings);
            assert(store.lastError().empty());
        }
        Store reopened;
        expectSettings(reopened.settings(), settings);
        assert(reopened.lastError().empty());
    }

    {
        sqlite3 *raw = nullptr;
        const int code = sqlite3_open(temp.database.c_str(), &raw);
        std::unique_ptr<sqlite3, decltype(&sqlite3_close)> database(raw, sqlite3_close);
        setup(code == SQLITE_OK, "Open isolated database for layout migration");
        setup(sqlite3_exec(raw, "ALTER TABLE settings DROP COLUMN layout", nullptr, nullptr, nullptr) == SQLITE_OK,
              "Remove layout column from isolated database");
    }
    Store migrated;
    expectSettings(migrated.settings(), settings);
    assert(migrated.lastError().empty());
}

void rejectedWrites() {
    Store store(true);
    store.save(furnished);
    assert(store.lastError().empty());

    auto rejects = [&](const SavedFloor &invalid) {
        store.save(invalid);
        assert(!store.lastError().empty());
        expectFloor(store.read(furnished.key), furnished);
        assert(store.lastError().empty());
    };

    auto invalid = furnished;
    invalid.changes.push_back(invalid.changes.front());
    invalid.incidents = 50;
    invalid.lights = true;
    rejects(invalid);

    invalid = furnished;
    invalid.changes.front().pose.pos.x = std::numeric_limits<float>::quiet_NaN();
    rejects(invalid);
    invalid.changes.front().pose.pos.x = std::numeric_limits<float>::max();
    rejects(invalid);

    invalid = furnished;
    invalid.changes.front().pose.rot = {0, 0, 0, 0};
    rejects(invalid);
    invalid.changes.front().pose.rot.w = std::numeric_limits<float>::infinity();
    rejects(invalid);

    invalid = furnished;
    invalid.changes.front().key.clear();
    rejects(invalid);
    invalid.changes.front().key.assign(8192, 'k');
    rejects(invalid);
    invalid.changes.front().key = string("key\0trailer", 11);
    rejects(invalid);

    invalid = furnished;
    invalid.changes.back().target.assign(8192, 's');
    rejects(invalid);
    invalid = furnished;
    invalid.changes.back().prop.assign(8192, 'p');
    rejects(invalid);

    invalid = furnished;
    invalid.changes.resize(4097);
    rejects(invalid);
    invalid = furnished;
    invalid.incidents = -1;
    rejects(invalid);

    invalid = furnished;
    invalid.key.assign(8192, 'f');
    rejects(invalid);
    const auto badKey = store.read("");
    assert(badKey.key.empty() && badKey.changes.empty());
    assert(!store.lastError().empty());

    store.saveSettings(adjusted);
    assert(store.lastError().empty());
    const auto rejectSetting = [&](const Settings &invalid) {
        store.saveSettings(invalid);
        assert(!store.lastError().empty());
        expectSettings(store.settings(), adjusted);
        assert(store.lastError().empty());
    };
    for (auto channel : {&Settings::effectsVolume, &Settings::ambienceVolume, &Settings::radioVolume, &Settings::alertVolume}) {
        for (float value : {-.01f, 1.01f, std::numeric_limits<float>::quiet_NaN()}) {
            Settings invalid = adjusted;
            invalid.*channel = value;
            rejectSetting(invalid);
        }
    }
    Settings bad = adjusted;
    bad.desk.mounts[1].feed=0;
    rejectSetting(bad);
    bad=adjusted;
    bad.desk.height=Desk::rise+1;
    rejectSetting(bad);
    bad=adjusted;
    bad.fov = std::numeric_limits<float>::quiet_NaN();
    rejectSetting(bad);
    bad = adjusted;
    bad.brightness = std::numeric_limits<float>::max();
    rejectSetting(bad);
    bad = adjusted;
    bad.quality = 3;
    rejectSetting(bad);
    bad = adjusted;
    bad.resolution = 49;
    rejectSetting(bad);
    bad.resolution = 101;
    rejectSetting(bad);
    bad = adjusted;
    bad.frameLimit = 45;
    rejectSetting(bad);
    bad = adjusted;
    bad.layout = static_cast<Settings::Layout>(-1);
    rejectSetting(bad);
    bad.layout = static_cast<Settings::Layout>(3);
    rejectSetting(bad);
    bad = adjusted;
    bad.aberration.strength = -1;
    rejectSetting(bad);
    bad = adjusted;
    bad.vibration.strength = 101;
    rejectSetting(bad);
}

void corruptReads(TempState &temp) {
    temp.use("invalid-rows");
    Store store;
    store.save(furnished);
    store.save(another);
    store.saveSettings(adjusted);
    assert(store.lastError().empty());

    sqlite3 *raw = nullptr;
    int code = sqlite3_open_v2(temp.database.c_str(), &raw, SQLITE_OPEN_READWRITE, nullptr);
    std::unique_ptr<sqlite3, decltype(&sqlite3_close)> database(raw, sqlite3_close);
    setup(code == SQLITE_OK, "Open isolated database for corruption tests");
    code = sqlite3_exec(raw, "UPDATE changes SET qw = 100 WHERE key = 'player/2';"
                            "UPDATE settings SET shadows = 2;", nullptr, nullptr, nullptr);
    setup(code == SQLITE_OK, "Inject invalid stored values");

    expectFloor(store.read(furnished.key), {furnished.key});
    assert(!store.lastError().empty());
    expectFloor(store.read(another.key), another);
    assert(store.lastError().empty());
    expectSettings(store.settings(), {});
    assert(!store.lastError().empty());

    for (const char *sql : {"UPDATE settings SET quality = -1", "UPDATE settings SET resolution = 101",
                            "UPDATE settings SET frame_limit = 45", "UPDATE settings SET occlusion = 2",
                            "UPDATE settings SET layout = -1", "UPDATE settings SET layout = 3",
                            "UPDATE settings SET aberration = 2", "UPDATE settings SET vibration = -1",
                            "UPDATE settings SET aberration_strength = 101", "UPDATE settings SET vibration_strength = -1"}) {
        store.saveSettings(adjusted);
        assert(store.lastError().empty());
        setup(sqlite3_exec(raw, sql, nullptr, nullptr, nullptr) == SQLITE_OK, "Inject invalid setting");
        expectSettings(store.settings(), {});
        assert(!store.lastError().empty());
    }

    code = sqlite3_exec(raw, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr);
    setup(code == SQLITE_OK, "Lock isolated database");
    store.save({another.key});
    assert(!store.lastError().empty());
    code = sqlite3_exec(raw, "ROLLBACK", nullptr, nullptr, nullptr);
    setup(code == SQLITE_OK, "Unlock isolated database");
    expectFloor(store.read(another.key), another);
    assert(store.lastError().empty());

    store.save(furnished);
    expectFloor(store.read(furnished.key), furnished);
    assert(store.lastError().empty());
}

void recordLimits() {
    Store store(true);
    for (int i = 0; i < 4096; ++i) {
        store.save({"floor/" + std::to_string(i)});
        assert(store.lastError().empty());
    }
    store.save({"overflow", {}, 1, false});
    assert(!store.lastError().empty());
    expectFloor(store.read("overflow"), {"overflow"});

    SavedFloor full{"floor/0", {}, 2, false};
    for (int i = 0; i < 4096; ++i) full.changes.push_back({"object/" + std::to_string(i)});
    store.save(full);
    assert(store.lastError().empty());
    expectFloor(store.read(full.key), full);
    assert(store.lastError().empty());
}

void cargoHandover() {
    Store store(true);
    const SavedFloor loaded{"south",{{"added/1","Office chair",{},{{0,.535f,2}}}}};
    const SavedFloor empty{"north"};
    store.saveAll({{loaded.key,loaded},{empty.key,empty}});
    assert(store.lastError().empty());
    SavedFloor received=loaded;
    received.key=empty.key;
    received.changes.front().prop.assign(129,'x');
    store.saveAll({{loaded.key,{loaded.key}},{empty.key,received}});
    assert(!store.lastError().empty());
    expectFloor(store.read(loaded.key),loaded);
    expectFloor(store.read(empty.key),empty);
    received.changes=loaded.changes;
    store.saveAll({{loaded.key,{loaded.key}},{empty.key,received}});
    assert(store.lastError().empty());
    expectFloor(store.read(loaded.key),{loaded.key});
    expectFloor(store.read(empty.key),received);
}

void safetyBoard(TempState &temp) {
    temp.use("safety-board");
    constexpr int64_t start = 2200000000;
    constexpr auto day = Safety::day;
    {
        Store store;
        auto board = store.safety("training", start, true);
        assert(board.days(start) == 127);
        auto live = store.safety("office", start, false);
        assert(live.days(start) == 0);
        assert(live.days(start + day - 1) == 0);
        assert(live.days(start + day) == 1);
        board.incident(start + 2 * day);
        assert(board.days(start + 2 * day) == 0);
        assert(board.days(start) == 0);
        store.saveSafety(board);
        assert(store.lastError().empty());
    }
    Store reopened;
    auto board = reopened.safety("training", start + 3 * day, true);
    assert(board.days(start + 3 * day - 1) == 0);
    assert(board.days(start + 3 * day) == 1);
    assert(reopened.safety("office", start + 3 * day, false).days(start + 3 * day) == 3);
    assert(reopened.lastError().empty());
}

void badFile(TempState &temp) {
    temp.use("invalid-file");
    fs::create_directories(temp.database.parent_path());
    const string contents(512, 'x');
    {
        std::ofstream file(temp.database, std::ios::binary);
        file << contents;
        setup(bool(file), "Write isolated corrupt database");
    }
    Store store;
    assert(!store.lastError().empty());
    store.save(furnished);
    assert(!store.lastError().empty());
    expectFloor(store.read(furnished.key), {furnished.key});
    expectSettings(store.settings(), {});
    assert(!store.lastError().empty());
    std::ifstream file(temp.database, std::ios::binary);
    assert(string(std::istreambuf_iterator<char>(file), {}) == contents);
}
} // namespace

int main() {
    TempState temp;
    presets();
    durable(temp);
    statePaths(temp);
    ephemeral(temp);
    homeFallback(temp);
    legacySettings(temp);
    lcdSettings(temp);
    audioSettings(temp);
    layouts(temp);
    rejectedWrites();
    corruptReads(temp);
    recordLimits();
    cargoHandover();
    safetyBoard(temp);
    badFile(temp);
    std::cout << "Store tests passed\n";
    return 0;
}
