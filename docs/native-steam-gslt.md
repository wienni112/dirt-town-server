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
