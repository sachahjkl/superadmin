#pragma once

#include <emscripten/html5.h>

// Superadmin owns Gamepad API sampling. Raylib 6.2 has no web gamepad switch.
#define emscripten_sample_gamepad_data() EMSCRIPTEN_RESULT_NOT_SUPPORTED
#define emscripten_get_num_gamepads() 0
#define emscripten_get_gamepad_status(index, state) EMSCRIPTEN_RESULT_NOT_SUPPORTED

// Keep the callback reference without registering it in the browser.
#undef emscripten_set_gamepadconnected_callback
#undef emscripten_set_gamepaddisconnected_callback
#define emscripten_set_gamepadconnected_callback(data, capture, callback) ((void)(callback))
#define emscripten_set_gamepaddisconnected_callback(data, capture, callback) ((void)(callback))
