#ifdef NDEBUG
#undef NDEBUG
#endif
#define SA_BUILD 10
#define SA_UPDATE_PUBLIC_KEY ""
#include "../update_linux.cpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;
using namespace office;

std::string contents(const char *name) {
    std::ifstream input(name);
    return {std::istreambuf_iterator<char>(input), {}};
}

// The test directory contains the only curl on PATH. It serves signed local fixtures.
int serve(int argc, char **argv) {
    assert(!*environ && argc == 18);
    assert(std::string_view(argv[1]) == "-q");
    assert(std::string_view(argv[4]) == "--proto" && std::string_view(argv[5]) == "=https");
    assert(std::string_view(argv[6]) == "--max-redirs" && std::string_view(argv[7]) == "0");
    std::string url = argv[argc - 1];
    assert(url.starts_with(channel));
    auto path = url.substr(strlen(channel));
    if (path == "latest.json" || path == "latest.json.sig") {
        std::cout << contents(path.c_str());
    } else {
        assert(path == "11/superadmin-linux-x86_64");
        if (fs::exists("replacement")) fs::rename("replacement", "app");
        std::cout << contents("artifact");
    }
    std::cout << contents("status");
    return 0;
}

int main(int argc, char **argv) {
    if (std::string_view(argv[0]) == "curl") return serve(argc, argv);
    assert(sodium_init() >= 0);
    std::string pattern = (fs::temp_directory_path() / "superadmin-update-XXXXXX").string();
    auto directory = mkdtemp(pattern.data());
    assert(directory);
    fs::current_path(directory);
    fs::create_symlink(fs::read_symlink("/proc/self/exe"), "curl");
    assert(setenv("PATH", directory, 1) == 0);
    assert(setenv("OPENCODE_TEST", "private", 1) == 0);

    unsigned char pk[crypto_sign_PUBLICKEYBYTES], sk[crypto_sign_SECRETKEYBYTES];
    crypto_sign_keypair(pk, sk);
    char key[sodium_base64_ENCODED_LEN(sizeof pk, sodium_base64_VARIANT_ORIGINAL)];
    sodium_bin2base64(key, sizeof key, pk, sizeof pk, sodium_base64_VARIANT_ORIGINAL);
    std::string artifact(131073, '\0');
    artifact.back() = 'x';
    unsigned char digest[crypto_hash_sha256_BYTES];
    char hex[65];
    crypto_hash_sha256(digest, bytes(artifact), artifact.size());
    sodium_bin2hex(hex, sizeof hex, digest, sizeof digest);
    nlohmann::json manifest = {{"build", 11}, {"linux", {{"size", artifact.size()},
        {"sha256", hex}, {"url", "http://invalid.example/"}}}};
    auto sign = [&](const nlohmann::json &value) {
        auto body = value.dump(2) + "\n";
        unsigned char signature[crypto_sign_BYTES];
        crypto_sign_detached(signature, nullptr, bytes(body), body.size(), sk);
        std::ofstream("latest.json") << body;
        std::ofstream("latest.json.sig").write(reinterpret_cast<char *>(signature), sizeof signature);
    };
    std::ofstream("app") << "old";
    assert(chmod("app", 0750) == 0);
    std::ofstream("status") << "200";
    std::ofstream("artifact") << artifact;
    auto path = fs::absolute("app").string();
    auto attempt = [&](bool success, const std::string &expected = "old") {
        bool ok = false;
        try {
            File running(open("app", O_RDONLY));
            update(running.fd, path, key);
            ok = true;
        } catch (const Failure &) {}
        assert(ok == success && contents("app") == expected);
        for (auto &entry : fs::directory_iterator("."))
            assert(!entry.path().filename().string().starts_with(".superadmin-"));
    };

    sign(manifest);
    fs::rename("curl", "offline");
    attempt(false);
    fs::rename("offline", "curl");
    path = "/nix/store/" + path;
    attempt(false);
    path = fs::absolute("app").string();
    for (int build : {-1, 0, 9, 10}) {
        auto value = manifest;
        value["build"] = build;
        sign(value);
        attempt(build > 0);
    }
    auto invalid = manifest;
    invalid["linux"]["size"] = binaryLimit + 1;
    sign(invalid);
    attempt(false);
    sign(manifest);
    std::ofstream("latest.json", std::ios::app) << " ";
    attempt(false);
    sign(manifest);
    std::ofstream("status") << "302";
    attempt(false);
    std::ofstream("status") << "200";
    std::ofstream("artifact") << "short";
    attempt(false);
    std::ofstream("artifact") << artifact << "extra";
    attempt(false);
    std::ofstream("artifact") << std::string(artifact.size(), 'z');
    attempt(false);
    std::ofstream("artifact") << artifact;
    assert(chmod("app", 0555) == 0);
    attempt(false);
    assert(chmod("app", 0750) == 0);
    {
        File lock(open("app", O_RDONLY));
        assert(flock(lock.fd, LOCK_EX) == 0);
        attempt(false);
    }
    std::ofstream("replacement") << "newer";
    assert(chmod("replacement", 0750) == 0);
    attempt(false, "newer");
    File original(open("app", O_RDONLY));
    attempt(true, artifact);
    struct stat status;
    assert(stat("app", &status) == 0 && (status.st_mode & 07777) == 0750);
    assert(fstat(original.fd, &status) == 0 && status.st_nlink == 0);
    fs::current_path("/");
    fs::remove_all(directory);
}
