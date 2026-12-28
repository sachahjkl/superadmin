# macOS

Use the native game and the same [packet boundary](transport.md) as the other clients. The Formula
compiler has no Darwin target. Use AppKit for launch and JavaScriptCore for the shared
[connection worker](browser-transport.md). Use a private, ephemeral URL session for the transport.
Keep all request, event and packet processing on workers. A launch in training needs no OpenCode server.

A Finder launch offers the server address, a secure password field and the training office. Retain
only successful addresses. Never put a password on a command line or in the game. Keep `--training`,
`--check-service`, `--url`, `--session` and `--version` available without the launch panel.
The app bundle carries its artwork, fonts and worker. Use [Sparkle](updates.md) for signed updates over Tailscale.

Set up the Apple compilers in the top-level desktop project. Both native dependencies and the
launcher need the Objective-C build rules. CMake does not pass new language rules back into
subdirectories that it already configured.
