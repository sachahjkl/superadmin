#include "update_linux.hpp"

#include <nlohmann/json.hpp>
#include <sodium.h>

#include <cerrno>
#include <climits>
#include <cstring>
#include <fcntl.h>
#include <spawn.h>
#include <string>
#include <string_view>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <utility>

namespace office {
namespace {

constexpr char channel[] = "https://workhorse.panthera-python.ts.net/superadmin-updates/";
constexpr size_t manifestLimit = 64 * 1024;
constexpr size_t binaryLimit = 512 * 1024 * 1024;

struct Failure {};
void require(bool ok) {
    if (!ok) throw Failure{};
}

struct File {
    int fd;
    explicit File(int value) : fd(value) { require(fd >= 0); }
    File(const File &) = delete;
    File &operator=(const File &) = delete;
    ~File() { if (fd >= 0) close(fd); }
    void finish() { require(close(std::exchange(fd, -1)) == 0); }
};

struct Child {
    pid_t pid = -1;
    int wait() {
        int status = -1;
        pid_t result;
        do {
            result = waitpid(pid, &status, 0);
        } while (result < 0 && errno == EINTR);
        pid = -1;
        return result > 0 ? status : -1;
    }
    ~Child() { if (pid > 0) wait(); }
};

void spawnCurl(Child &child, int output, std::string url, size_t limit) {
    std::string args[] = {
        "curl", "-q", "--silent", "--fail", "--proto", "=https", "--max-redirs", "0",
        "--connect-timeout", "5", "--max-time", limit > manifestLimit ? "180" : "15",
        "--max-filesize", std::to_string(limit), "--write-out", "%{http_code}", "--url", url
    };
    char *argv[std::size(args) + 1]{};
    for (size_t i = 0; i < std::size(args); ++i) argv[i] = args[i].data();
    char *environment[] = {nullptr};
    posix_spawn_file_actions_t actions;
    require(posix_spawn_file_actions_init(&actions) == 0);
    pid_t pid;
    bool ok = posix_spawn_file_actions_adddup2(&actions, output, STDOUT_FILENO) == 0 &&
              posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0) == 0 &&
              posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0) == 0 &&
              posix_spawn_file_actions_addclosefrom_np(&actions, 3) == 0 &&
              posix_spawnp(&pid, argv[0], &actions, nullptr, argv, environment) == 0;
    posix_spawn_file_actions_destroy(&actions);
    require(ok);
    child.pid = pid;
}

void download(const std::string &path, size_t limit, auto consume) {
    // Close the pipe before reaping curl if a size check or a write fails.
    Child child;
    int pipeEnds[2];
    require(pipe2(pipeEnds, O_CLOEXEC) == 0);
    File input(pipeEnds[0]), output(pipeEnds[1]);
    spawnCurl(child, output.fd, channel + path, limit);
    output.finish();

    // curl --fail accepts redirects. Keep the final three status bytes out of the body.
    char buffer[65536];
    size_t kept = 0;
    for (;;) {
        ssize_t count = read(input.fd, buffer + kept, sizeof buffer - kept);
        if (count < 0 && errno == EINTR) continue;
        require(count >= 0);
        if (!count) break;
        kept += count;
        if (kept <= 3) continue;
        size_t bytes = kept - 3;
        require(bytes <= limit);
        consume(std::string_view(buffer, bytes));
        limit -= bytes;
        memmove(buffer, buffer + bytes, 3);
        kept = 3;
    }
    require(child.wait() == 0 && std::string_view(buffer, kept) == "200");
}

std::string fetch(const std::string &path, size_t limit) {
    std::string body;
    download(path, limit, [&](std::string_view bytes) { body.append(bytes); });
    return body;
}

const unsigned char *bytes(std::string_view text) {
    return reinterpret_cast<const unsigned char *>(text.data());
}

struct Release {
    size_t build;
    size_t size;
    std::string digest;
};

size_t positive(const nlohmann::json &value, size_t limit) {
    require(value.is_number_unsigned());
    size_t n = value.get<size_t>();
    require(n > 0 && n <= limit);
    return n;
}

Release latest(std::string_view key) {
    unsigned char publicKey[crypto_sign_PUBLICKEYBYTES];
    size_t length = 0;
    require(sodium_base642bin(publicKey, sizeof publicKey, key.data(), key.size(), nullptr,
                             &length, nullptr, sodium_base64_VARIANT_ORIGINAL) == 0 &&
            length == sizeof publicKey);
    auto body = fetch("latest.json", manifestLimit);
    auto signature = fetch("latest.json.sig", crypto_sign_BYTES);
    require(signature.size() == crypto_sign_BYTES &&
            crypto_sign_verify_detached(bytes(signature), bytes(body), body.size(), publicKey) == 0);
    require(body.find('\0') == std::string::npos);
    auto manifest = nlohmann::json::parse(body);
    const auto &target = manifest.at("linux");
    auto digest = target.at("sha256").get<std::string>();
    require(digest.size() == 64 && digest.find_first_not_of("0123456789abcdef") == std::string::npos);
    return {positive(manifest.at("build"), INT_MAX), positive(target.at("size"), binaryLimit), digest};
}

