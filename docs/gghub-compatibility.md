# GGhuB compatibility branch

This branch starts from EvanTrow/dirt-town-server 0.5.0. Server compatibility changes are taken from Thodde26's [PR #9](https://github.com/EvanTrow/dirt-town-server/pull/9) (head 17ad9e93a7e6c5e879ef22d07fed8e233955f8c3), excluding unrelated client toast changes. Original contributors and GPLv3 licensing are retained.

Target: Steam public build 27366926. Other builds must be checked before deploying. The added Steam UGC exports are compatibility stubs only; they do not yet implement Workshop downloads or subscriptions.

Run `./build.ps1 -Config Release` on Windows with MSVC, CMake and Ninja. The workflow builds and tests both shims. Use `steam_api64.dll` in the server's `dist/` directory, retaining the existing patched GameNetworkingSockets runtime and dependencies. Use `version.dll` beside the player's game executable. The artifact is an update for an existing installation, not a complete dist bundle.

Before promoting to production, back up the existing server DLL and test startup, host initialization, client join, save/restart, and headless rendering on the target build. The native Workshop download and multiplayer sync work is separate from this compatibility patch.
