#include "bridge.h"
#include "device.hpp"
#include <android/input.h>
#include <android/log.h>
#include <android_native_app_glue.h>
#include <jni.h>
#include <array>
#include <atomic>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <utility>

extern "C" android_app *GetAndroidApp();

namespace {

using Handle = std::shared_ptr<void>;
std::mutex sessionLock;
std::weak_ptr<void> session;
jlong generation = 0;

// A worker can finish after the activity closes. Only its original mailbox can receive the result.
Handle mailbox(jlong id) {
    std::lock_guard lock(sessionLock);
    return generation == id ? session.lock() : nullptr;
}

// The native activity thread owns the JNI environment and the game window.
JNIEnv *env = nullptr;
jobject activity = nullptr;
jclass activityType = nullptr;
jmethodID editMethod = nullptr, copyMethod = nullptr, mouseMethod = nullptr, trainingMethod = nullptr;
std::mutex editLock;
std::atomic<jlong> editNumber = 0;
std::string editKey;
std::optional<std::string> editResult;
office::device::DraftCheck draftCurrent;
office::device::detail::TouchQueue samples;
bool inputCancelled = false, cancelFrame = false;
bool back = false, backFrame = false;
using office::device::detail::MouseInput;
static_assert(MouseInput::primary == AMOTION_EVENT_BUTTON_PRIMARY &&
              MouseInput::secondary == AMOTION_EVENT_BUTTON_SECONDARY &&
              MouseInput::tertiary == AMOTION_EVENT_BUTTON_TERTIARY &&
              MouseInput::side == AMOTION_EVENT_BUTTON_BACK);
MouseInput pointer;
bool captureRequested = false, menuPress = false, touchActive = false;
std::atomic<bool> captureLost = false;
int32_t (*raylibInput)(android_app *, AInputEvent *) = nullptr;
void (*raylibCommand)(android_app *, int32_t) = nullptr;

void filterCommand(android_app *app, int32_t command) {
    if (command == APP_CMD_LOST_FOCUS || command == APP_CMD_PAUSE || command == APP_CMD_TERM_WINDOW)
        inputCancelled = true;
    raylibCommand(app, command);
}

void mouseEvent(AInputEvent *event, bool relative) {
    const int action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    if (action == AMOTION_EVENT_ACTION_CANCEL) {
        pointer = {};
        if (menuPress) inputCancelled = true;
        menuPress = false;
        return;
    }
    if (relative != captureRequested || !AMotionEvent_getPointerCount(event)) return;
    if (action == AMOTION_EVENT_ACTION_SCROLL) {
        pointer.scroll(AMotionEvent_getAxisValue(event, AMOTION_EVENT_AXIS_VSCROLL, 0));
        return;
    }
    const unsigned buttons = AMotionEvent_getButtonState(event);
    if (relative) {
        const bool press = action == AMOTION_EVENT_ACTION_DOWN || action == AMOTION_EVENT_ACTION_BUTTON_PRESS;
        if (press || action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_BUTTON_RELEASE)
            pointer.buttons(buttons, press);
        // Button and scroll events repeat the coordinates of the associated motion.
        if (action == AMOTION_EVENT_ACTION_MOVE || action == AMOTION_EVENT_ACTION_DOWN ||
            action == AMOTION_EVENT_ACTION_UP) {
            for (size_t i = 0; i < AMotionEvent_getHistorySize(event); ++i)
                pointer.move(AMotionEvent_getHistoricalX(event, 0, i), AMotionEvent_getHistoricalY(event, 0, i));
            pointer.move(AMotionEvent_getX(event, 0), AMotionEvent_getY(event, 0));
        }
        return;
    }

    // Uncaptured clicks share the menu's tap and drag rules. Never mix them with a finger.
    const bool down = (buttons & MouseInput::primary) != 0;
    const bool moved = action == AMOTION_EVENT_ACTION_MOVE;
    if (!menuPress) {
        if (action != AMOTION_EVENT_ACTION_DOWN || !down || touchActive) return;
    } else if (down) {
        if (!moved) return;
    } else if (action != AMOTION_EVENT_ACTION_UP && action != AMOTION_EVENT_ACTION_BUTTON_RELEASE) {
        // A hover or lost button state cannot complete a menu action.
        inputCancelled = true;
        return;
    }
    menuPress = down;
    // Android finger IDs occupy 0 through 31.
    const office::TouchPoint point{32, {AMotionEvent_getX(event, 0), AMotionEvent_getY(event, 0)}};
    if (!down && !samples.push({&point, 1}, true)) inputCancelled = true;
    if (!samples.push({&point, size_t(down)}, moved)) inputCancelled = true;
}

int32_t filterInput(android_app *app, AInputEvent *event) {
    const int source = AInputEvent_getSource(event);
    const bool relative = (source & AINPUT_SOURCE_MOUSE_RELATIVE) == AINPUT_SOURCE_MOUSE_RELATIVE;
    if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_MOTION &&
        (relative || (source & AINPUT_SOURCE_MOUSE) == AINPUT_SOURCE_MOUSE)) {
        mouseEvent(event, relative);
        return 1;
    }
    if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_KEY && AKeyEvent_getKeyCode(event) == AKEYCODE_BACK) {
        // Android also synthesizes a Back key from the mouse side button.
        if (relative) return 1;
        if (AKeyEvent_getAction(event) == AKEY_EVENT_ACTION_DOWN && !AKeyEvent_getRepeatCount(event)) back = true;
        return 1;
    }
    const int32_t status = raylibInput(app, event);
    if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION ||
        !(AInputEvent_getSource(event) & AINPUT_SOURCE_CLASS_POINTER)) return status;
    const int action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    if (menuPress || action == AMOTION_EVENT_ACTION_CANCEL) {
        inputCancelled = true;
        return status;
    }
    if (action != AMOTION_EVENT_ACTION_DOWN && action != AMOTION_EVENT_ACTION_POINTER_DOWN &&
        action != AMOTION_EVENT_ACTION_UP && action != AMOTION_EVENT_ACTION_POINTER_UP &&
        action != AMOTION_EVENT_ACTION_MOVE) return status;
    if (action == AMOTION_EVENT_ACTION_DOWN) touchActive = true;
    if (!touchActive) return status;
    if (action == AMOTION_EVENT_ACTION_UP) touchActive = false;

    std::array<office::TouchPoint,16> points;
    // A lift can carry the final movement after raylib has already removed the finger.
    if (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_POINTER_UP) {
        const auto total = AMotionEvent_getPointerCount(event);
        if (total > points.size()) { inputCancelled = true; return status; }
        for (size_t i = 0; i < total; ++i)
            points[i] = {AMotionEvent_getPointerId(event, i), {AMotionEvent_getX(event, i), AMotionEvent_getY(event, i)}};
        if (!samples.push({points.data(),total}, true)) inputCancelled = true;
    }
    const int count = GetTouchPointCount();
    if (count < 0 || size_t(count) > points.size()) inputCancelled = true;
    else {
        for (int i = 0; i < count; ++i) points[i] = {GetTouchPointId(i), GetTouchPosition(i)};
        if (!samples.push({points.data(),size_t(count)}, action == AMOTION_EVENT_ACTION_MOVE)) inputCancelled = true;
    }
    return status;
}

