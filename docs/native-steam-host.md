# Native Steam transport — experimental game-host test

The GGH-WING02 probe proved anonymous Steam login, authenticated P2P listen and an inbound connection from an unmodified Dirt Town client. It deliberately closed the transport after the Connected state. This branch now offers an opt-in game-host experiment on the same native transport; a full gameplay join has not yet been verified.

Stop the test game first. Keep a backup of the existing dist shim. Deploy the branch's new steam_api64.dll to dist/ and create game/steam-native/ containing the operator's original steam_api64.dll renamed steam_api64_native.dll, plus compatible steamclient64.dll, tier0_s64.dll and vstdlib_s64.dll. None of the Valve or game runtime binaries belong in this repository. A regular file game/steam-native/enable turns on the native transport. Without it the existing GNS transport is used.

On startup the native mode uses Steam GameServer API with LogOnAnonymous, authentication mode 2, no public server advertisement, P2P listener and real anonymous Steam ID. It fails instead of falling back silently if native login/authentication fails. Join using the current ID reported by status on an unmodified game. The existing fake lobby is still local only: a real Steam lobby, Workshop, friends-list invites and persistent ID have NOT been implemented. 

Data is isolated under game/serverdata-native/ to preserve the existing serverdata/ world. Because the game may derive a save directory from the anonymous account's changing ID, this experiment does not guarantee persistence across restarts. Stop, remove/rename enable, and restore the old dist shim to roll back. The normal GNS DLLs remain in dist/.

Local MSVC Release compilation passed; all existing unit tests passed; the game binary's 90 Steam imports were present in the new shim (prior to a final DLL-search-directory-only change). No live integration test yet. The stand-alone transport probe result is documented in native-steam-probe.md.