void downloadBinary(int fd, const Release &release) {
    crypto_hash_sha256_state hash;
    crypto_hash_sha256_init(&hash);
    size_t size = 0;
    download(std::to_string(release.build) + "/superadmin-linux-x86_64", release.size,
             [&](std::string_view chunk) {
        crypto_hash_sha256_update(&hash, bytes(chunk), chunk.size());
        size += chunk.size();
        while (!chunk.empty()) {
            ssize_t n = write(fd, chunk.data(), chunk.size());
            if (n < 0 && errno == EINTR) continue;
            require(n > 0);
            chunk.remove_prefix(n);
        }
    });
    unsigned char digest[crypto_hash_sha256_BYTES];
    char hex[2 * sizeof digest + 1];
    crypto_hash_sha256_final(&hash, digest);
    require(size == release.size && release.digest == sodium_bin2hex(hex, sizeof hex, digest, sizeof digest));
}

mode_t checkTarget(int directory, const char *name, const struct stat &running) {
    struct stat target;
    require(fstatat(directory, name, &target, AT_SYMLINK_NOFOLLOW) == 0 &&
            target.st_dev == running.st_dev && target.st_ino == running.st_ino &&
            S_ISREG(target.st_mode) && target.st_uid == getuid() && target.st_nlink == 1 &&
            (target.st_mode & S_IRWXU) == S_IRWXU && !(target.st_mode & (S_ISUID | S_ISGID)) &&
            faccessat(directory, name, W_OK, 0) == 0);
    return target.st_mode & 0755;
}

void update(int executable, const std::string &path, std::string_view key) {
    require(path.starts_with('/') && !path.starts_with("/nix/store/") &&
            getuid() == geteuid() && getgid() == getegid());
    const auto slash = path.rfind('/');
    const char *name = path.c_str() + slash + 1;
    File directory(open(path.substr(0, slash + 1).c_str(), O_DIRECTORY | O_RDONLY | O_CLOEXEC));
    struct stat parent, running;
    require(fstat(directory.fd, &parent) == 0 && parent.st_uid == getuid() && !(parent.st_mode & 0022));
    // All instances of this build lock the running inode, even after another instance replaces it.
    require(flock(executable, LOCK_EX | LOCK_NB) == 0 && fstat(executable, &running) == 0);
    mode_t mode = checkTarget(directory.fd, name, running);
    auto release = latest(key);
    if (release.build <= SA_BUILD) return;

    // An exit during the download must leave no partial file in the installation directory.
    File file(openat(directory.fd, ".", O_TMPFILE | O_WRONLY | O_CLOEXEC, 0600));
    downloadBinary(file.fd, release);
    require(fchmod(file.fd, mode) == 0 && fsync(file.fd) == 0);
    auto source = "/proc/self/fd/" + std::to_string(file.fd);
    auto temporary = ".superadmin-" + std::to_string(randombytes_random()) + "-" + std::to_string(randombytes_random());
    require(linkat(AT_FDCWD, source.c_str(), directory.fd, temporary.c_str(), AT_SYMLINK_FOLLOW) == 0);
    try {
        file.finish();
        require(checkTarget(directory.fd, name, running) == mode);
        require(renameat(directory.fd, temporary.c_str(), directory.fd, name) == 0);
    } catch (...) {
        unlinkat(directory.fd, temporary.c_str(), 0);
        throw;
    }
    fsync(directory.fd);
}

} // namespace

int checkLinuxUpdate() {
    try {
        require(sodium_init() >= 0);
        char path[PATH_MAX];
        ssize_t length = readlink("/proc/self/exe", path, sizeof path);
        require(length > 0 && length < PATH_MAX);
        File executable(open("/proc/self/exe", O_RDONLY | O_CLOEXEC));
        update(executable.fd, std::string(path, length), SA_UPDATE_PUBLIC_KEY);
        return 0;
    } catch (...) {
        return 1;
    }
}

void startLinuxUpdate() {
    try {
        std::thread(checkLinuxUpdate).detach();
    } catch (...) {
        // A launch must still succeed if the system cannot start another worker.
    }
}

} // namespace office
