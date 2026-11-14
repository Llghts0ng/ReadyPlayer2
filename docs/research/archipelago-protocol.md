# Study: Archipelago's protocol, and how we adapt it

*November 13, 2026. Source: Archipelago's official `docs/network protocol.md` (MIT). The last part
of that document (data packages, SetNotify, DeathLink details) was read only as a summary, so
those details are UNVERIFIED. Status of the proposal below: PROPOSED, for prototype 4.*

## How Archipelago works

- **Transport:** WebSocket with per-message compression. Each packet is a JSON list of commands, and
  each command is an object with a `cmd` field (for example `Connect`, `ReceivedItems`, `Sync`).
- **Handshake:** the server opens with `RoomInfo` (its version, the games in the session, and a
  checksum of each game's data package). The client can fetch outdated data packages, then sends
  `Connect` (game, name, version, password). The server answers `Connected` or `ConnectionRefused`
  with a reason (`IncompatibleVersion`, `InvalidPassword`, and so on), and keeps the connection open
  for another try.
- **IDs and data packages:** every item and location has a numeric ID. Names and IDs are unique only
  within one game, so an item is always read together with the game it belongs to. Each game
  publishes a **data package** (name-to-ID tables plus a checksum). Clients cache data packages and
  refetch only when a checksum changes.
- **Delivery with a running index:** the server keeps, per player, an ordered list of items
  received. `ReceivedItems` carries `index`, the position of the first item in the packet. The client
  saves the last index it applied. If a packet's index is not the one it expects, it sends `Sync`
  and gets the full list again. Index 0 means "this is your whole list; discard the old one". On
  every connect the server resends everything, so a crash costs nothing but a resync.
- **Reporting:** clients report what they found (`LocationChecks`). Duplicates are harmless, so a
  client can safely resend after a crash.
- **Shared state and broadcasts:** a key-value store (`Get`, `Set` with operations such as `add`,
  and `SetNotify` for change notifications), and `Bounce`, a tagged broadcast. DeathLink is a Bounce
  tagged "DeathLink" carrying the time, cause and source of a death; clients that opted in apply it.
- **Trust:** an optional session password; otherwise clients are trusted. That matches our
  principle 10 (no anti-cheat).

## What we adopt, and how we change it

| Archipelago idea | Our version |
| --- | --- |
| Numeric IDs unique within a game, read with the game | **Namespaced text IDs that are unique everywhere:** `<world>:<item>`, for example `minecraft:stone` or `skyrim:Skyrim.esm:0005ACE4` (a Skyrim record's FormKey). This also gives every item the origin tag that principle 7 and 4.9.8 need. |
| Per-game data packages with checksums, cached by clients | **Per-world data packages built on each player's own PC** by the importer, from their own installs, never shared as files (4.10). Each package lists item IDs, display names, and default behavior class, plus a checksum. In the handshake, all players' checksums for a world must match. This also catches mismatched game versions or mod lists, which Skyrim's multiplayer layers already require to match (7.4). |
| An ordered list of received items with a running index; resync on mismatch; index 0 = full replace | **The item ledger as an append-only event list per avatar** (check out, check in, grant, consume, drop on death), with a running index. Each adapter stores the last index it applied inside the world's own save (a Minecraft player-data field, an SKSE co-save). On connect the hub sends events from that index. On a mismatch the adapter asks for a full resync, and index 0 means "replace the visitor inventory with this". This is our answer to 4.9.6 (crash mid-hop). |
| Items are simple tokens | **Our items carry state:** a quantity and an opaque per-world state blob (durability, enchantments, Skyrim item data), plus the origin world. |
| `LocationChecks` resend is harmless | **Every message that changes the ledger carries an event ID**, so resending after a crash never applies the same change twice. |
| `RoomInfo`/`Connect`/`ConnectionRefused` with version and reasons | **Same pattern:** protocol version, adapter version, and data package checksums; refusal reasons such as `IncompatibleProtocol`, `WorldDataMismatch`, `AvatarCheckedOutElsewhere` (4.9.2). |
| `Bounce` tagged broadcasts (DeathLink) | **Tagged cross-world events** for things that are not items: damage messages (4.12), shout events for other viewers, home-authority updates (4.11). Death itself stays per world (principle 7), so no DeathLink-style shared death. |
| Key-value store with `SetNotify` | Later, for shared session state (for example portal and instance status). Not needed for prototype 4. |
| JSON over WebSocket | **JSON over WebSocket for prototype 4**, because it is readable while learning and debugging. Master design 4.1 and 4.6 plan Protobuf. Keep the messages defined as schemas in `protocol/` so the encoding can switch later (O19). |

## Differences that stay

- Archipelago's server is the only authority. Ours: each world is authoritative while the avatar is
  inside it (4.9.1), and the player's own hub keeps their ledger (section 5, server phase 1).
  Home-world authority (4.11) would add the home game as authority for the avatar's own items.
- Archipelago sessions are generated in advance (a fixed set of locations and items). Our worlds
  are open-ended, so there are no fixed location lists.

## Next step

When prototype 4 starts, write `protocol/ledger.md` (version 0.1) from this table: the item ID
format, the data package, the ledger events with their index, and the handshake.
