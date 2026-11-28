# Session messages, version 0.2 (PROPOSED)

How Ready Player-2 launchers on different PCs form one play session (launcher step L3a; master design section 5,
phase 1: no central server, the host's launcher runs the session; joining by the host's IP address, DECIDED by the
owner, November 24, 2026). The bridge (`bridge.md`) links the games on one PC to their launcher; this links launchers.

## Connection

- The host's launcher listens on **TCP port 47683** on every network address of its PC, but only while it hosts
  (HOST on the Find World screen). Windows asks once whether to allow it through the firewall.
- A joining launcher opens a WebSocket to `ws://<host address>:47683/session` and sends `join` first.
- Text frames, one JSON object each, like the bridge. The session ends when the host stops hosting or closes its
  launcher; a joiner leaves by closing its connection.
- Trust (master design section 5): no accounts and no anti-cheat; a host trusts what joiners say about themselves.

## Messages

| type | direction | fields | meaning |
| --- | --- | --- | --- |
| `join` | joiner to host | `name` (the player's name), `character` (`dragonborn` or `steve`), `launcher_version`, `protocol` (`"0.2"`) | "Let me into your session." |
| `session` | host to joiners | `host` (the host's name), `host_world` (since 0.2: the game the host is in now, `skyrim` or `minecraft`, empty before the host plays), `players` (list of `{name, character}`, host first), `worlds` (list of `{game, address, open}`) | The session as it is now; sent after `join` and whenever it changes. When `host_world` changes, every joiner follows the host there (launcher L4b; sessions follow the host, DECIDED, owner, November 25, 2026) |
| `refused` | host to joiner | `text` | The host does not accept the join (for example a different protocol version); the host then closes the connection |

`worlds`: one entry per world the session offers. `address` is `ip:port` as the joiner reaches it (the host uses the
address the joiner connected to), `open` says whether its server runs now.
- Skyrim: the host's Skyrim Together server, port 10578 (its default, `STServer.ini`). Open while that server runs.
- Minecraft: the host's world opened to the network by our mod (L3c; bridge messages `share` and `shared`), port 25565.
  Open while the host is in a world and our mod reports it open. A joiner's launcher starts Minecraft with
  `--quickPlayMultiplayer <address>` (and `--username <the player's name>` in the development setup) when it is open; when
  it is closed, the joiner's Minecraft opens their own world, unshared.

## Example

```
joiner: {"type":"join","name":"Sam","character":"steve","launcher_version":"0.7.0","protocol":"0.2"}
host:   {"type":"session","host":"Lightsong","host_world":"skyrim","players":[{"name":"Lightsong","character":"dragonborn"},{"name":"Sam","character":"steve"}],
         "worlds":[{"game":"skyrim","address":"192.168.1.20:10578","open":true},{"game":"minecraft","address":"192.168.1.20:25565","open":false}]}
```