// JNI strings use modified UTF-8. Preserve standard UTF-8, including non-BMP characters, and binary images.
jbyteArray bytes(JNIEnv *jni, SaText text) {
    auto value = jni->NewByteArray(jsize(text.size));
    if (value && text.size)
        jni->SetByteArrayRegion(value, 0, jsize(text.size), reinterpret_cast<const jbyte *>(text.data));
    return value;
}

jbyteArray bytes(const std::string &text) {
    return bytes(env, {text.data(), int64_t(text.size())});
}

std::string read(JNIEnv *jni, jbyteArray value) {
    if (!value) return {};
    jsize size = jni->GetArrayLength(value);
    std::string text(size, '\0');
    if (size) jni->GetByteArrayRegion(value, 0, size, reinterpret_cast<jbyte *>(text.data()));
    return text;
}

} // namespace

extern "C" JNIEXPORT jboolean JNICALL
Java_software_froment_superadmin_OfficeActivity_take(JNIEnv *jni, jclass, jlong key,
                                                    jobjectArray fields, jlongArray numbers, jint timeout) {
    auto handle = mailbox(key);
    SaPacket p{};
    if (!handle || sa_take(handle.get(), &p, timeout) != 1) return JNI_FALSE;
    const SaText strings[] = {p.type, p.id, p.data, p.arg, p.extra, p.option};
    for (jsize i = 0; i < 6; ++i) {
        auto item = bytes(jni, strings[i]);
        if (!item) return JNI_FALSE;
        jni->SetObjectArrayElement(fields, i, item);
        jni->DeleteLocalRef(item);
    }
    const jlong values[] = {p.epoch, p.serial, p.code};
    jni->SetLongArrayRegion(numbers, 0, 3, values);
    return JNI_TRUE;
}

