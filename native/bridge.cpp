#include "office.hpp"
#include <charconv>
#include <chrono>
#include <cstdio>
#include <thread>
#include <raylib.h>
#ifdef SA_EMBEDDED_ASSETS
#include "assets.hpp"
#endif
#ifdef SA_PORTABLE_LINUX
#include "update_linux.hpp"
#endif

namespace {
using namespace office;

struct App {
    Options options;
    std::unique_ptr<Runtime> runtime;
    Packet command;
    int status = 0;
    bool check = false;
};

string copy(SaText s) {
    return s.data && s.size > 0 ? string(s.data,size_t(s.size)) : string{};
}

SaText borrow(const string &s) { return {s.data(),int64_t(s.size())}; }

bool number(string_view s, int &value, int low, int high) {
    int n = 0;
    auto result = std::from_chars(s.data(),s.data()+s.size(),n);
    if (result.ec != std::errc{} || result.ptr != s.data()+s.size() || n < low || n > high) return false;
    value = n;
    return true;
}

bool parseOptions(App &app,const SaText *args,int64_t count) {
    auto &o = app.options;
    bool explicitEndpoint = false;
    for (int64_t i=0;i<count;++i) {
        string option = copy(args[i]);
        const auto parts = option.find('=');
        const auto key = option.substr(0,parts);
        const auto value = parts==string::npos ? string{} : option.substr(parts+1);
        if (option=="--help" || option=="-h") {
            std::puts("Superadmin | Run OpenCode sessions from a first-person office.\n"
                      "\n  superadmin [--server=NAME | --url=URL] [--session=ID]\n"
                      "  superadmin --training [--capture=DIRECTORY]\n"
                      "\nOptions:\n"
                      "  --server=NAME        Connect to a saved Tower server.\n"
                      "  --url=URL            Use an OpenCode endpoint. Set OPENCODE_SERVER_PASSWORD separately.\n"
                      "  --session=ID         Arrive in this session's office.\n"
                      "  --check-service      Check the OpenCode connection and report counts only.\n"
                      "  --training           Use the local practice building. No network connection.\n"
                      "  --fullscreen         Start in fullscreen mode.\n"
                      "  --size=WIDTHxHEIGHT  Set the initial window size.\n"
                      "  --no-audio           Do not open an audio device.\n"
                      "  --capture=DIRECTORY  Save training views on an isolated display and exit.\n"
                      "  --panorama=DIRECTORY Save four square views of the training office.\n"
                      "  --scenario=workday   Test office interactions in a private training office.\n"
                      "  --scenario=performance  Measure frame times and cached travel in training.\n"
                      "  --frames=COUNT       Exit after the given number of playable frames.\n"
#ifdef SA_PORTABLE_LINUX
                      "  --update             Check for an update and install it for the next launch.\n"
#endif
                      "  --version            Show the version.\n"
                      "\nUse Tab for dispatch. Press F1 for the control list.");
            return false;
        }
        if (option=="--version") {
#ifdef SA_BUILD
            std::printf("Superadmin " SA_VERSION " (build %d)\n",SA_BUILD);
#else
            std::puts("Superadmin " SA_VERSION);
#endif
            return false;
        }
        if (option=="--training") o.training = true;
        else if (option=="--check-service") app.check = true;
        else if (option=="--no-audio") o.audio = false;
        else if (option=="--fullscreen") o.windowed = false;
        else if (key=="--size" && parts!=string::npos) {
            auto split=value.find('x');
            if (split==string::npos || !number(value.substr(0,split),o.width,800,8192) ||
                !number(value.substr(split+1),o.height,540,8192)) return false;
        }
        else if (key=="--session" && !value.empty()) o.session = value;
        else if (key=="--server" && !value.empty() && !explicitEndpoint) { o.server = value; explicitEndpoint=true; }
        else if (key=="--url" && !value.empty() && !explicitEndpoint && value.find('@')==string::npos) explicitEndpoint=true;
        else if ((key=="--capture" || key=="--panorama") && !value.empty() && o.capture.empty()) {
            o.capture=value;
            o.panorama=key=="--panorama";
            o.training=true;
            o.audio=false;
        }
        else if (key=="--scenario" && !value.empty()) { o.scenario = value; o.training = true; o.audio = false; }
        else if (key=="--frames" && number(value,o.frameLimit,1,10000000)) {}
        else if (key=="--seed" && number(value,o.seed,0,2147483647)) {}
        else return false;
    }
    if (o.training && (explicitEndpoint || app.check)) return false;
    if (!o.scenario.empty() && (o.frameLimit || !o.capture.empty() ||
        (o.scenario!="workday" && o.scenario!="performance"))) return false;
    if (!o.capture.empty() && o.frameLimit) return false;
    if (o.panorama && o.width!=o.height) return false;
    if (o.training && o.session.empty()) o.session = "ses_training01";
    return true;
}
} // namespace

