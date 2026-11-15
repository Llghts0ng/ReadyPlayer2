# Bridge messages, version 0.1

*Status: JSON format DECIDED (owner, November 14, 2026); message set PROPOSED (master design section 12, step 3; transport in 4.6). Machine-checkable version:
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
| `hello` | adapter to hub | `game`, `adapter_version`, `protocol` (`"0.1"`) | "This is the Skyrim adapter, version 0.7." |
| `welcome` | hub to adapter | `hub_version`, `peers` (list of games already connected) | The hub accepted the connection |
| `peer` | hub to adapters | `game`, `connected` (true or false) | Another game connected or disconnected |
| `notice` | any to any | `text` | Show this short text to the player (a test and status message) |
| `travel` | any to a game | `direction`: `away` or `back` | Send the character to the safe home (4.11), or bring them back to where they were |
| `travel_state` | game to all | `state`: `away` or `home` | The character's state changed (also sent right after `hello`) |
| `background` | any to a game | `on` (true or false) | Turn the game's background mode on or off (4.11) |
| `error` | hub to adapter | `text` | The hub could not handle a message (for example, the target game is not connected) |

Unknown types and unknown fields are ignored (and logged), so newer adapters can talk to older ones.

**Skyrim and `background`:** in version 0.1, Skyrim's background mode follows the window on its own
(on whenever Skyrim is not the front window), so the Skyrim adapter only logs this message.

## Example

```json
{"type":"hello","game":"skyrim","adapter_version":"0.7.0","protocol":"0.1"}
{"type":"welcome","hub_version":"0.1.0","peers":["minecraft"]}
{"type":"travel","to":"skyrim","direction":"away"}
{"type":"travel_state","from":"skyrim","to":"all","state":"away"}
```
