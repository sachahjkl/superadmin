#pragma once

#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <stdexcept>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>

namespace office {

inline std::filesystem::path privateDatabase(const char *name) {
    const auto fileError = [](const char *action) {
        throw std::system_error(errno, std::generic_category(), action);
    };
    const char *xdg = std::getenv("XDG_STATE_HOME");
    const char *home = std::getenv("HOME");
    std::filesystem::path state;
    if (xdg && xdg[0] == '/') {
        state = xdg;
    } else if (home && home[0] == '/') {
        state = std::filesystem::path(home) / ".local/state";
    } else {
        throw std::runtime_error("No absolute state directory");
    }
    std::filesystem::create_directories(state);
#if defined(__ANDROID__)
    // SQLite rejects the system symlink /data/user/0. Resolve only the root from NativeActivity.
    state = std::filesystem::canonical(state);
#endif
    const auto directory = state / "superadmin";
    if (mkdir(directory.c_str(), 0700) != 0 && errno != EEXIST) fileError("Create state directory");

    const auto protect = [&](int fd, bool folder, mode_t mode) {
        if (fd < 0) fileError(folder ? "Open state directory" : "Open database file");
        try {
            struct stat status{};
            if (fstat(fd, &status) != 0) fileError("Inspect database path");
            if (status.st_uid != geteuid()) throw std::runtime_error("Wrong owner of database path");
            if (folder) {
                if (status.st_mode & 0022) throw std::runtime_error("State directory permits writes by other users");
            } else if (!S_ISREG(status.st_mode) || status.st_nlink != 1) {
                throw std::runtime_error("Database must be a regular file with one link");
            }
            if ((status.st_mode & 0777) != mode && fchmod(fd, mode) != 0) fileError("Protect database path");
        } catch (...) {
            close(fd);
            throw;
        }
        close(fd);
    };
    protect(open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW), true, 0700);
    const auto file = directory / name;
    protect(open(file.c_str(), O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600), false, 0600);
    return file;
}

} // namespace office
