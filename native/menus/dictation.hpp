#pragma once

#include "core.hpp"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace office::menus {

struct Recording {
    enum Phase { Starting, Listening, Transcribing, Finished };
    std::atomic<Phase> phase{Starting};
    std::atomic<bool> cancelled{false}, stop{false};
    string text;
    const char *error = nullptr;
};

// The worker owns audio and publishes text only once, before Finished.
const char *transcribe(Recording &recording);

struct Dictation {
    Binding owner;
    string field, original;
    size_t limit = 0;
    bool targeted = false, visible = false;
    std::shared_ptr<Recording> active;

    static bool valid(const Binding &binding, bool session, const Snapshot &live) {
        if (!session) return binding.connection(live);
        auto person = binding.validate(live);
        return person && !person->archived;
    }

    bool matches(const string &id, const Edit &edit, size_t bytes, const Binding &binding, bool session) const {
        return field == id && original == edit.text && limit == bytes && targeted == session &&
            owner.server == binding.server && owner.epoch == binding.epoch &&
            owner.id == binding.id && owner.run == binding.run && owner.directory == binding.directory;
    }

    bool append(Edit &edit) {
        if (!active || active->phase != Recording::Finished || active->error || original != edit.text) return false;
        const auto &text = active->text;
        auto begin = text.find_first_not_of(" \t\r\n");
        if (begin == string::npos) {
            active->error = "No speech detected.";
            return false;
        }
        string value = text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
        if (!original.empty() && !blank(string_view(original).substr(original.size() - 1))) value.insert(0, " ");
        if (original.size() + value.size() > limit) {
            active->error = "Speech exceeds the draft limit.";
            return false;
        }
        edit.move(original.size(), false);
        edit.insert(value, true, limit);
        cancel();
        return true;
    }

    void cancel() {
        if (active) active->cancelled = true;
        active.reset();
        original.clear();
    }

    void start(const string &id, const Edit &edit, size_t bytes, const Binding &binding, bool session) {
        cancel();
        field = id;
        original = edit.text;
        limit = bytes;
        owner = binding;
        targeted = session;
        active = std::make_shared<Recording>();
        {
            std::lock_guard lock(mutex);
            pending = active;
        }
        if (!worker.joinable()) worker = std::thread([this] { run(); });
        ready.notify_one();
    }

    ~Dictation() {
        cancel();
        if (!worker.joinable()) return;
        {
            std::lock_guard lock(mutex);
            closing = true;
        }
        ready.notify_one();
        worker.join();
    }

private:
    std::mutex mutex;
    std::condition_variable ready;
    std::shared_ptr<Recording> pending;
    bool closing = false;
    std::thread worker;

    void run() {
        for (;;) {
            std::unique_lock lock(mutex);
            ready.wait(lock, [&] { return closing || pending; });
            if (closing) return;
            auto job = std::move(pending);
            lock.unlock();
            if (job->cancelled) continue;
            job->error = transcribe(*job);
            job->phase = Recording::Finished;
        }
    }
};

} // namespace office::menus
