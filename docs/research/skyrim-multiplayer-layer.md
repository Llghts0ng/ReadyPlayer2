# Choosing the Skyrim multiplayer layer (prototype 3)

Research for open decision O1 (master design 7.1), November 23, 2026. Sources: each project's own source code (shallow
copies read on November 23; nothing was run), Nexus pages, and README files. Facts not checked in the source are marked
UNVERIFIED.

## The two candidates in short

| | Skyrim Together Reborn (STR, codename TiltedEvolution) | SkyMP |
| --- | --- | --- |
| **What it is** | Co-op for 2 to 8 players through real Skyrim: quests, NPCs, dungeons | Persistent server worlds for many players (Keizaal Online: about 645 at once) |
| **Who decides what is true** | Each client runs the game; the server mostly relays. The party leader's quests, time and weather apply to everyone; each NPC is run by one "owner" client | The server stores positions, inventories, appearance, health and custom data (files or MongoDB) |
| **Vanilla Skyrim** | Works: quests (reworked for parties in 1.8.4), NPC AI, combat, dialogue, dungeons | Mostly missing. Its own roadmap lists NPCs, quests, dialogue, dungeons, shouts, spells, dragons, perks and lockpicking as TODO ("probably not the priority since ST exists") |
| **Objects placed while playing (Steve's blocks)** | Not synced: object sync covers only locks and inventories of objects already in the game | The server can place objects (Papyrus `PlaceAtMe` on the server) and keep custom data on any object (`mp.makeProperty`, saved and sent to nearby players) |
| **Extending it** | Fork in C++ (our language). Server has a small Lua API | TypeScript SDK on client and server, Papyrus on the server; clean extension points |
| **How it loads** | Its own launcher starts Skyrim inside its process, then loads SKSE, so other SKSE plugins (ours) still load | Skyrim Platform is an SKSE plugin; SkyMP's client runs on it |
| **Skyrim 1.6.1170 (our pin)** | Yes (separate 1.6.1170 build; main target 1.7.104) | Yes (Skyrim Platform 2.9 added 1.6.1170) |
| **SKSE plugins allowed** | Yes by default (`ModPolicy:bAllowSKSE` true); mod check off by default | Yes; Skyrim Platform can call other SKSE plugins |
| **Licence** | GPLv3 or later (one launcher part LGPLv2) | GPLv3 (client, Skyrim Platform, front end), AGPLv3 (server). Both combine with our GPLv3. Upstream contributions need a copyright-assignment agreement (CLA) with its company |
| **Activity** | Release 1.8.4 on Nexus (October 22, 2026); source updated November 13, 2026 | Source updated October 2026 |

## What our own design changes about the question

Prototype 3 was planned (November 13) as "which layer lets another player see Steve's blocks". Since then the avatar
method was decided (master design 4.4 item 1b): **every viewer draws each visitor itself** from the visitor's appearance file
and pose stream. Neither layer can carry that (a pose stream is far too much for SkyMP's properties, and STR has no slot
for it), so Ready Player-2 needs its own channel between players anyway: the session coordinator (`nexus/`). Steve's
blocks can travel the same way: a block placed by one player is a message; every client places it locally, as our plugin
already does. Master design 7.1 already says to keep the ledger and abilities independent of the layer.

So **blocks no longer decide the layer** (PROPOSED). What decides it now:

1. **Is Skyrim worth visiting?** Players come to Skyrim for its quests, NPCs and dungeons ("a native participant in each
   world", principle 1). STR has them; SkyMP mostly does not, and will not soon.
2. **Does the layer tolerate what our plugin does to the player?** On a trip, Steve is the Skyrim player character driven by
   Minecraft; on a Dragonborn visit, the player is moved into our own space cell, made essential, and stands on our
   collision boxes. STR trusts each client, so it should simply pass this on (UNVERIFIED). SkyMP's server owns position,
   death and respawn, inventory and appearance, so it may fight our changes (it already has its own death and respawn,
   which would clash with 6d-3) (UNVERIFIED).
3. **Size and persistence.** SkyMP wins: hundreds of players and a world that lasts. STR: 8 players, and the world is the
   party leader's save.

## Recommendation (PROPOSED, for the owner to decide)

**Build v1 on Skyrim Together Reborn; keep SkyMP for a later persistent shared world.**

- STR gives real Skyrim to small groups now, which matches master design 7.2's model: personal instances (your own
  quests) and shared co-op instances (quests follow the party leader). 8 players per instance is enough for v1.
- Blocks, avatars and anything else Ready Player-2-specific go through our own coordinator, so they are not tied to STR,
  and moving to SkyMP (or supporting both) later is still possible.
- SkyMP becomes right when SkyMP itself has working NPCs and quests, or for a "town square" world where many players
  meet and the quests do not matter.

Weak points of this recommendation, said plainly:
- STR has no persistent world and no server authority, so the "home authority" work (prototype 5) cannot lean on a Skyrim
  server; it stays with the running game (the hidden Skyrim client), as Phase 1b already does.
- STR starts Skyrim from its own launcher. Our hub starts the test copy itself today, keeps Skyrim in the background, and
  swaps windows. Whether this still works inside STR's launcher is the biggest unknown (UNVERIFIED), and it is test 1 below.
- Clients are trusted, so cheating is possible. Acceptable for friends; it matters later for public worlds.

## Proposed prototype 3 tests (cheapest first)

One PC first; a second player only for the last test.

1. **STR plus our plugin on one PC.** Install STR 1.8.4 (1.6.1170 build) into the test copy the normal way, start through
   STR's launcher, connect to a local STR server. Check: our plugin loads (its log), background mode, a trip as Steve, a
   Dragonborn visit, window swapping. Measure the PC's load (4.7).
2. **Same for SkyMP** (only as far as it is cheap): Skyrim Platform and the SkyMP client in a second copy or profile, a local
   server. Check that our plugin loads beside Skyrim Platform and whether the server corrects our moves (space cell,
   death). This keeps O1 honest without building on SkyMP.
3. **Two players on STR:** a friend or second PC joins. Check what the other player sees during a trip and a visit (expected:
   the raw player character, which we then hide and draw ourselves), and the first block sent through our coordinator.

## Open questions

- Can two STR clients run on one PC for testing (two Steam copies of Skyrim are not normal)? UNVERIFIED; otherwise test 3
  needs a friend or second PC.
- STR's own death system (`bEnableDeathSystem`) against our death rules (4.12): probably turned off on our servers, as other
  STR add-ons do (UNVERIFIED).
- Does STR's mod check need to know our plugin file (`ReadyPlayer2.esl`) so all players match? Probably yes once it is on.
