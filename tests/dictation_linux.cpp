#include "../desktop/dictation_linux.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>

using namespace office;
using namespace office::menus;
namespace fs = std::filesystem;

void waitFor(const Recording &job, Recording::Phase phase) {
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (job.phase != phase && std::chrono::steady_clock::now() < deadline) std::this_thread::yield();
    assert(job.phase == phase);
}

int main(int argc, char **argv) {
    string tool = fs::path(argv[0]).filename();
    if (tool == "pw-record") {
        assert(argc == 6 && string_view(argv[1]) == "--raw");
        signal(SIGINT, SIG_DFL);
        // Stop can arrive as soon as the first pipe write becomes visible.
        std::cout << string(4096, '\0') << std::flush;
        for (;;) pause();
    }
    if (tool == "whisper-cli") {
        assert(argc == 13 && string_view(argv[2]) == "/dev/null" && string_view(argv[12]) == "-");
        assert(string_view(argv[10]) == "-of" && string_view(argv[11]) == "/dev/null");
        string audio(std::istreambuf_iterator<char>(std::cin), {});
        assert(audio.size() == 4140 && audio.starts_with("RIFF") && audio.substr(8, 4) == "WAVE");
        assert(audio.substr(44) == string(4096, '\0'));
        std::cout << "  déjà vu\n";
        return 0;
    }
    if (tool == "overflow") {
        std::cout << string(65537, 'x');
        return 0;
    }
    // Optional real CLI check. Supply synthetic 16 kHz mono PCM on stdin.
    if (argc == 4) {
        Recording job;
        string audio(320000, '\0');
        std::cin.read(audio.data(), audio.size());
        audio.resize(std::cin.gcount());
        assert(!audio.empty() && speech::recognize(job, argv[1], argv[2], audio));
        assert(job.text.find(argv[3]) != string::npos);
        return 0;
    }

    Snapshot live;
    live.online = true;
    live.serverKey = "fixture";
    live.people.resize(1);
    auto &person = live.people.front();
    person.id = "one";
    live.byId[person.id] = 0;
    Binding owner = Binding::capture(live, person);
    assert(Dictation::valid(owner, true, live));
    person.archived = true;
    assert(!Dictation::valid(owner, true, live));
    person.archived = false;
    ++person.run;
    assert(!Dictation::valid(owner, true, live));
    assert(Dictation::valid(owner, false, live));
    ++live.epoch;
    assert(!Dictation::valid(owner, false, live));
    owner = Binding::capture(live, person);

    char folder[] = "build/voice-XXXXXX";
    assert(mkdtemp(folder));
    auto path = fs::absolute(folder);
    assert(!setenv("PATH", path.c_str(), 1));
    unsetenv("SUPERADMIN_WHISPER_MODEL");
    Recording missing;
    assert(transcribe(missing));
    assert(!setenv("SUPERADMIN_WHISPER_MODEL", "/dev/null", 1));
    assert(transcribe(missing));
    for (auto name : {"pw-record", "whisper-cli", "overflow"}) fs::create_symlink("/proc/self/exe", path / name);
    Recording overflow;
    assert(!speech::recognize(overflow, path / "overflow", "/dev/null", string(32000, '\0')));
    assert(overflow.text.size() <= 65536);
    {
        Dictation voice;
        Edit edit;
        edit.set("Private");
        auto start = [&](size_t limit) {
            voice.start("prompt", edit, limit, owner, true);
            waitFor(*voice.active, Recording::Listening);
        };
        start(100);
        assert(voice.matches("prompt", edit, 100, owner, true));
        assert(!voice.matches("compose", edit, 100, owner, true));
        assert(!voice.matches("prompt", edit, 101, owner, true));
        Binding other = owner;
        other.id = "two";
        assert(!voice.matches("prompt", edit, 100, other, true));
        auto old = voice.active;
        voice.cancel();
        assert(!voice.active && old->cancelled);
        start(100);
        voice.active->stop = true;
        waitFor(*voice.active, Recording::Finished);
        edit.set("Changed");
        assert(!voice.matches("prompt", edit, 100, owner, true));
        assert(!voice.append(edit));
        start(16);
        voice.active->stop = true;
        waitFor(*voice.active, Recording::Finished);
        assert(!voice.append(edit) && edit.text == "Changed");
        start(17);
        voice.active->stop = true;
        waitFor(*voice.active, Recording::Finished);
        assert(voice.append(edit) && edit.text == "Changed déjà vu");
        assert(!voice.append(edit));
        start(100);
    }
    fs::remove_all(path);
    assert(waitpid(-1, nullptr, WNOHANG) == -1 && errno == ECHILD);
}