extern "C" void *sa_create(const SaText *args,int64_t count) {
    auto app = std::make_unique<App>();
#ifdef SA_EMBEDDED_ASSETS
    office::useEmbeddedAssets();
#endif
#ifdef SA_PORTABLE_LINUX
    if (count==1 && copy(args[0])=="--update") {
        app->status=office::checkLinuxUpdate(true);
        std::puts(app->status ? "Superadmin: could not check or install the update." :
                               "Superadmin is up to date. Launch the game to play.");
        return app.release();
    }
#endif
    bool info=false;
    for (int64_t i=0;i<count;++i) {
        const auto s=copy(args[i]);
        if (s=="--help" || s=="-h" || s=="--version") info=true;
    }
    if (parseOptions(*app,args,count)) app->runtime = std::make_unique<Runtime>(app->options);
    else if (!info) {
        std::fputs("Superadmin: invalid options. Use superadmin --help. Keep credentials out of the URL.\n",stderr);
        app->status = 2;
    }
    return app.release();
}

extern "C" int32_t sa_run(void *handle) {
    auto &app = *static_cast<App*>(handle);
    if (!app.runtime) return app.status;
    if (app.check) {
        using namespace std::chrono;
        const auto end = steady_clock::now()+seconds(30);
        while (steady_clock::now()<end) {
            auto s = app.runtime->view();
            if (s && s->online) {
                std::printf("OpenCode connected: %zu sessions, %zu running, %zu need attention.\n",
                            s->people.size(),s->working.size(),s->attention.size());
                return 0;
            }
            if (s && !s->connection.empty() && !s->online && s->epoch>0 && s->connection.find("failed")!=string::npos) break;
            std::this_thread::sleep_until(std::min(end,steady_clock::now()+milliseconds(40)));
        }
        std::fputs("Superadmin: no OpenCode snapshot. Check the service address, credentials and connection.\n",stderr);
        return 1;
    }
#ifdef SA_PORTABLE_LINUX
    if (!app.options.training) office::startLinuxUpdate();
#endif
    try { return play(*app.runtime,app.options); }
    catch (const std::exception &error) {
        TraceLog(LOG_WARNING,"Superadmin: %s",error.what());
        return 1;
    }
}

extern "C" int32_t sa_training(void *handle) {
    auto &app = *static_cast<App*>(handle);
    return app.options.training || !app.runtime;
}
extern "C" void sa_stop(void *handle) {
    if (auto &runtime = static_cast<App*>(handle)->runtime) runtime->stop();
}
extern "C" void sa_destroy(void *handle) { delete static_cast<App*>(handle); }
extern "C" int32_t sa_closing(void *handle) {
    auto &runtime = static_cast<App*>(handle)->runtime;
    return !runtime || runtime->closing();
}
extern "C" void sa_post(void *handle,const SaPacket *s) {
    auto &app = *static_cast<App*>(handle);
    if (app.runtime && !app.options.training) {
        app.runtime->post({copy(s->type),copy(s->id),copy(s->data),copy(s->arg),copy(s->extra),copy(s->option),
                           s->epoch,s->serial,s->code});
    }
}
extern "C" int32_t sa_take(void *handle,SaPacket *out,int32_t timeout) {
    auto &app = *static_cast<App*>(handle);
    if (!app.runtime || app.options.training) return -1;
    auto &c=app.command;
    int rc = app.runtime->take(c,timeout);
    if (rc>0) *out={borrow(c.type),borrow(c.id),borrow(c.data),borrow(c.arg),borrow(c.extra),borrow(c.option),
                    c.epoch,c.serial,c.code};
    return rc;
}
