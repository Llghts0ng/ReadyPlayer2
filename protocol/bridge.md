# Bridge messages, version 0.2

*Status: JSON format DECIDED (owner, November 14, 2026); message set PROPOSED (master design section 12, steps 3 and 4; transport in 4.6).
Version 0.2 adds `pid` to `hello` and the `portal` and `trip` messages (step 4a). Machine-checkable version:
[bridge.schema.json](bridge.schema.json).*

The **bridge** is how the game adapters on one PC talk to each other: each adapter connects to the
local hub, and the hub passes messages between them. Games never talk to each other directly, so a
new game needs one adapter, not one link per pair of games (master design 4.13).

## Connection

- The hub listens on `ws://127.0.0.1:47682/bridge` (a WebSocket: a two-way connection that stays
  open). Only this PC can connect. The port number is a project choice; whether another program
  already uses it is UNVERIFIED.
- Each message is one JSON text frame.
- An adapter connects when its game starts and keeps trying again every few seconds if the hub is not
  running, so the games and the hub can start in any order.
- The first message an adapter sends is `hello`. The hub answers with `welcome`.

**Why JSON here, not Protobuf (DECIDED):** these messages stay on one PC, are few, and are small. JSON
needs no generated code in the three languages involved (C#, Java, C++) and the hub's log can be read
as is. Protobuf stays planned for the hub-to-Nexus link (4.6), where size and speed matter. The
message shapes below carry over to Protobuf unchanged if the bridge switches later.

## Envelope

Every message has a `type`. Most also have:

| Field | Meaning |
| --- | --- |
| `to` | the game that should receive it (`minecraft`, `skyrim`), or `all`. Leave out for messages to the hub |
| `from` | the sender's game. The hub fills it in when passing a message on; adapters do not set it |

Game names are lowercase and stable: `minecraft`, `skyrim`. A game can connect once at a time; a
second connection with the same name replaces the first.

## Message types

| Type | Direction | Fields | Meaning |
| --- | --- | --- | --- |
| `hello` | adapter to hub | `game`, `adapter_version`, `protocol` (`"0.2"`), `pid` (the game's process id, optional) | "This is the Skyrim adapter, version 0.8." The hub uses `pid` to find the game's window |
| `portal` | adapter to hub | `destination` (a game) | The player walked into a portal leading to that game; the hub runs the trip (below) |
| `trip` | hub to a game | `leg`: `arrive` or `depart`; `other` (the game on the other end); `character` (since launcher L2c: `dragonborn` or `steve`, who travels; optional) | Arrive: get the character ready to play. Depart: send the character to the safe home. With `character`, Skyrim also takes the Dragonborn onto Minecraft's terrain when he leaves (as J does) and shows Steve when he arrives (as Y does) |
| `welcome` | hub to adapter | `hub_version`, `peers` (list of games already connected) | The hub accepted the connection |
| `start` | hub to adapter | Skyrim: `save` (a save name without `.ess`), or (launcher L4b-4) `visitor` (a save name) and `cell`: make Steve's hidden visitor character first (a new game started in that cell with the console's `coc`, no opening; named "RP2 Visitor"; saved under that name; then `visitor_saved` with `save`); Minecraft (since launcher L4b-2): `world` (a world folder) and `name` (the name shown) | Launcher L2b: how to start, sent right after `welcome` when the launcher picked a save. Skyrim loads it once its main menu is up. Minecraft usually gets its world as a start option instead (quick-play); `start` with `world` opens that world at the title screen and **makes it first if it does not exist** (survival, normal, random seed: the Dragonborn's own world, made on his first trip) |
| `ready` | adapter to hub | none | Launcher L2b: the player is in the world and can move (`launcher-adapter.md`, section 4). Sent once per world loaded |
| `traveller` | hub to adapters | `character`: `dragonborn`, `steve` or null | Launcher L2c: who travels, sent right after `welcome` and whenever the player picks a character, so a game prepares the traveller's body before any world opens (Minecraft: with the Dragonborn, its player wears his body from the moment a world opens, and `ready` waits for it) |
| `join` | hub to Minecraft | `address` (`ip:port`) | Launcher L4b-3: leave the world Minecraft is in (saved, as "Save and Quit") and join the session host's world there, so a joiner follows the host without closing Minecraft. The launcher then waits for `ready` before the trip |
| `share` | hub to Minecraft | `port`: a number, 0 when not hosting | Launcher L3c: while the launcher hosts a session, Minecraft opens the world the player is in to the network on that port (Minecraft's own Open to LAN; no command rights for guests; no account check in the development setup only). Sent right after `welcome` and whenever hosting starts or stops; 0 closes a world our mod opened |
| `shared` | Minecraft to hub | `port`, `open` (true or false) | Launcher L3c: the world is open to the session (or not any more); sent whenever that changes and again after each new hub connection. The host's launcher passes it on to joiners as the session's Minecraft world `open` |
| `peer` | hub to adapters | `game`, `connected` (true or false) | Another game connected or disconnected |
| `notice` | any to any | `text` | Show this short text to the player (a test and status message) |
| `travel` | any to a game | `direction`: `away` or `back` | Send the character to the safe home (4.11), or bring them back to where they were |
| `travel_state` | game to all | `state`: `away` or `home` | The character's state changed (also sent right after `hello`) |
| `background` | any to a game | `on` (true or false) | Turn the game's background mode on or off (4.11) |
| `error` | hub to adapter | `text` | The hub could not handle a message (for example, the target game is not connected) |

Unknown types and unknown fields are ignored (and logged), so newer adapters can talk to older ones.

**Skyrim and `background`:** in version 0.1, Skyrim's background mode follows the window on its own
(on whenever Skyrim is not the front window), so the Skyrim adapter only logs this message.

## Trips (version 0.2, PROPOSED)

A trip moves the player from the game in front to another game on this PC:

1. The game the player is leaving is in front, so it calls Windows' `AllowSetForegroundWindow`
   (Windows only lets another program take the front with the front program's permission), then
   sends `portal`.
2. The hub sends `trip` with `leg: arrive` to the destination first, then `leg: depart` to the game
   being left. Each adapter decides how: Minecraft turns background mode off or on; Skyrim brings the
   character back from the holding cell or sends them there. Arriving when already home, or departing
   when already away, does nothing.
3. Half a second later (so Minecraft is in background mode before it loses focus and cannot pause a
   single-player world), the hub brings the destination's window to the front. The other game stays behind it, not minimized
   (restoring a minimized borderless Skyrim left the Windows mouse pointer showing over the game).
   If the permission from step 1 is missing, the hub tries the usual workaround (a simulated Alt key).

One trip runs at a time. A portal to a game that is not connected gets an `error` back.

## Example

```json
{"type":"hello","game":"skyrim","adapter_version":"0.8.0","protocol":"0.2","pid":12345}
{"type":"welcome","hub_version":"0.1.0","peers":["minecraft"]}
{"type":"travel","to":"skyrim","direction":"away"}
{"type":"travel_state","from":"skyrim","to":"all","state":"away"}
```
