# Signed updates

The source, GitHub Actions artifacts and Nix build outputs are public. The owner approved the
finished portrait and hand cutouts for distribution with the game. Keep the original photographs,
player data, access tokens, signing keys and service passwords out of Git and all build inputs.
No update request uses an OpenCode origin or sends information about a session.

Let each builder use its configured Nix cache. Workhorse uploads public outputs through its
post-build hook. The workflow needs no cache credentials. Access to the hosted office and the
signed update channel remains separate from access to the code and build outputs.

Use the successful master build number as the update sequence, offset by four to preserve the first
local APK versions. All three builds share the same sequence. A retry of one run keeps its number.
Release only a complete set. Store immutable downloads under their number. Publish the channel last.
The workhorse publisher checks the upstream run and signs on the host. Neither signing key goes to CI.
Serve the channel over the existing Tailscale HTTPS service. An unreachable channel must never prevent play.

## Release identity

Keep the semantic version in one source. It identifies the user-visible changes across all targets.
The build number orders installations, including rebuilds of the same version. Never reset it at a version boundary.
Assemble each version from its own changelog fragments. A tag names the exact source that passed the push workflow.
Keep the changelog and public verification key readable without opening the office or connecting to OpenCode.

Minisign 2 authenticates the exact numbered downloads, changelog and channel manifest.
Use Formula's standard library and an independent signing key kept only on workhorse. Bind the file name,
version, build and target in the trusted comment. Verify the signed bytes before publication.
The release manifest binds the version to the size and digest of each file, including the changelog.
The publisher must take the version and changelog from the verified revision. A stale service cannot choose them.
Keep the platform trust checks: the original Android certificate, the Sparkle enclosure signature and
the detached Ed25519 signature read by installed Linux clients. A discrepancy leaves the previous release active.
Publish the manifest last. Keep the numbered manifest and signatures available for offline verification.

The channel is `https://workhorse.panthera-python.ts.net/superadmin-updates/`. `latest.json` gives the
integer `build` and an object for each target: `android`, `linux` and `macos`. Each gives `size` in bytes
and a lowercase hex `sha256`. A URL consists of the channel, the decimal build, a slash and the fixed
filename. Ignore server-supplied URLs. Reject redirects. `latest.json.sig` is a detached, raw Ed25519
signature over the exact JSON bytes.

## Build and publication

A Linux builder prepares one set of sources from the flake lock. It also prepares the office
artwork, three fonts, the Mac worker bundle and the Linux Formula object. Build each desktop
client on its target system. Use the same CMake targets for the embedded files and physics.
Link the Linux release against the runner's GNU C library. Keep its update verifier and C++
runtime in the executable. Check the ELF dependencies before uploading.

A user service on workhorse reads GitHub through the host's GitHub CLI. Repository visibility
can change without changing who owns a build. Match the repository ID and full name and reject
forks. Accept only the build workflow for a successful push of the current master commit.
Pull request builds never authorize a signature, even if they produce the same file names.
Upload the three files directly with the GitHub artifact action. Check their sizes and hashes
against the records for that run. Never unpack a workflow archive or execute an artifact on the
signing host as part of publication. A missing, ambiguous or incomplete set leaves the old
channel active. Publish a retry only if it preserves every byte of the numbered downloads.

## Download progress

Use the payload size in the channel manifest as the total. Show progress from the bytes that arrive.
A full bar means all bytes arrived. Verification and installation have separate states. On Android,
keep cancellation available until the installer takes control. Keep the retry action visible after a failure.

Only the transfer worker measures bytes. Publish bounded progress updates to the interface. An old callback
must not change the state of a later attempt. Keep the office usable during an automatic desktop download.
In a desktop menu, use the margin above the window for one line of progress. The status of the server
and the controls that select an execution must stay visible. During play, keep the bar clear of touch controls.
The command line can report the same stages while the caller waits. Sparkle owns the Mac installation UI.

## Android

Check the channel off the launcher thread. Offer an update only for a newer build. Keep sign-in and
training available. Download `Superadmin.apk` to private storage. Check its length, digest, package,
version and signing certificate against the running app. Use Android's installer and preserve the
existing package name. The player approves installation. A failure leaves the old app and profiles intact.

## Desktop

The Linux download is one self-contained executable named `superadmin-linux-x86_64`. Embed the fonts
and office artwork so an update cannot mix old assets with new code. A worker checks the signed channel,
validates the download and replaces the same user's executable atomically. The next launch runs the
new build. Never modify a store path. Nix manages store installations.

The NixOS launcher supplies graphics, audio and speech tools to a portable download under the player's
persistent `.local/bin` directory. Keep the executable outside the Nix store so that the normal signed update works.
Scope the library path to this process. A headless host can use Mesa. A desktop keeps its own drivers.
The full Nix build remains immutable and independent of the update channel.

On Apple silicon, ship `Superadmin-macos-arm64.zip` with a native application. Sparkle consumes the
signed appcast enclosures. Let the player finish an office visit before a restart. No client needs
access to the GitHub API.
