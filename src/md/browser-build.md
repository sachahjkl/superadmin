# Browser build

Compile the native office and its workers together. Keep GLFW and WebGL 2 on the browser thread.
The page starts the game after it prepares storage and input. Browser callbacks supply each frame.
Raylib's web implementation of WindowShouldClose sleeps through Asyncify. The callback must skip it.

Start five pthread workers for the directory, floors, menu index, audio and network relay.
The workers share Wasm memory. The host must isolate the page across origins.
Use native Wasm exceptions and BigInt to preserve C++ errors and 64-bit IDs.
Export only the functions and memory views that the page needs. The generated script must work without eval.

Use the same artwork, fonts and source pins as the installed game. Preload the assets at fixed virtual paths.
Keep the Emscripten sysroot writable and separate from the Nix store. Both builds use the packaged compiler
configuration and build missing system libraries locally. Keep compiler caches, tests and intermediate files
outside the directory that the host serves.
Copy the launcher artwork into the public directory. A web server that confines reads to its
document root must not need links to the build machine's asset store.
