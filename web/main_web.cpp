#include "device.hpp"
#include "game.hpp"
#include "gamepad.hpp"
#include <emscripten.h>
#include <emscripten/atomic.h>
#include <atomic>
#include <cstddef>
#include <thread>

namespace office {
namespace {

// One producer (Fetch) and one consumer (the native relay). The browser thread never waits for space.
struct Mailbox {
    enum Status : int { Closed = -1, Empty, Full };
    std::atomic<int> state{Empty};
    uint32_t lengths[6]{};
    int64_t epoch, serial, code;
    char data[16*1024*1024];

    void close() {
        state = Closed;
        emscripten_atomic_notify(&state, EMSCRIPTEN_NOTIFY_ALL_WAITERS);
    }

    void receive(Runtime &runtime) {
        while (state != Closed) {
            emscripten_atomic_wait_u32(&state, Empty, ATOMICS_WAIT_DURATION_INFINITE);
            if (state != Full) continue;
            Packet packet;
            string *fields[]{&packet.type,&packet.id,&packet.data,&packet.arg,&packet.extra,&packet.option};
            size_t offset = 0;
            for (size_t i = 0; i < std::size(fields); ++i) {
                if (lengths[i] > sizeof(data)-offset) {
                    close();
                    runtime.post({"offline", {}, "An OpenCode message exceeded the office limit.", {}, {}, {}, epoch});
                    return;
                }
                fields[i]->assign(data+offset, lengths[i]);
                offset += lengths[i];
            }
            packet.epoch = epoch;
            packet.serial = serial;
            packet.code = code;
            int expected = Full;
            if (!state.compare_exchange_strong(expected, Empty)) return;
            emscripten_atomic_notify(&state, 1);
            runtime.post(std::move(packet));
        }
    }
};
static_assert(offsetof(Mailbox, lengths) == 4 && offsetof(Mailbox, epoch) == 32 && offsetof(Mailbox, data) == 56);

// A fresh page owns one game. The tab releases Wasm memory after the final IndexedDB write.
std::unique_ptr<Runtime> runtime;
std::unique_ptr<Game> game;
std::unique_ptr<Mailbox> inbox;
bool coarse = false, live = false;
bool cancelNext = false, cancelFrame = false, backNext = false, backFrame = false;
device::detail::TouchQueue touches;
device::detail::MouseInput pointer;
uint32_t editNumber = 0;
string editKey;
std::optional<string> draft;
bool editing = false;
device::DraftCheck draftCurrent;
size_t editLimit = 0;
enum Screen { Ended, Loading, MenuOpen, Desktop, Touch, Saving };
int screen = Loading;
double nextFrame = 0;

void disconnect() {
    if (!live) return;
    live = false;
    inbox->close();
    EM_ASM({ Module['office'].disconnect(); });
}

void commands() {
    if (!live) return;
    for (int i=0; i<8; ++i) {
        Packet p;
        const int taken=runtime->take(p,0);
        if (taken<0) disconnect();
        if (taken<=0) break;
        EM_ASM({
            Module['office'].command({
                type: UTF8ToString($0), id: UTF8ToString($1), data: UTF8ToString($2),
                arg: UTF8ToString($3), extra: UTF8ToString($4), option: UTF8ToString($5),
                epoch: $6, serial: $7, code: $8
            });
        }, p.type.c_str(),p.id.c_str(),p.data.c_str(),p.arg.c_str(),p.extra.c_str(),p.option.c_str(),
           double(p.epoch),double(p.serial),double(p.code));
    }
}

void report(const char *reason) {
    disconnect();
    if (runtime) runtime->stop();
    EM_ASM({ Module['office'].error(UTF8ToString($0)); }, reason);
}

} // namespace

PadSamples readGamepads() {
    PadSamples samples{};
    static_assert(sizeof(PadSample) == 32 && offsetof(PadSample, id) == 0 &&
                  offsetof(PadSample, left) == 4 && offsetof(PadSample, right) == 12 &&
                  offsetof(PadSample, lt) == 20 && offsetof(PadSample, rt) == 24 &&
                  offsetof(PadSample, buttons) == 28);
    EM_ASM({
        const samples = Module['office']['gamepads']();
        for (let i = 0; i < samples.length; ++i) {
            const pad = samples[i];
            if (!pad) continue;
            const at = ($0 >>> 2) + 8*i;
            HEAP32[at] = pad.id;
            HEAPF32[at+1] = pad.axes[0];
            HEAPF32[at+2] = pad.axes[1];
            HEAPF32[at+3] = pad.axes[2];
            HEAPF32[at+4] = pad.axes[3];
            HEAPF32[at+5] = pad.lt;
            HEAPF32[at+6] = pad.rt;
            HEAPU32[at+7] = pad.buttons;
        }
    }, samples.data());
    return samples;
}

namespace web {
bool coarsePointer() { return coarse; }
}

namespace device {
const Mouse &mouse() { return pointer.frame; }
std::span<const TouchPoint> touches() { return office::touches.points(); }
bool cancelled() { return cancelFrame; }
bool backPressed() { return backFrame; }
void beginFrame() {
    cancelFrame=std::exchange(cancelNext,false);
    backFrame=std::exchange(backNext,false);
    if (cancelFrame) {
        pointer={};
        office::touches.clear();
    }
    pointer.beginFrame();
    office::touches.beginFrame();
    if (pointer.frame.back && screen == MenuOpen) backFrame=true;
}
void cancelEdit() {
    ++editNumber;
    if (editing) EM_ASM({ Module['office'].cancelEdit(); });
    editing=false;
    draftCurrent={};
    editKey.clear();
    draft.reset();
}
void edit(const string &key,const string &text,const string &hint,bool multiline,size_t limit,DraftCheck current) {
    cancelEdit();
    draftCurrent=std::move(current);
    editing=true;
    editLimit=limit;
    editKey=key;
    EM_ASM({
        Module['office'].edit($0, UTF8ToString($1), UTF8ToString($2), !!$3, $4, !!$5);
    }, editNumber,text.c_str(),hint.c_str(),int(multiline),limit,int(bool(draftCurrent)));
}
std::optional<string> takeEdit(const string &key) {
    if (editKey!=key) return {};
    if (draft && draftCurrent && !draftCurrent()) draft.reset();
    return std::exchange(draft,{});
}
void copy(const string &text) {
    EM_ASM({ Module['office'].copy(UTF8ToString($0)); },text.c_str());
}
} // namespace device

int Game::browserFrame(bool controls) {
    // A controller can enter play directly from the lobby without locking the pointer.
    if (controls && !captured && screen==Desktop)
        padHints=EM_ASM_INT({ return +!document.pointerLockElement; });
    if (!quit && !runFrame(controls || arranging)) {
        cursor(false);
        menu.close();
        finish();
        service->stop();
        disconnect();
    }
    if (quit) return builder.flushed() && service->stopped() && runtime->stopped() ? Ended : Saving;
    if (menu.page()!=Page::Closed || arranging) return MenuOpen;
    if (!floor || !renderer || arriving) return Loading;
    return prefs.touchLayout() ? Touch : Desktop;
}

extern "C" {

int sa_web_start(int training,int audio,int width,int height,int preferTouch) {
    if (runtime || width<=0 || height<=0) return 0;
    try {
        coarse=preferTouch;
        Options options;
        options.audio=audio;
        options.training=training;
        if (training) options.session="ses_training01";
        SetTraceLogLevel(LOG_WARNING);
        SetConfigFlags(FLAG_WINDOW_ALWAYS_RUN);
        InitWindow(width,height,"SUPERADMIN · Froment Software");
        if (!IsWindowReady()) throw std::runtime_error("Cannot initialize WebGL 2.");
        SetExitKey(KEY_NULL);
        runtime=std::make_unique<Runtime>(options);
        game=std::make_unique<Game>(*runtime,options);
        if (!training) {
            inbox=std::make_unique_for_overwrite<Mailbox>();
            std::thread([] { inbox->receive(*runtime); }).detach();
            live=true;
        }
        return 1;
    } catch (const std::exception &error) {
        report(error.what());
        return 0;
    }
}

EMSCRIPTEN_KEEPALIVE void *sa_web_inbox() { return inbox.get(); }

EMSCRIPTEN_KEEPALIVE void sa_web_disconnected() {
    if (!live) return;
    disconnect();
    runtime->post({"offline",{},"The connection worker stopped. Open training or relaunch Superadmin.",
                   {},{},{},INT64_MAX});
}

int sa_web_frame(double now) {
    if (!game) return Ended;
    try {
        commands();
        if (now+.4<nextFrame) return screen;
        const int limit=game->frameRate();
        if (limit>0) {
            const double interval=1000./limit;
            nextFrame=std::max(nextFrame+interval,now+.25*interval);
        } else nextFrame=now;
        const bool controls=EM_ASM_INT({ return +Module['office']['beginInput'](); });
        screen=game->browserFrame(controls);
        if (editing && draftCurrent && !draftCurrent()) device::cancelEdit();
        return screen;
    } catch (const std::exception &error) {
        report(error.what());
        return -1;
    }
}

void sa_web_resize(int width,int height,int preferTouch) {
    if (!game || width<=0 || height<=0) return;
    if (coarse!=bool(preferTouch) || width!=GetScreenWidth() || height!=GetScreenHeight()) {
        coarse=preferTouch;
        cancelNext=true;
        if (width!=GetScreenWidth() || height!=GetScreenHeight()) SetWindowSize(width,height);
    }
}

void sa_web_touch(int count,int motion,const float *points) {
    std::array<TouchPoint,16> sample;
    if (count<0 || size_t(count)>sample.size()) { cancelNext=true; return; }
    for (int i=0;i<count;++i) {
        sample[i]={int(points[i*3]),{points[i*3+1],points[i*3+2]}};
    }
    if (!touches.push({sample.data(),size_t(count)},motion!=0)) cancelNext=true;
}

void sa_web_mouse(int buttons,int down,float dx,float dy,float wheel) {
    pointer.buttons(buttons,down!=0);
    pointer.move(dx,dy);
    pointer.scroll(wheel);
}

void sa_web_cancel(int back) {
    cancelNext=true;
    backNext|=back!=0;
}

EMSCRIPTEN_KEEPALIVE int sa_web_draft_current(uint32_t number) {
    return editing && number==editNumber && draftCurrent && draftCurrent();
}

void sa_web_edit(uint32_t number,const char *result,size_t length) {
    if (!editing || number!=editNumber) return;
    if (result && length<=editLimit) draft.emplace(result,length);
    editing=false;
    cancelNext=true;
}
} // extern "C"
} // namespace office

int main() { return 0; }
