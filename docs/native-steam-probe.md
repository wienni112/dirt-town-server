# Native Steam connectivity experiment (not a production server)
 
This opt-in stand-alone diagnostic tests an anonymous Steam GameServer login for Dirt Town app ID 5275590 using the original Steamworks runtime. It does not create a lobby, host gameplay, distribute Valve DLLs, publish a server listing, or use player credentials. It does not replace the existing shim.
 
Build with `build.ps1 -Config Release`; the executable is `build/dt_steam_probe.exe`. Run with a full path to the original (unmodified) game-owned `steam_api64.dll` and an optional timeout in seconds (5–180, default 45). Use a separate directory and Wine prefix on Linux, and the Steamworks dedicated-server redistributable runtime (SteamCMD app 1007). Do not put proprietary DLLs in this Git repository.
 
Example inside a disposable Wine container with the original Steam API and matching Steamworks runtime available in the probe directory:
 
```sh
cd /home/container/steam-probe
WINEPREFIX=/home/container/steam-probe/prefix xvfb-run -a wine ./dt_steam_probe.exe 'Z:\home\container\steam-probe\steam_api64.dll' 90
```
 
The test must establish an anonymous game-server ID (account type 4), current networking authentication, and a nonzero P2P listen handle before it reports PASS. Even PASS does not demonstrate a game join or lobby, or prove that this title supports anonymous native hosting. Lobby creation uses a separate Steam matchmaking interface and might require a licensed host account. 
 
Local Windows test with original Dirt Town build 27366926: compilation and Steam API initialization passed, anonymous logon requested, then SteamServerConnectFailure result 3 (NoConnection), timeout. This is inconclusive about publisher/backend support. Run on a real network-enabled node before building the native game integration.
 
Official references: https://partner.steamgames.com/doc/api/steam_gameserver and https://partner.steamgames.com/doc/api/ISteamNetworkingSockets.

## GGH-WING02 result

The first probe succeeded under Wine 11 on GGH-WING02: anonymous account type 4, authentication availability 100, P2P listen handle 65536. The assigned ID is ephemeral and the probe exited after testing. Steam teardown emitted assertions and X shutdown messages; no live game was changed.

The follow-up probe has an optional third positional argument (listenSeconds, 0 to 300). For example pass 90 180 after the original DLL path. It pumps callbacks, accepts a native incoming peer, reports CONNECTED, then closes it deliberately because the probe has no game protocol. Use the freshly printed Steam ID in the original Dirt Town Join field with dtclient disabled. A successful transport test is not a successful gameplay join. The absence of a connection is inconclusive; the native client may reject this identity or network route. No lobby is created.
