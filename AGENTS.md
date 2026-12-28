# Superadmin

Superadmin is a first-person office for running OpenCode sessions. Follow the design in `src/md/README.md`.
Target Linux x86-64 on Wayland and X11, Apple silicon, Android on ARM64 and x86-64, and WebGL 2 with shared memory.
Use Formula for the Linux OpenCode client and project tool. Keep platform code in `desktop/`, `macos/`, `android/` or `web/`.
Use raylib and Jolt in the native scene. The optional OpenCode extension runs inside the existing server.

## Development

- Treat the repository, CI artifacts and Nix outputs as public. Use the host's normal cache settings.
- Include only the finished artwork. Keep original photographs, session data, credentials and signing keys out of build inputs.
- Publish signed updates from workhorse over Tailscale. Keep the hosted office behind its own login.
- Enter `nix develop --accept-flake-config`. Run `./build.sh` to build the Formula tool and the game.
- Use `./build/admintool test` for fast tests and `./build/admintool check` before delivery.
- Run graphics tests only on isolated, headless displays. Use an isolated service for mutation tests.
- Never send test prompts to a user's sessions. Do not copy transcript data into fixtures or captures.
- Keep disk access, protocol work, indexing, asset preparation and network calls off the interface thread.
  Bind actions to the server and session ID. Never reuse an action after a disconnect.
- Keep the world original. Author models, textures, sounds and signs here or record their source and licence.
- Add platform suffixes to system code. Write comments and commits in English. Use no generated attribution.
- A contributor owns only their assigned files. Do not stage other contributors' work.

## Changelog

Use Keep a Changelog and semantic versions. Never edit `CHANGELOG.md` by hand after creation.
Add a fragment in `changelog.d/` for every visible change. See its `README.md`. The release tool assembles the fragments.

## Roadmap

Keep the plain Markdown sections `Now`, `Next` and `Later` in `ROADMAP.md`, in that order. Use no dates.
Start each item with a bold summary. Explain its benefit in one or two sentences and link the intent if available.
Remove completed work with its fragment. Keep work that spans several programs in Trame's roadmap.

## Intent

Follow https://srcmd.org. Read `src/md/README.md` first. Record design decisions before changing the implementation.
Keep the file index current. Put user instructions in `README.md`.