extern "C" JNIEXPORT void JNICALL
Java_software_froment_superadmin_OfficeActivity_post(JNIEnv *jni, jclass, jlong key,
                                                    jobjectArray fields, jlongArray numbers) {
    auto handle = mailbox(key);
    if (!handle) return;
    std::array<std::string, 6> storage;
    SaPacket p{};
    SaText *strings[] = {&p.type, &p.id, &p.data, &p.arg, &p.extra, &p.option};
    for (jsize i = 0; i < 6; ++i) {
        auto item = static_cast<jbyteArray>(jni->GetObjectArrayElement(fields, i));
        if (!item) continue;
        storage[i] = read(jni, item);
        jni->DeleteLocalRef(item);
        *strings[i] = {storage[i].data(), int64_t(storage[i].size())};
    }
    jlong values[3];
    jni->GetLongArrayRegion(numbers, 0, 3, values);
    p.epoch = values[0];
    p.serial = values[1];
    p.code = values[2];
    sa_post(handle.get(), &p);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_software_froment_superadmin_OfficeActivity_draftCurrent(JNIEnv *, jclass, jlong id) {
    std::lock_guard lock(editLock);
    return id == editNumber && draftCurrent && draftCurrent();
}

extern "C" JNIEXPORT void JNICALL
Java_software_froment_superadmin_OfficeActivity_edited(JNIEnv *jni, jclass, jlong id, jbyteArray text) {
    std::lock_guard lock(editLock);
    if (id == editNumber && text) editResult = read(jni, text);
}

extern "C" JNIEXPORT void JNICALL
Java_software_froment_superadmin_OfficeActivity_mouseCaptureLost(JNIEnv *, jclass) {
    captureLost = true;
}

namespace office::device {

void enterTraining() {
    env->CallVoidMethod(activity, trainingMethod);
}

void windowReady(bool connect) {
    auto *app = GetAndroidApp();
    raylibInput = app->onInputEvent;
    app->onInputEvent = filterInput;
    raylibCommand = app->onAppCmd;
    app->onAppCmd = filterCommand;
    inputCancelled = true;
    back = false;
    captureRequested = false;
    // A fast rejection can close the activity. Raylib needs a surface before Android can destroy it.
    if (connect) {
        const auto start = env->GetMethodID(activityType, "connect", "(J)V");
        env->CallVoidMethod(activity, start, generation);
    }
}

static void resetPointers() {
    pointer = {};
    menuPress = touchActive = false;
    samples.clear();
}

void beginFrame() {
    cancelFrame = std::exchange(inputCancelled, false) || !IsWindowFocused();
    backFrame = std::exchange(back, false) && !cancelFrame;
    if (captureLost.exchange(false)) pointer = {};
    pointer.beginFrame();
    if (cancelFrame) resetPointers();
    else samples.beginFrame();
}

void desktopMouse(bool capture) {
    capture = capture && !cancelFrame;
    if (capture != captureRequested) {
        resetPointers();
        captureRequested = capture;
        env->CallVoidMethod(activity, mouseMethod, jboolean(capture));
    }
    if (capture) pointer.look(touches());
}

const Mouse &mouse() { return pointer.frame; }

std::span<const TouchPoint> touches() { return samples.points(); }
bool cancelled() { return cancelFrame; }
bool backPressed() { return backFrame; }

void cancelEdit() {
    std::lock_guard lock(editLock);
    ++editNumber;
    draftCurrent = {};
    editKey.clear();
    editResult.reset();
}

void edit(const std::string &key, const std::string &text, const std::string &hint, bool multiline, size_t limit,
          DraftCheck current) {
    cancelEdit();
    editKey = key;
    const bool recoverable = bool(current);
    {
        std::lock_guard lock(editLock);
        draftCurrent = std::move(current);
    }
    auto value = bytes(text);
    auto label = bytes(hint);
    env->CallVoidMethod(activity, editMethod, editNumber.load(), value, label,
                        jboolean(multiline), jlong(limit), jboolean(recoverable));
    env->DeleteLocalRef(value);
    env->DeleteLocalRef(label);
}

std::optional<std::string> takeEdit(const std::string &key) {
    if (editKey != key) return {};
    std::lock_guard lock(editLock);
    if (editResult && draftCurrent && !draftCurrent()) editResult.reset();
    return std::exchange(editResult, {});
}

void copy(const std::string &text) {
    auto value = bytes(text);
    env->CallVoidMethod(activity, copyMethod, value);
    env->DeleteLocalRef(value);
}

} // namespace office::device

int main(int, char **) {
    ANativeActivity *host = GetAndroidApp()->activity;
    if (host->vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return 1;
    activity = host->clazz;
    activityType = env->GetObjectClass(activity);
    // NativeActivity starts this thread inside super.onCreate, even during process restoration.
    auto configured = env->GetMethodID(activityType, "configured", "()Z");
    if (!env->CallBooleanMethod(activity, configured)) {
        env->DeleteLocalRef(activityType);
        host->vm->DetachCurrentThread();
        return 0;
    }
    editMethod = env->GetMethodID(activityType, "edit", "(J[B[BZJZ)V");
    copyMethod = env->GetMethodID(activityType, "copy", "([B)V");
    mouseMethod = env->GetMethodID(activityType, "desktopMouse", "(Z)V");
    trainingMethod = env->GetMethodID(activityType, "enterTraining", "()V");
    auto training = env->GetMethodID(activityType, "training", "()Z");
    auto close = env->GetMethodID(activityType, "disconnect", "()V");
    const bool offline = env->CallBooleanMethod(activity, training);
    setenv("XDG_STATE_HOME", host->internalDataPath, 1);
    const SaText option{"--training", 10};
    Handle handle(sa_create(&option, offline ? 1 : 0), sa_destroy);
    {
        std::lock_guard lock(sessionLock);
        ++generation;
        session = handle;
    }
    const int result = sa_run(handle.get());
    sa_stop(handle.get());
    {
        std::lock_guard lock(sessionLock);
        session.reset();
    }
    office::device::desktopMouse(false);
    office::device::cancelEdit();
    env->CallVoidMethod(activity, close);
    env->DeleteLocalRef(activityType);
    host->vm->DetachCurrentThread();
    return result;
}
