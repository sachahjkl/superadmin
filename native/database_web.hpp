#pragma once

#include <emscripten.h>
#include <sqlite3.h>
#include <atomic>
#include <memory>

namespace office::web {

enum Database { Directory, Furnishings };

struct Image {
    unsigned char *data = nullptr;
    sqlite3_int64 size = 0;
    ~Image() { sqlite3_free(data); }
};

inline std::atomic<Image *> initial[2]{};
inline std::atomic<Image *> pending[2]{};
inline std::atomic<bool> enabled = false;

inline void disable() {
    if (enabled.exchange(false)) {
        MAIN_THREAD_ASYNC_EM_ASM({ Module['storageError']?.(); });
    }
}

inline void restore(sqlite3 *db, Database key) {
    std::unique_ptr<Image> image(initial[key].exchange(nullptr));
    if (!enabled || !image) return;
    // SQLite takes ownership even when deserialize fails.
    int code = sqlite3_deserialize(db, "main", image->data, image->size, image->size,
                                   SQLITE_DESERIALIZE_FREEONCLOSE | SQLITE_DESERIALIZE_RESIZEABLE);
    image->data = nullptr;
    if (code != SQLITE_OK || sqlite3_exec(db, "SELECT count(*) FROM sqlite_schema", nullptr, nullptr, nullptr) != SQLITE_OK) {
        disable();
        sqlite3_deserialize(db, "main", nullptr, 0, 0,
                            SQLITE_DESERIALIZE_FREEONCLOSE | SQLITE_DESERIALIZE_RESIZEABLE);
    }
}

inline void publish(sqlite3 *db, Database key) {
    if (!enabled) return;
    auto image = std::make_unique<Image>();
    image->data = sqlite3_serialize(db, "main", &image->size, 0);
    if (!image->data) return disable();
    // Notifications carry no borrowed pointers. Exit can drain the slot before delivery.
    auto previous = pending[key].exchange(image.release());
    if (previous) delete previous;
    else MAIN_THREAD_ASYNC_EM_ASM({ Module['storageReady']?.(); });
}

} // namespace office::web
