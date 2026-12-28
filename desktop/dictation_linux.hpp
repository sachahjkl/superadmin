#pragma once

#include "../native/menus/dictation.hpp"
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

namespace office::menus {
namespace speech {

inline string executable(const char *name) {
    const char *path = getenv("PATH");
    if (!path) return {};
    string_view rest(path);
    while (!rest.empty()) {
        auto end = rest.find(':');
        if (rest.front() == '/') {
            string file = string(rest.substr(0, end)) + "/" + name;
            if (access(file.c_str(), X_OK) == 0) return file;
        }
        if (end == rest.npos) break;
        rest.remove_prefix(end + 1);
    }
    return {};
}

// A pipe bounds child output even if a tool ignores its normal limits.
inline bool collect(Recording &job, vector<string> args, int input, string &output, size_t limit) {
    using namespace std::chrono;
    const bool capture = input < 0;
    vector<char *> argv;
    for (auto &arg : args) argv.push_back(arg.data());
    argv.push_back(nullptr);
    int fds[2];
    if (pipe2(fds, O_CLOEXEC)) return false;
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions)) {
        close(fds[0]);
        close(fds[1]);
        return false;
    }
    pid_t pid;
    const bool started = !job.cancelled &&
        !(capture ? posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0)
                  : posix_spawn_file_actions_adddup2(&actions, input, 0)) &&
        !posix_spawn_file_actions_adddup2(&actions, fds[1], 1) &&
        !posix_spawn_file_actions_addopen(&actions, 2, "/dev/null", O_WRONLY, 0) &&
        !posix_spawn(&pid, argv.front(), &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fds[1]);
    if (!started) {
        close(fds[0]);
        return false;
    }

    auto deadline = steady_clock::now() + seconds(capture ? 60 : 90);
    bool stopping = false, done = false, success = false;
    pollfd pipe{fds[0], POLLIN, 0};
    while (!job.cancelled) {
        auto now = steady_clock::now();
        if (capture && !stopping && (job.stop || now >= deadline)) {
            stopping = true;
            job.phase = Recording::Transcribing;
            kill(pid, SIGINT);
            deadline = now + seconds(2);
        }
        if (now >= deadline) break;
        if (pipe.fd < 0) {
            int status;
            auto child = waitpid(pid, &status, WNOHANG);
            if (child == pid) {
                done = true;
                success = WIFEXITED(status) && WEXITSTATUS(status) == 0;
                if (stopping && WIFSIGNALED(status) && WTERMSIG(status) == SIGINT) success = true;
                break;
            }
            if (child < 0 && errno != EINTR) {
                done = true;
                break;
            }
        }
        int count = poll(&pipe, 1, 25);
        if (!count || (count < 0 && errno == EINTR)) continue;
        if (count < 0) break;
        char data[8192];
        auto bytes = read(pipe.fd, data, sizeof(data));
        if (bytes < 0 && errno == EINTR) continue;
        if (bytes < 0 || output.size() + bytes > limit) break;
        if (!bytes) pipe.fd = -1;
        else {
            output.append(data, bytes);
            if (capture && !stopping) job.phase = Recording::Listening;
        }
    }
    close(fds[0]);
    if (!done) {
        kill(pid, SIGKILL);
        while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {}
    }
    return success && !job.cancelled;
}

inline bool recognize(Recording &job, const string &cli, const string &model, const string &pcm) {
    // Whisper reads WAV from stdin. An anonymous descriptor leaves no path on disk.
    int fd = memfd_create("dictation", MFD_CLOEXEC);
    if (fd < 0) return false;
    const uint32_t size = pcm.size();
    const uint32_t header[] = {0x46464952, size + 36, 0x45564157, 0x20746d66,
                               16, 0x00010001, 16000, 32000, 0x00100002, 0x61746164, size};
    // With stdin, Whisper 1.9 defaults the output name to "-" and suppresses segment text.
    bool ok = ::write(fd, header, sizeof(header)) == sizeof(header) &&
        ::write(fd, pcm.data(), size) == size && lseek(fd, 0, SEEK_SET) == 0 &&
        collect(job, {cli, "-m", model, "-t", "2", "-ng", "-np", "-nt", "-l", "auto", "-of", "/dev/null", "-"},
                fd, job.text, 65536);
    close(fd);
    return ok;
}

} // namespace speech

inline const char *transcribe(Recording &job) {
    const char *model = getenv("SUPERADMIN_WHISPER_MODEL");
    if (!model || access(model, R_OK)) return "Set SUPERADMIN_WHISPER_MODEL to a multilingual model.";
    auto recorder = speech::executable("pw-record"), cli = speech::executable("whisper-cli");
    if (recorder.empty() || cli.empty()) return "Install pw-record and whisper-cli for dictation.";
    string audio;
    if (!speech::collect(job, {recorder, "--raw", "--rate=16000", "--channels=1", "--format=s16", "-"},
                         -1, audio, 61 * 32000) || audio.empty() || audio.size() % 2)
        return "Cannot record. Check PipeWire and the microphone.";
    job.phase = Recording::Transcribing;
    if (!speech::recognize(job, cli, model, audio)) return "Whisper failed. Check the model.";
    return nullptr;
}

} // namespace office::menus
