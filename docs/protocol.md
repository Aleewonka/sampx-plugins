# Protocol

Server to client goes through `SendClientMessage`. Each line starts with `#SX:` followed by
`>` (more parts coming) or `.` (last part), and the payload is split by `|`. The plugin catches
these in `CChat::AddMessage`, so they never show up in chat. The server only sends them after the
handshake, so players without the plugin never receive them.

Client to server is `/sx <payload>`. Pawn.RakNet intercepts it (ServerCommand RPC), so it never
reaches `OnPlayerCommandText`.

`sampx.inc` wraps all of this. You only need these notes if you're extending the plugin.

| Command | Arguments |
|---------|-----------|
| `ack` | protocol, asset url |
| `me` | player id (sent to Android clients after `ack`) |
| `ent` | entity hints for Android (`p,id,veh,x,y,z` / `v,id,model,x,y,z,engine` / `o,id,0,x,y,z`) |
| `file` | name, version, size |
| `model` | ped/veh/obj, carrier id, dff, txd |
| `vvar` / `vset` | name, model, dff, txd / vehicle id, name |
| `vdrive` | kind (`m`/`v`), target (model id or variant name), side (`0`=auto, `1`=lhd, `2`=rhd) |
| `wvar` / `wset` | name, model, dff, txd / player id, model, name (empty name resets, model -1 clears all) |
| `objanim` | model id, ifp, anim, loop |
| `tcyc` | file (empty restores the default) |
| `wsnd` / `wswap` | weapon id, file, range, volume / weapon id, as weapon id |
| `vsnd` / `vswap` | model id, file, range, volume, min pitch, max pitch, mute / model id, as model id |
| `sfx` / `sfxstop` | handle, file, w/p/v/o, target, x, y, z, range, volume, loop / handle |
| `fx` / `fxstop` | handle, name, w/p/v/o, target, x, y, z, duration ms / handle |
| `postfx` | nightvision, heathaze, grain, cctv, speedfx, darkness, radiosity, rain; 0/1/-1 |
| `shake` | force |
| `ifp` / `anim` / `animstop` | file / player id, ifp, anim, loop, partial, delta / player id |
| `ui+` / `ui=` / `ui-` | id, parent, type, props... / id, props... / id |
| `uifade` / `uiclear` / `uicursor` | id, alpha, ms / none / 0 or 1 |

UI properties: `ax ay` anchor (0..1), `px py` pivot (0..1), `x y` offset in dp (1080p base),
`w h` (1 or less is a fraction of the parent, above 1 is dp), `color hover fill` as RRGGBBAA,
`text font size align` (l/c/r), `shadow outline visible click value alpha parent txd tex`.
Element types are `panel`, `text`, `sprite`, `button` and `bar`.
