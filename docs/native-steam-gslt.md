# Native Steam: optional persistent game-server account

Native transport is opt-in via `game/steam-native/enable` in the GGhuB layout.
The original anonymous login remains the default. To test a persistent identity:

1. Stop the instance. Back up the current `dist/steam_api64.dll` and save data.
2. Create a game server login token at https://steamcommunity.com/dev/managegameservers
   for Dirt Town (AppID `5275590`). Use one token per server instance.
3. Install the updated server shim in `dist/steam_api64.dll`; retain the existing
   Valve runtime in `game/steam-native/` and its `enable` marker.
4. Create `game/steam-native/gslt.txt`, containing only the token (ASCII text,
   optional trailing newline). Restrict access to server administrators and
   the container user; never commit, share or print the token. Do not include
   it in distributable archives. Backups containing it must remain private.
5. Start the server and run `status`. Expect `steam persistent (GSLT)` and a
   Steam-provided game-server ID. Restart and confirm that the ID is unchanged;
   then test joining with an unmodified Dirt Town client using that ID.

If the token file is absent, the shim uses `LogOnAnonymous` as before. If present
but invalid or rejected, it reports an error without silently switching identity.
To roll back, stop the server, remove the token file from its runtime location
(store securely if needed), and restart. Native saves stay in `serverdata-native`.

A persistent server identity does not create a Steam user lobby or enable Steam
friend invitations by itself. Share the server ID through chat for the in-game
Join field. The transport remains unadvertised; this change does not add a public
server browser or modify player clients. Real login and restart verification
require a live token and the running server, not just local unit tests.

## GGhuB operations test

The December 20 live test on WING02 authenticated with a manually issued GSLT;
the ID `85568392937193101` remained identical across a restart. No token is
included in the source or test package.

New supervisor: prints the first successful hosting status once on startup.
It also follows `game/dtserver.log` from the current end (no previous session
replay) and forwards new lines to the panel, including native transport
connect/disconnect events. The shim disables its own stdout echo under this
supervisor to avoid duplicates. Transport connection events are not evidence
that a player has fully entered the world. Stock-client names may be absent;
the log reports their Steam IDs instead.
`STEAM_GSLT` is passed to the game environment without including it in the launch
command; if nonempty it takes precedence over the manual file. Empty means
fall back to the existing manual file, then anonymous if no file exists. To use
anonymous mode intentionally, clear the variable and remove the manual file.
Panel admins and processes with access to the game container may access its
environment. Never treat a hidden Egg variable as a secure tenant boundary.

`DT_IDLE_FPS=0` disables dynamic pacing. For a test set it to `10`: after
30 seconds with no peers the active 30 FPS drops to 10. Pending connections
restore active FPS; `status` reports current, active and idle settings. This
also slows simulation time while the site is empty; it is not a real-time
simulation optimization. Compare CPU utilization over 2 minutes for each
setting and verify a stock client joins and plays at full speed. Do not enable
by default before this test succeeds.

`invite` prints shareable connection information, not a Steam invitation.
`workshop <published-file-id>` is a manual native UGC download diagnostic;
`workshop status` shows the result after Steam reports completion. It does not
load files, install a site, subscribe clients, or implement automatic mod sync.
Use a known public Dirt Town item for the first test. The actual Valve DLL
exports have been verified, but successful Workshop download is unverified.
Real invitations would require a Steam user-side lobby or Rich Presence; the
game-server GSLT alone has no user friends list. References:
https://partner.steamgames.com/doc/api/ISteamFriends
https://partner.steamgames.com/doc/api/ISteamMatchmaking
https://partner.steamgames.com/doc/api/ISteamUGC

## Authenticated Workshop downloader and cached mod installation

WING02's native GSLT download probe returned `Missing decryption key` and
`Access Denied` for Workshop item `3855705419`. The manually installed vehicle
mod was subsequently reported as loaded. The game itself has native session
mod distribution; a stock client without the mod must still be tested.

The new `deploy/linux/workshop_sync.py` uses a separate, unprivileged SteamCMD
profile with legitimately authorized access to Dirt Town. Never put Steam
passwords, Guard codes or SteamCMD account caches in a tenant container, Egg,
repo or mod export. Initialize the SteamCMD account interactively first, then:

```sh
python3 workshop_sync.py download --steamcmd "$HOME/steamcmd/steamcmd.sh" \
  --account YOUR_STEAM_LOGIN --output "$HOME/workshop-export" 3855705419
```

The script requires an explicit SteamCMD success message per item and a valid
root `mod.toml`; a failure stops export rather than silently using stale data.
Only export/install content that the account is authorized to access and whose
license allows the intended use. The tool does not bypass depot restrictions.

Copy only the exported item folders to `workshop-cache/` in the game instance,
or mount an administrator-maintained credential-free cache there read-only.
The third-party SteamCMD profile must not be accessible from the instance.
Set `DT_WORKSHOP_IDS=3855705419` and
`DT_WORKSHOP_SERVER_ID=85568392937193101` for this GSLT server. The supervisor
installs validated item directories before launching Wine, under the account
ID's `mods/` folder. This requires the updated `start.py` and `workshop_sync.py`
in `.gghub/`. With an empty ID list, existing manual mods remain unchanged.
When set, missing/invalid cache items abort startup rather than lose mods.
Replacing a selected item backs up the old directory in `mod-backups/`.
Unlisted mods are not removed automatically: deleting active content can break
saved vehicles/maps. Revalidate the Steam ID if replacing the GSLT.

The automated cache sync tests do not establish that a real authenticated
SteamCMD download works: that is the next live test. Full central scheduling
and tenant-specific authenticated cache delivery are not implemented yet.
