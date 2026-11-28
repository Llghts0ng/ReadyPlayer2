# Ready Player-2: Master Design Document

*Project name: Ready Player-2 (provisional; trademark and search-confusion check pending, because it closely matches Ernest Cline's novel Ready Player Two). "Nexus" is the name of the coordinating component. Living document: every decision, open question, and assumption is recorded here so we can both refer back to it.*

**Last updated:** November 14, 2026 (Phase 1b passed; versions pinned; build order revised)

**Status legend:** DECIDED = confirmed by you. PROPOSED = Claude's recommendation, awaiting your confirmation. OPEN = needs a decision. UNVERIFIED = a fact the design relies on that has not been confirmed by an official source or a test.

## 1. Vision

The long-term goal is a Ready Player One-style interconnection of many games: one persistent avatar that travels between the worlds of different real games, keeping its identity, abilities, and items, and taking part in each world as a native player. Think of the OASIS, built from existing games instead of one engine.

First supported games: **Skyrim Special Edition** and **Minecraft Java Edition**. More games join later through a documented adapter SDK.

## 2. Feasibility Summary (review of November 13, 2026)

**Verdict:** feasible as a hobby open-source mod, in a narrower form than the full vision. The design is ahead of the evidence, so the next step is building small prototypes (section 12), not more decisions.

**Solid and buildable:** the hub, portal travel with a loading screen, the cross-world item ledger, data-driven abilities, death following each game's rules, the Minecraft side in general, GPLv3, and self-hosting.

**Hardest parts, most serious first:**

1. **Steve in Skyrim.** Placing blocks is achievable; digging Skyrim's terrain likely is not (section 7.3). Placed blocks also raise NPC pathing, save size, and multiplayer sync problems.
2. **The Skyrim multiplayer layer.** Syncing Steve's model, blocks, and abilities to other players is not something either Skyrim multiplayer mod does today. Expect to extend or fork one.
3. **Game updates.** Skyrim and Minecraft updates routinely break the mod frameworks this depends on. One-click setup needs version pinning.
4. **Asymmetry.** Dragonborn in Minecraft is very achievable; Steve in Skyrim is an order of magnitude harder.
5. **People.** Contributors usually arrive after a working demo exists. Who builds the first prototypes sets the timeline.

## 3. Core Principles (DECIDED)

1. **Open-source mod on GitHub, GPLv3.** The more people who genuinely contribute, the better. Contributor experience is a first-class goal.
2. **One-click library integration.** The hub reads the player's Steam library (plus Minecraft launchers, since Minecraft is not on Steam); pressing "Add games" enables every supported game they own.
3. **One persistent avatar** carries identity, abilities, and a cross-world inventory everywhere.
4. **Native participation, not ghosts.** An avatar in a world is a real player character in that game's simulation: it fights mobs, takes damage, opens inventories and containers, and uses the host game's real systems.
5. **The avatar shapes the rules; the host world sets the terrain.** Steve in Skyrim should feel like Steve from Minecraft, and the Dragonborn in Minecraft should feel like the Dragonborn. *Changed November 15, 2026 (owner): the avatar keeps its home game's movement (walking and sprint speed, jumping, falling and fall damage), its inventory and HUD, its attack pace, and its own sounds; the world you are in sets the terrain and collision (what you stand on and bump into) and its damage units.* Earlier wording: "Gravity, collision, movement, and damage units always follow the world you are in."
6. **Every item can travel to every world.** It may not function, or not function in a unique way, in the destination world.
7. **Death follows the rules of the world you are in, for items native to that world.** When a character dies in a visited world, only items native to that world drop or are lost, following that world's death rules. Their home-game gear and items from any other world stay with them. An item's origin, not when it was obtained, decides this (see 4.9 and 4.12). *Supersedes the earlier rule "death follows the rules of the world you are in, for everything you carry" (November 13, 2026).*
8. **Progress belongs to each player** and is saved when hopping between worlds. How private quests can be inside a shared Skyrim world is limited by the multiplayer layer (see 7.2).
9. **Multiplayer is required.** *Build order (owner, November 13, 2026): make each feature work in single player first, then add multiplayer, but design every feature with multiplayer in mind (server-side decisions, messages other players' games can follow).* Many players is the long-term goal, reached through many small instances.
10. **Built for fun with friends.** Anti-cheat and hiding IP addresses are not goals for now. Online only: there is no offline single-player version, and every world, including a private one, runs as an online instance.
11. **Flawless transitions are the north star**, not a day-one feature.
12. **Steve's building comes first.** Placing and removing blocks in Skyrim is built first; mining Skyrim's normal terrain is a later research item.
13. **Non-commercial.** Ready Player-2 is never monetized: no sales, no paid features, no paid early access, and no ads.
14. **Sample first.** Anything that exists in a game we support (sounds, textures, models, effect settings, stats) is sampled from the player's own install (4.10), never hand-recreated. Where an engine cannot use sampled data directly, we build one generic player or converter that works for all data of that kind, never a recreation of one effect. Placeholders are allowed only temporarily.
15. **Quality bar: Ready Player One-level polish.** Avatars appear as themselves at their home game's full fidelity: the actual Dragonborn in Minecraft, not a Minecraft-style one. No visible seams between games, consistent lighting, and transitions that feel like travel rather than loading. Each prototype first proves something works; polish passes then hold it to this bar. Placeholders are temporary scaffolding, never the standard.
16. **Owning the games is a requirement; no fallbacks.** Every player in a session must own every game used in that session (owner's choice, November 13, 2026: own the session's games, not every game Ready Player-2 supports). So every player can sample every avatar, sound, and effect they will meet, and the design has no fallback sounds, fallback or generated avatar models, or placeholder abilities for players without a game. The hub checks each player's library before they join a session and tells them which games they are missing. This is separate from translation, which stays the base layer for every interaction between avatars and worlds (4.11). Accepted cost: a smaller audience, and friends can only play together when their libraries cover the session's games.
17. **The home game always runs in background mode (DECIDED; feasibility confirmed by Phase 1b, November 14, 2026).** Every player runs their avatar's home game in background mode behind the world they are in, so the avatar's own systems (inventory, perks, stats, skills, menus) are never translated. There is no path for PCs that cannot run it; the hardware requirement is set from prototype 5's measurements. Translation remains for every interaction between avatars and worlds. **Fallback decision if prototype 5 finds a dealbreaker:** translate the avatar's own state instead.
18. **Two-game cap.** Each player runs at most two games: the world they are in, plus their own avatar's home game in background mode. *Start only what is needed (DECIDED, owner, November 23, 2026):* playing at home runs only the home game; another game starts only when the character travels to a world in it, behind our own 8-bit loading screen (no pre-starting near portals); when the character leaves that game for a third one, it closes (no worlds kept running after a trip). A host's world servers start only when someone travels there. Other players' avatars are rendered from models and animations sampled from the viewer's own install, never by running more games. Players must own every game used in their session (principle 16), so this is always possible.
19. **Only easily moddable games, with full support.** Ready Player-2 supports only games that are easy to mod and allow this kind of modding. Every supported game must fully support both being visited and being an avatar's home (background mode); there is no partial support. The checklist is in 11.4.
20. **Controls and menus follow the character, not the game (DECIDED by the owner, November 15, 2026).** While you play an avatar, every key does what it does in that avatar's home game, taken from the home game's own key settings (rebinding there carries over), and you only have that avatar's menus, whichever world you are in: Steve has only Steve's (Minecraft's) menus, the Dragonborn only the Dragonborn's (Skyrim's). So the visited world's own system menu (saving, loading) is not reachable as a player menu; Ready Player-2 saves the visited world itself (4.8). *Interim for testing (owner):* while Steve is in Skyrim, Minecraft's pause menu has a temporary "Skyrim menu (testing)" button that opens Skyrim's journal and system menu.

## 4. Architecture

### 4.1 Components (PROPOSED)

- **Hub app (launcher):** scans libraries, installs and pins the needed mod frameworks, launches games, hosts the avatar picker, manages sessions, lets a player host a server for their friends (each game's server, for example Skyrim Together's and Minecraft's, started from the hub; owner's wish, November 23, 2026), and stores the player's avatar profile and item ledger. It also runs the asset importer that samples the player's own game installs (4.10). **Launcher decisions (DECIDED, owner, November 23, 2026; plan `docs/research/launcher-plan.md`):** one .NET program, the window drawn with Avalonia UI (replaces the Tauri suggestion); Minecraft started for real players through Prism Launcher (it already has Microsoft's approval for Minecraft sign-in), driven in the background so players see only our launcher after the first sign-in; a colorful 8-bit arcade look with original pixel art only and an open-licensed pixel font; all multiplayer connecting happens from the launcher, never in game (the games' own multiplayer menus hidden or disabled); travel between worlds through our own overlay, drawn inside whatever game is in front like the existing HUD and menu overlays (so true fullscreen stays possible; borderless is the recommended default, true fullscreen a Settings option to test), with in-world portals as an optional extra per game. The loading screen lasts until the next game is loaded and ready, and ends with the player in the next world able to move (no main menu or title screen in between).
- **Nexus:** lightweight coordinator for sessions and portal routing between instances. It never simulates any game. It runs embedded in a host's hub, or standalone (section 5).
- **World instances:** each instance is one world in one game. A Minecraft instance is a Minecraft server (or the game's own host mode for small groups). A Skyrim instance is the server program of the chosen Skyrim multiplayer layer.
- **Adapters:** one per game, running inside the game. Minecraft: a Fabric mod with client and server halves. Skyrim: a plugin for whichever multiplayer layer is chosen (SKSE C++ for Skyrim Together Reborn, TypeScript for SkyMP).
- **Shared protocol:** versioned Protobuf schemas in their own folder. The key contributor-facing artifact.
- **Avatar format:** JSON or YAML defining appearance references, archetype stats, ability kit, and item behavior overrides.
- **World manifest:** each adapter declares its world's physics and rules (gravity, health model, whether building is allowed).

### 4.2 Rule layers (PROPOSED)

- **Host world layer:** physics, collision, movement, damage units, and anything that would break the world's integrity. It wins any conflict.
- **Avatar layer:** which abilities you have, how you use them, and how foreign items behave for you.

When the layers conflict, the host layer bounds the avatar layer: the ability still happens, scaled and constrained by the host world.

### 4.3 Abilities (DECIDED: hybrid, data-driven first)

Abilities are built from a fixed vocabulary of effects (`damage`, `knockback`, `spawn_object`, `remove_object`, `apply_status`). Each adapter translates them into native behavior scaled to the host world. Sandboxed scripts come later for mechanics the data format cannot express. This keeps new games cheap to add and downloaded avatars safe to load.

**Written spec:** [protocol/ability.md](protocol/ability.md), version 0.2 (PROPOSED), with a JSON Schema. It uses neutral units that every adapter converts: meters, degrees, seconds, damage as a share of a standard character's health (matching 4.12), and pushes as speeds in meters per second. Version 0.1 defines `damage` and `knockback`; game-neutral conditions and sound references are open items for 0.2.

### 4.4 Avatar model (PROPOSED)

1. **Appearance (DECIDED):** *Compositing and sampling cover how the avatar and their effects look. What abilities do to the visited world (pushing Minecraft mobs, damage, cooldowns, what other players' servers see) always goes through translation (4.11), because the home game cannot see the visited world's creatures.*  an avatar's appearance comes from its home game, rendered or sampled from the player's own install. Two routes: (a) **compositing**: the home game renders the avatar and the visited world layers that image in using depth (prototype 5); (b) **sampling** the model, textures, and animations into the visited world (4.10). Under the two-game cap (principle 18), route (b) is **required** for other players' avatars, since a viewer's PC runs only their own home game. Route (a) can only ever show a player's own avatar. Whether your own avatar uses (a) or (b) is decided in prototype 5; using (b) for everyone keeps all avatars lit and drawn the same way. There are no fallback models (principle 16): every viewer owns the home game, so every viewer can render or sample the avatar. Skins load from the player's own accounts. *Supersedes "an original project-made model per world", the later "sampled models allowed, original model as fallback" wording, and "project-made or generated models as fallback" (all November 13, 2026).*
1a. **Movement and animation (requirement DECIDED by the owner, November 14, 2026; method PROPOSED).** The avatar must move exactly as in its home game, with all its animations working: the Dragonborn in Minecraft should feel like a Skyrim player appeared there, following Minecraft's world rules but still the Dragonborn. **Method: pose streaming (PROPOSED).** The visited world decides position and physics (movement, jumping, collision, gravity). The adapter sends the avatar's actions (movement speed and direction, attacks, bow, shouts, being hit) to the home game in background mode, which runs its own animation system on the parked character without drawing it, and streams the skeleton's pose every frame back. The visited world draws the sampled body (4.10) in that pose. Steve in Skyrim uses the same pattern with Minecraft in the background. This makes converting animation files and rebuilding the animation logic (Skyrim's behavior graphs) unnecessary, which sample-first (principle 14) favors: the logic that picks and blends animations is behavior and cannot be sampled. Other players receive the pose stream over the network (rough estimate 10 to 20 KB per second per avatar with compressed bones; UNVERIFIED), because under the two-game cap (principle 18) they do not run this avatar's home game. Animation events (for example the moment a swing lands) can flow back to the visited world to time hits. Compositing (route a) becomes an optional extra. **Step 5a results (owner's tests, November 14, 2026):** risk 1 PASSED: with Skyrim in the background and the cap lifted, the parked character animates at 61 updates per second, attacks and power attacks are driven from outside by animation graph events, and the whole skeleton is read every frame for 4 to 6 microseconds; risk 2 CONFIRMED and solved for the test: setting the graph's Speed from outside does nothing, but Skyrim's own auto-move makes him walk and run with moving legs, also in the background, and running against the cell wall keeps the run animation going (pinning him in place while he "walks" is still to try). The third-person skeleton read has 48 nodes, 30 named "NPC" (no fingers or toes; to check before 5d). Research for 5b to 5d: `docs/research/avatar-rendering.md` (PROPOSED: VRM bone names with the VMC protocol's layout for the stream; Steve in Skyrim by geometry streaming, reusing SkyCraft (MIT; Skyrim 1.7.104 + Minecraft 26.3, the same setup as ours), whose Fabric mod captures Minecraft's own posed entities as triangles and whose SKSE plugin draws them inside Skyrim's render pass with Skyrim's lighting; SkyCraft's shared-memory link for per-frame data; ArmorStand, LGPL-3.0, 1.21.8, as the base for drawing the skinned Dragonborn in Minecraft). Risk 3 MEASURED (`docs/measurements/phase1b.csv`): while streaming at full rate in the background, Skyrim uses 7.6% CPU and 7.1% GPU, about the CPU of playing Skyrim in front (8.1%) and half its GPU (14%), against 1.3% CPU with the 10 fps cap. Most of the remaining GPU is Skyrim still drawing frames nobody sees; skipping that drawing while streaming is a likely saving (PROPOSED, untested). The capped run showed 11.7% GPU against 2.3% before (unexplained, UNVERIFIED; recheck). **Costs and risks (UNVERIFIED, to test in step 5):** (1) the go/no-go test: whether an SKSE plugin can keep the parked Dragonborn animating (bone transforms updating) while Skyrim draws nothing, drive his animations from outside, and read his pose every frame; (2) Skyrim's walk and run are driven by the character actually moving, so he may have to move in place inside the small holding cell; (3) the home game must update at the visited world's full rate while the avatar is shown, so the 10 fps background cap no longer applies then, and the cost may approach compositing's minus the drawing (measure); (4) one or two frames of delay between a Minecraft move and the returned pose (prediction may be needed); (5) foot sliding: animation speed must match Minecraft's movement speed; (6) showing an externally posed body in Skyrim (for Steve) means overriding bone transforms after Skyrim's own animation update.
1b. **Unified avatar rule: body once, pose per frame (PROPOSED, November 15, 2026; owner's claude.ai discussion, reviewed by Claude Code).** Every avatar crosses worlds the same way: the home game animates it and sends only its pose each frame; its body (model or part shapes, skin, textures, the held-item atlas) is sent once and again only when it changes; the visited world draws it in its own 3D scene. For Steve this means adapting SkyCraft's capture to send his part shapes and skin once, then per-frame part transforms, instead of his full triangles every frame (step 5b today). One format then serves the local link and the network (other players, principle 18). *Claude Code's review:* on one PC the current geometry stream is cheap (about 430 vertices, roughly 14 KB a frame through shared memory), so the gain is for multiplayer; the pose format must also carry held items and their per-item transforms, armour layers, the cape and elytra, and item-specific poses (bow, crossbow, spyglass, trident), which full geometry captures for free. Suggested order: build the pose format when multiplayer avatars are built, keep geometry streaming locally until then, and switch the local path once the pose format matches it exactly.
1c. **Overlay rule (PROPOSED, November 15, 2026).** Overlays (one game's 2D picture laid over the other's screen) are only for the avatar's own 2D personal screens from the home game: HUD and menus (step 5e-1: Minecraft's HUD and menus over Skyrim; later Skyrim's menus over Minecraft). Never for 3D bodies, which are drawn by the visited world (1a, 1b).
1d. **Efficiency items to measure (PROPOSED):** (1) background Skyrim should stop drawing frames nobody sees while it streams the Dragonborn's pose (it only needs to animate); (2) measure the cost of the always-on HUD overlay (Minecraft drawing its HUD every frame at up to 120 fps while Steve is in Skyrim) once 5e-1 works.
1b. **One method for carrying every character (DECIDED by the owner, November 16, 2026).** Every character travels between games as an appearance file (glTF: skeleton, skinned meshes, textures), a short appearance description (the home game's own item IDs plus a few numbers) and a per-frame pose stream (bone positions and turns). Your own avatar's appearance file is exported live by your home game (exact, including modded items); other players' avatars are built by your own install's sampler from their description, following the game's own rules from ID to mesh, so no item lists are kept and no game files are sent between players. Each visited game has one drawer for every character. Replaces triangle streaming as the general method (kept for Steve only until the new method matches it). Each game provides an exporter, pose sender, sampler and drawer. Specification: `protocol/avatar-link.md`. Resolves O21: your own avatar is drawn from your home game's live export, in the same format as everyone else's.
1e. **Characters are chosen in the launcher and fixed for the session (DECIDED by the owner, November 19, 2026).** The hub's character picker is where you choose who you play: for now the Dragonborn or Steve. That is the character you stay as while playing, in every world you visit; you cannot switch character mid-game. There can be many Dragonborns and many Steves, and each is treated as a separate character, much like choosing a class in an MMO. Consequences: the switches used in tests (J for the Dragonborn's visit, Y for Steve's body in Skyrim) are test tools only, and the finished product starts each session from the chosen character; each character's home game is the game it comes from. *O24 resolved (DECIDED, owner, November 23, 2026):* several characters per game where the game allows it. Skyrim: several Dragonborns, each its own saves. Minecraft: one Steve per Minecraft account (the game ties player data and skin to the account), whose "saves" are several worlds; no swapping of several Steves on one account.
2. **Archetype stats:** how the avatar maps onto the host world's stat model (health, stamina, carry weight).
3. **Ability kit:** abilities run through the translation layer.

### 4.5 Identity and library (PROPOSED)

- Phase 1 needs no accounts: the hub scans the Steam library locally and keeps the avatar profile on the player's PC.
- **Session ownership check (principle 16):** before a player joins a session, the hub compares their library with the games used in that session and lists any that are missing; the player cannot join with gaps.
- Minecraft sign-in stays with Microsoft's official launcher.
- "One click" also means installing and version-pinning SKSE or Skyrim Platform, the Skyrim multiplayer layer, and Fabric, then warning players when a game update breaks them.
- Central sign-in arrives with the central directory in phase 3 (section 5).

### 4.6 Transport (PROPOSED)

Adapter to local hub: local socket (WebSocket or gRPC). Hub to Nexus: QUIC or WebSocket with Protobuf.

**Bridge version 0.1 (DECIDED: JSON on the local link, owner confirmed November 14, 2026; hub stack PROPOSED):** adapters connect to the hub at `ws://127.0.0.1:47682/bridge` and send JSON messages ([protocol/bridge.md](protocol/bridge.md)). JSON rather than Protobuf on this local link: few, small messages, no generated code in C#, Java, and C++, and a readable hub log. Protobuf stays planned for hub to Nexus. The hub is a .NET console program for now (C#, like the importer it will run); whether the later launcher UI uses Tauri on top of it is still open (4.1).

### 4.7 Hosting and performance (PROPOSED)

1. ~~One game client at a time (v1).~~ *Replaced (principle 17, confirmed by Phase 1b on November 14, 2026): every player runs the world they are in plus their avatar's home game in background mode (4.11). If prototype 5 fails, this rule returns.*
2. **Servers run only when occupied.** The portal's loading screen covers startup.
3. **Spread the hosting.** Each world server runs on whichever machine in the session suits it best. The hub advertises each machine's RAM and CPU.
4. **Lightest server per game.** Servers draw no graphics. Cap players and simulation distance per instance.
5. **Dedicated hosts are optional.** A spare PC or rented server can host, but nothing requires it.

**Hardware target (unmeasured guess, to be replaced by prototype 5's measurements, which set the requirement):** joining players need what the game needs alone; a host needs roughly 16 GB of RAM and a recent 6-core CPU for one game client plus one server. Replace this with measured numbers during prototype 3.

**Owner's test PC (read November 13, 2026):** 61.6 GB RAM, AMD Ryzen 7 9800X3D (8 cores, 16 threads), NVIDIA GeForce RTX 5070 Ti. Well above the target, so it can run prototype 5's two-games-at-once tests, but results on it overstate what typical players can run.

### 4.8 Saving progress across worlds (PROPOSED)

1. **One save per avatar per world.** The hub loads that avatar's save on entry and forces a save before leaving.
2. **Hop safety.** Save before every portal transition and keep the last good save in case a game crashes mid-hop.
3. **Log off anywhere.** The avatar can log off in any world and resume there (DECIDED requirement).
4. **A visitor body per avatar (OPEN, November 15, 2026).** Steve visiting Skyrim drives a Skyrim player character as his
   puppet (step 5e-4). Today that is the owner's own Dragonborn in the Dragonborn's save; each visiting avatar needs its
   own Skyrim character to play as, never the Dragonborn's save. How depends on the Skyrim multiplayer layer (7.1).

### 4.9 Cross-world inventory and death (DECIDED principle, PROPOSED mechanics)

Death follows the rules of the world you are in for items native to that world (principle 7). Cross-world items live outside any one world's save, so:

1. **Ledger, check-out, check-in.** The hub keeps the avatar's cross-world inventory as a ledger. Entering a world checks items out to it; leaving checks them back in as whatever the world reports. Inside a world, that world is authoritative.
2. **One world at a time.** An avatar is checked out to at most one world. This prevents duplication. *Challenged by prototype 5: with home-world authority the home game stays live while the avatar visits elsewhere, so the ledger must name one authority per item at every moment (home-game gear: the home game; items picked up in the visited world: the visited world).*
3. **Tagged visitor items.** Every cross-world item carries a hidden tag so the adapter can find, strip, and re-grant it.
4. **Snapshot with each save.** In Skyrim, visitor items are stored with each save, so reloading after death rewinds them together with the world.
5. **Arrival checkpoint.** Saves from before the current visit cannot recreate items already spent elsewhere; the ledger wins.
6. **Native saves as the safety net.** No live syncing. After a crash, the hub settles the ledger from the world's last save, so a crash costs what the game's own save interval would cost.
7. **Minecraft death.** Minecraft-native items drop and can be recovered until they despawn. Items from other worlds stay with the character (principle 7).
8. **Origin tag.** Every item records the world it is native to, so the dying world's adapter knows which items its death rules cover. Example: stone mined in Minecraft, carried to Skyrim and back, still drops when its carrier dies in Minecraft.
9. **Message design adapted from Archipelago (PROPOSED, for prototype 4):** item IDs are namespaced text IDs unique everywhere (`minecraft:stone`, `skyrim:Skyrim.esm:0005ACE4`), which also serve as the origin tag. Each player's importer builds a per-world data package from their own installs, with a checksum all players in a session must match. The ledger is an append-only event list per avatar with a running index; adapters store the last applied index in the world's save, and a mismatch triggers a full resync (index 0 replaces the visitor inventory). Every ledger change carries an event ID, so resending after a crash never applies it twice. Study: `docs/research/archipelago-protocol.md`.

**Accepted consequences:** Skyrim death can undo items gained since the last save; dropped Minecraft items can be picked up by others.

### 4.10 Sampling game assets (DECIDED)

**Definition:** "sampling" means loading sounds, textures, simple models, and game data (stats, names, icons, effect settings) from the player's own Skyrim and Minecraft installs at runtime. Principle 14 (sample first) makes it the default for anything that exists in a supported game.

1. **Asset importer in the hub.** It reads the player's installed game files and converts them into a private local cache on that player's PC. Adapters load sampled assets from that cache.
2. **Never redistributed.** Game files and converted copies are never committed, uploaded, shared between players, or bundled with the mod. Each player's cache is built from their own installs.
3. **Assets and data, not behavior.** Settings and stats are data and are sampled; game behavior (scripts, AI, engine logic) is never sampled. It comes from existing mods or our own code.
4. **Generic converters and players.** When a host engine cannot use a kind of sampled data directly (for example Skyrim audio or Skyrim models in Minecraft), we build one converter or player that handles every file of that kind. Sampled stats still pass through the host world's scaling (4.2).
5. **Priority order:** sounds first, then textures and data, then models. Animations are **needed**: under the two-game cap, other players' avatars are drawn from sampled models (4.4, route b), and the quality bar (principle 15) needs them to move like themselves. Sampling skinned models, skeletons, and animations (PyNifly, a glTF renderer in the mod) is planned work, scheduled with prototype 5. *Supersedes "animations are skipped".*

### 4.11 Translation and home-world authority (DECIDED, pending prototype 5; principle 17)

**Two layers, one system:**

1. **Translation (base layer, always on).** The common language (effect vocabulary, damage messages, item rules) carries every interaction between an avatar and a world: a shout pushing Minecraft mobs, a creeper hurting the Dragonborn, stone entering a Skyrim inventory, and the Minecraft body that other players see. Every player uses it. If a home game crashes, the visited world holds the avatar safe (no damage, no actions) until it restarts; the details are designed in prototype 5.
2. **Home-world authority (required, pending prototype 5).** The avatar's home game stays in charge of the avatar itself: inventory, stats, perks, skills, abilities, and their menus. The visited world handles everything around them. It sends and receives the same common-language messages as the base layer; it changes where the avatar's state lives, not how worlds talk. There is one system to maintain.

**O20, resolved by the two-game cap (principle 18):** each player runs only their own home game behind the world; other players' avatars come from models sampled from the viewer's own install.

**Two ways to provide home-world authority (both tested in prototype 5):**

- **Background client:** the home game keeps running on the player's PC in background mode (below).
- **Server-based:** the home game's server already stores the character's state: SkyMP's server for the Dragonborn, a Minecraft server's player data for Steve. It could act as the authority with no hidden client. Some calculations, such as armor reducing damage or perk effects, may only happen inside the running game. Prototype 5 records which ones, so it shows how much of the authority the server alone can provide.

**Background mode (background-client approach).** When a player goes through a portal, the home game does as little as possible while keeping the character fully playable. General rule: turn off every subsystem the character does not need instead of hiding it.

| Turn off | Keep running |
| --- | --- |
| 3D world rendering (skipped through the adapter) | Inventory, stats, perks, abilities |
| Audio playback and decoding: block sound requests at the source rather than removing the audio device, which can crash games | The menu layer, drawn only when the player opens an inventory overlay |
| Nearby world simulation, by parking the character in an empty space (an empty interior cell in Skyrim, a custom empty dimension in Minecraft) | The character's own scripts and effects |
| AI, weather, particles | The connection to the hub |
| Autosaves | One save when leaving background mode |

The window is minimized and the frame rate capped. Measure each subsystem's savings during prototype 5, so we know which ones matter most.

**Keeping the parked character safe (no time freeze DECIDED by the owner, November 14, 2026; the rest PROPOSED).** While the player is in another world, their home-game character must not be hurt or changed. The game is online, so time is never frozen, not even in single player: the world keeps running (time of day, quests, shops), as it does for any player who logs off a server. The character is *away*: on departure they move to a private empty holding cell (an interior generated by our own small plugin, made with Mutagen, containing nothing copied from Skyrim; a dark empty room also costs almost nothing to draw), and a hidden return marker is left where they stood, so they come back to the exact spot. PROPOSED: the character's own timers (survival needs, effect durations) are treated like a logged-off player's and do not run down while away. Minecraft already parks in the empty `limbo` dimension. **Multiplayer (OPEN, O22):** a shared world's clock is controlled by the server for everyone, so one player cannot freeze it, and teleporting to a private room may not be the best answer either. Options to compare once the multiplayer layer is chosen: the server hides and protects the absent character in place; a server-side holding area; or the character visibly "sleeps" or leaves through the portal for others. Decide with the multiplayer layer (O1).

**Frame rate rule (owner's requirement: no choppy travel and no low-frame-rate menus; rule PROPOSED, November 14, 2026):** the background game's frame rate is capped only while nothing from it is on screen. Whenever it shows something (a home-game menu over the visited world, or a composited avatar), it runs at the visited world's full frame rate, and drops back to the cap when that ends. The world you are in always runs at full speed, including travel effects. If your own avatar is composited (4.4, route a), the home game draws every frame, so background mode then means "draw only the avatar, at full speed".

**Feasibility by direction:** Minecraft in the background (Steve visiting Skyrim) is the cheap direction: Fabric mods can change the renderer, create an empty dimension, and stop the sound engine directly. Skyrim in the background (the Dragonborn visiting Minecraft) is harder. Renderer hooking, blocking sounds, and low-frame-rate safety through an SKSE plugin are all UNVERIFIED.

### 4.12 Damage and death across worlds (PROPOSED, except the item rule, which is DECIDED in principle 7)

1. **Damage as a share of health.** Damage crosses worlds as a share of a standard character's health in the visited world, plus a damage type (explosion, fire, fall, melee, poison, and so on). Example: a creeper blast that would take 15 of a normal Minecraft player's 20 health travels as "75%, explosion".
2. **Applied natively at home.** With home-world authority, the home game applies that share to the character's real maximum health, then reduces it with their real armor and resistances using its own rules. Without home-world authority, the adapter applies the same message using translated stats.
3. **Defense cap.** Home-game defenses can reduce visited-world damage by at most a host-adjustable limit (default 50%), so each world keeps its dangers: Daedric armor helps against a creeper, but a creeper is never harmless.
4. **One health bar.** The visited world's health display mirrors the character's real health.
5. **Death is decided by the visited world.** While visiting, the home game's own death handling is disabled (Skyrim's death reloads a save, which would rewind the character mid-visit). When health reaches zero, the visited world's death rules run, and items follow principle 7.
6. **Home effects work natively.** Home-game effects such as Become Ethereal, healing potions, and fire resistance affect the visited world through the hub (for example, ignore damage while Ethereal).
7. **Visitor death in Skyrim (PROPOSED, a project invention, not a native Skyrim rule).** A visitor who dies in Skyrim respawns at the portal they arrived through, because reloading a save does not apply to visitors. They keep everything they carry: items never drop on death in Skyrim (item 10, DECIDED, owner, November 22, 2026; this replaces the earlier "loses any Skyrim items").
8. **First implementation, Steve in Skyrim (step 5e-2, PROPOSED, November 15, 2026).** Shares use standard health 20 (Minecraft) and 100 (Skyrim): a Minecraft hit counts five times in Skyrim, a Skyrim hit a fifth in Minecraft. Steve's Minecraft armour and shield apply in full for now; the defense cap (item 3) is not built yet. When his Minecraft health runs out in Skyrim, Minecraft's own death (death screen, dropped items, respawn) is skipped: his health is restored, Minecraft's death message is shown, everything he carries stays (there are no Skyrim items on him yet), and Skyrim moves him to where he arrived this visit (where Minecraft first moved him; no portals exist yet). A held Totem of Undying still saves him first, as in Minecraft. Steve trains no Skyrim skills (SkyCraft does; OPEN). Skyrim's hits on him are not scaled by Minecraft's difficulty (Skyrim's difficulty already applies; found when Peaceful made him invincible). His crits only add Minecraft's crit damage; Skyrim's stagger is not used. People he hits get Minecraft's knockback (worked out by Minecraft's rules, played by Skyrim's character physics), reduced by size in place of Minecraft's knockback resistance: full up to 2.5 blocks tall, none from 4 blocks. Owner's requests, November 15, 2026; the size numbers are PROPOSED.
9. **Steve's bed in Skyrim (owner's idea, November 16, 2026; OPEN).** Steve keeps Minecraft's bed rules in other worlds: he places a bed in Skyrim, and sleeping in it sets his Skyrim respawn point until the bed is broken or another bed is placed and used; sleeping in it also saves, as Skyrim's own bed rest does. It would replace item 8's "back to where he arrived this visit" whenever he has a bed. Open questions: what "save" means for a visitor (with home-world authority his Minecraft save is the real one; the visited world only keeps where he is and what he carries there, 4.8); how it works on an online Skyrim server, where one player cannot save or rewind the shared world (decide with O1 and O22); whether a placed bed is a block (7.3) that other players can break. The owner's knockback idea from the same note is already built (item 8).
10. **Death follows the visited world's normal rules, for every visitor (DECIDED, owner, November 22, 2026).** No special visitor rule: a visitor dies, respawns and keeps or drops items exactly as that world's own players do.
11. **Skyrim multiplayer and Minecraft deaths (DECIDED, owner, November 23, 2026; option A).** With Skyrim Together, Skyrim's normal multiplayer death is Skyrim Together's death system (downed, fade, respawn in Skyrim), and it applies to deaths in Skyrim (the Dragonborn at home, Steve visiting). While the Dragonborn visits Minecraft, his Skyrim health is held above zero so neither Skyrim nor Skyrim Together starts a death; Minecraft runs it, and he kneels (Skyrim's kneel animation only, not its bleedout state; the owner tried a ragdoll and went back to the kneel) until Minecraft respawns him. Turning Skyrim Together's death system off (vanilla death reloads a save) was rejected.
   - **In Minecraft:** Minecraft's normal death. The usual death screen with its Respawn button, Minecraft's death message, then respawn at the bed (or other spawn point) he set, or at the world spawn if he set none. This applies to the visiting Dragonborn just as to Steve. Health comes back full on respawn, as in Minecraft.
   - **Items, Minecraft:** items always drop on death in Minecraft, whatever game the visitor comes from (a dying Dragonborn drops his Skyrim items there too). **Not built yet** (owner: later, with cross-world items).
   - **Items, Skyrim:** items never drop on death in Skyrim, whatever game the visitor comes from.
   - **Damage until death:** mob hits land through the visitor's home game (4.12 item 2); the visiting Dragonborn keeps Skyrim's fall damage for now (DECIDED, November 19).
   - Replaces the "back to where he arrived this visit" rule PROPOSED for the Dragonborn in `docs/research/dragonborn-combat-in-minecraft.md`. Where a visitor respawns in Skyrim (item 7: the arrival portal; item 8: where Steve arrived) is not changed by this decision.

### 4.13 Scaling to many games (DECIDED)

1. **One adapter per game.** The common language means ten games need ten adapters, not a bridge for every pair.
2. **Two-game cap** (principle 18).
3. **Common formats as hubs.** Models go through glTF, audio through Ogg, and behavior through the common language, so each game needs one exporter and one importer rather than one per other game.
4. **Items described by traits** (section 9), so each world handles a few dozen traits instead of every item ever made.
5. **Full support from every game** (principle 19, checklist in 11.4). The idea of separate "world game" and "home game" roles was considered and not adopted, because only fully moddable games are supported.

**Known limits that no rule removes:**

- **Ownership splits players into groups.** With principle 16, the more games exist, the fewer friends share a full library, so sessions form around library overlap. The single shared OASIS becomes many overlapping groups. Accepted for fidelity.
- **Very different genres strain the common language.** First- and third-person action and adventure games share a lot of vocabulary; racing or strategy games share little. Expect the network to work best among similar games and to stretch with each genre leap.
- **Maintenance grows with every game.** Each game updates on its own schedule and can break its adapter. Pinned versions help; long-term, each game should have its own maintainer.

## 5. Central Server Plan (PROPOSED)

The Ready Player One goal eventually needs a shared place where players find worlds and where one avatar is recognized across many hosts. It never needs a central server that runs games. The plan grows in three phases, and the hub always talks to "a Nexus" through the same protocol, so each phase adds on without a rewrite.

**Sessions follow the host (DECIDED, owner, November 25, 2026):** a joiner joins the world the host is in now; when the host travels, everybody travels with them; a player who leaves for another world by themselves becomes the host of that world. Worlds are served by the host's own game (Minecraft's Open to LAN, Skyrim Together's server), never by a separate server started on demand; real Minecraft accounts. Each Dragonborn has one Minecraft world of his own; owning every game is a requirement; a player who leaves alone does not take the group, and anyone may follow them or go elsewhere as their own host; no backups before sharing (all DECIDED, owner, November 25; launcher plan, "L4 plan").

| Phase | What exists | Cost | Status |
| --- | --- | --- | --- |
| **1. No central server** | The session host's hub runs the Nexus. Each player's avatar profile and item ledger live in their own hub and travel with them to any session. Friends join by invite code or IP address. | $0 | DECIDED |
| **2. Rendezvous service** | A tiny service for invite codes and connection setup, so nobody needs port forwarding. | Small monthly cost | DECIDED (planned) |
| **3. Central directory (the OASIS layer)** | Accounts, avatar backup, a directory of public worlds, and friends and presence. Worlds stay hosted by the community. | Small server, could be community-funded | PROPOSED |

Phase 1 works without a central ledger only because anti-cheat is not a goal: a host trusts the avatar file each player brings. A central directory becomes necessary once strangers share worlds.

## 6. Scope for v1 (PROPOSED, awaiting confirmation)

| # | Scope | Status |
| --- | --- | --- |
| S1 | You see only players in the same world instance. | PROPOSED |
| S2 | Seeing players who are in other games is a later feature. | PROPOSED |
| S3 | Desktop only; VR later. Skyrim VR is not supported by either Skyrim multiplayer layer. | PROPOSED |
| S4 | ~~One game runs at a time, with a loading handoff.~~ Superseded: the visited world plus the player's home game in background mode (principles 17 and 18). | SUPERSEDED |
| S5 | Friends who step through a portal together arrive together. | PROPOSED |
| S6 | One Skyrim world and one Minecraft world. | DECIDED |

## 7. Skyrim

### 7.1 Multiplayer layer (DECIDED for now: Skyrim Together Reborn first, owner, November 23, 2026)

Skyrim Together Reborn was chosen for vanilla quests. The feasibility review found that Reborn's quests are shared through a party leader rather than kept per player, and the Ready Player One goal favors a persistent, server-controlled world. Both points reopen the choice.

|  | Skyrim Together Reborn | SkyMP |
| --- | --- | --- |
| **Built for** | Co-op playthrough of vanilla Skyrim | Persistent multiplayer servers |
| **World state** | The party leader hosts the world; others are guests | Mostly server-controlled; stored in files or MongoDB |
| **Players per world** | 8 by default; developers advise against more | Hundreds: Keizaal Online, a server built on SkyMP, reached about 645 concurrent players in 2026 |
| **Vanilla quests** | Synced through the party leader only | Limited; script sync is work in progress |
| **Custom objects (Steve's blocks)** | Not synced today; likely needs a fork (UNVERIFIED) | Server keeps custom properties; likely easier (UNVERIFIED) |
| **Scripting** | Limited | TypeScript and Papyrus |
| **License** | GPLv3 or later per README; confirm LICENSE file | Own terms: disclose the source of forks; GPLv3 compatibility UNVERIFIED |
| **Maintenance** | Active; 1.8.1 supports current Skyrim SE | In active use in 2026 (Keizaal Online); repository activity still to check |
| **Fits the OASIS goal** | Partly: small co-op instances | Better: persistent shared worlds |

**Update, November 23, 2026 (PROPOSED; `docs/research/skyrim-multiplayer-layer.md`):** from both projects' source: SkyMP's roadmap lists NPCs, quests, dialogue and dungeons as TODO; Skyrim Together Reborn does not sync objects placed at runtime; both run on 1.6.1170, allow SKSE plugins and are GPL-compatible (SkyMP's server is AGPLv3). Since every viewer draws visitors itself (4.4), blocks and avatars travel through our own coordinator. New recommendation: v1 on Skyrim Together Reborn, SkyMP later for a persistent shared world.

**Earlier recommendation (PROPOSED, November 13):** SkyMP is the better long-term fit for the Ready Player One goal; Reborn is the better fit for co-op vanilla questing. Decide after prototype 3 builds the same block test on both. Keep the ledger and ability translation independent of the layer either way. Keizaal Online, a SkyMP roleplay server with about 645 concurrent players in 2026, shows SkyMP scales. It cannot be built on directly, because it is a community server with its own rules rather than a framework, but a portal into it could be explored later with its team's cooperation.

### 7.2 Quest privacy (OPEN)

Neither layer can keep vanilla quests private per player inside one shared Skyrim world, because Skyrim's quest system assumes one world. **Proposed model:** personal instances (a private online Skyrim world with your own quests) plus shared instances (co-op, where quests follow the party leader). Your progress is always saved and yours to resume.

### 7.3 Building and mining (DECIDED: blocks first)

**First:** Steve places and removes his own blocks in Skyrim. Builds last forever (may be revisited).

**Constraints to design around:**

- **Terrain:** Skyrim's landscape is expected to be impossible to dig at runtime (UNVERIFIED). Mining is limited to Steve's own blocks, and possibly ore veins and harvestable objects.
- **NPC pathing:** NPCs may walk through or get stuck on placed blocks, because their paths are precomputed (UNVERIFIED).
- **Save size:** thousands of permanent blocks may bloat saves. Consider a per-world block limit.
- **Multiplayer:** other players only see blocks if the multiplayer layer syncs them (see 7.1).

**Later (research):** mining Skyrim's normal terrain, for example by replacing terrain areas with Steve-minable objects.

### 7.4 Other Skyrim constraints

- Skyrim Special Edition 1.6 on Steam only; no Skyrim VR; older versions deprecated or unsupported.
- The owner's install (checked November 13, 2026) is version **1.7.104** with the Anniversary Edition Creation Club content and one extra plugin (`eoa_echoesofancients.esp`). Whether SKSE, Skyrim Together Reborn, and SkyMP support 1.7.104 is UNVERIFIED and must be checked before prototype 2. Anniversary Edition content may also have to match across all players in a session.
- Found November 13, 2026: Address Library version 13 (August 27, 2026) supports 1.7.104. Mainline CommonLibSSE-NG has no 1.7 support; the MIT fork CommonLibSSE-GG has native 1.7.99 support (1.7.104 UNVERIFIED). A community guide reports SKSE 2.3.1 working on 1.7.104 (UNVERIFIED). Skyrim Together Reborn and SkyMP support for 1.7.104 is still unchecked.
- **Pinned version (DECIDED November 14, 2026; owner: "do what is best for the project's success"): Skyrim SE/AE 1.6.1170.** It is the only version both multiplayer layers support: Skyrim Together Reborn (optional 1.6.1170 client; its main build targets 1.7.104) and SkyMP (its client supports versions up to 1.6.1170 only, per a SkyMP fork's release notes; official confirmation UNVERIFIED). Staying on 1.7.104 would rule out SkyMP before prototype 3 can compare the two. Matching tools: SKSE 2.2.6 (`skse64_1_6_1170.dll`, from skse.silverlock.org), Address Library (all-in-one 13 covers it), CommonLibSSE-NG (multi-runtime build). **How:** a separate test copy at `C:\Games\Skyrim RP2`, downgraded with Bethesda's own 1.6.1170 files downloaded through Steam's console (`download_depot 489830` depots 489831, 489832, 489833). The owner's Steam install stays untouched and keeps updating; Steam never touches the copy, so it cannot update it back. Later the hub must reproduce this for every player (one-click setup, 4.5).
- All players in a session must run the same mods in the same load order; both layers recommend few other mods.
- A new Reborn character must leave the opening Helgen sequence before connecting.

## 8. Minecraft

- **Java Edition with Fabric** (PROPOSED). Bedrock cannot run Fabric mods, so it is out of scope.
- **Dragonborn in Minecraft:** shouts as abilities built from the effect vocabulary. The best first prototype.
- **Player data:** Minecraft keeps player data inside each world. v1 uses one Minecraft world; later the avatar's player data and inventory follow them to any Minecraft world (DECIDED, later enhancement).

### 8.1 Prototype 1 setup (PROPOSED: chosen by Claude while building, awaiting confirmation)

| Choice | Reason |
| --- | --- |
| Minecraft Java 26.3, Fabric Loader 0.20.1, Fabric API 0.166.2+26.3 | Newest stable release with Fabric support on November 13, 2026. Minecraft 26.x uses Mojang's own code names and needs Java 25. |
| **Pin** Minecraft 26.3 rather than 1.20.1 or 1.21.x (DECIDED November 14, 2026) | Fabric API, Sodium, and Iris all support 26.3 (November 2026); Mojang's own code names; native transfers. Older versions gain nothing we need. |
| Stay on Minecraft 26.3 rather than 1.20.1 or 1.21.x (earlier note) | Checked November 13, 2026: 26.3 has native server transfers and cookies (1.20.5+), which portals need. Going back would mean rebuilding on older code. CustomMCglTF (1.20.1 only) would need porting, but it is only needed for avatar route (b). |
| Developer Java: a portable Eclipse Temurin JDK 25.0.5 in `Tools/`, not committed | No system-wide install; the launcher's bundled Java cannot compile code. |
| Abilities use the effect vocabulary (`damage` and `knockback` so far), with one or more words per ability | First concrete use of 4.3. The format lives in the Minecraft adapter until `protocol/` exists. |
| Shout input: hold the Z key (rebindable) to charge words, plus `/rp2 shout [words]` and `/rp2 cooldown` test commands; the server times the charge and decides what is hit | Every player sees the same result in multiplayer. |
| Testing uses Fabric's development client (`adapters/minecraft/run-test-client.cmd`) | Nothing is installed into the owner's `.minecraft` folder; it plays under an offline test name. A real launcher profile comes with the multiplayer test. |

### 8.2 Sampled shout (DECIDED: owner approved the research recommendation, November 13, 2026)

Research and sources: `docs/research/sampling-tools.md`.

1. **Importer:** a .NET 10 program in `importer/` built on Mutagen (GPL-3.0-only, compatible with the project's GPLv3), with FFmpeg for audio. It samples every shout through the load order: words, recovery times, spells, effects with magnitudes and conditions, cone projectiles, game settings for word timing, and sound descriptors. Sounds become mono Ogg files in a resource pack in `cache/`.
2. **Generic translation in the adapter:** `content/translation/skyrim.json` maps Skyrim effect archetypes to the effect vocabulary and converts to the protocol's neutral units (Skyrim units per meter, standard Skyrim health, push speed per magnitude, range cap, keyword-to-entity mapping). The translation table's numbers are PROPOSED and tuned by playtesting.
3. **Conditions:** the adapter evaluates the Skyrim condition functions it understands (`HasKeyword`, `GetIsID` for the player, and `GetGlobalValue` using the sampled starting value) with Skyrim's AND/OR rules. Any other function counts as false, so that effect is skipped.
4. **Delivery:** each word uses the cone projectile of its first effect that has one. Sounds played are that projectile's sound and that effect's release sound.
5. **Runtime loading:** a client mixin adds the cache's resource pack as an always-on pack, because Fabric API can only add packs that ship inside a mod. The server sends sound events by name, so it needs no copy of the sound files.
6. **Spoken voice (importer version 1.1):** the importer finds each shout's lines in Skyrim's VoicePowers dialogue (one topic per phase: start short, start long, end short, end long, linked to the shout by a GetEquippedShout condition) for all 10 player voices, and samples them. The avatar file sets the voice type (default MaleEvenToned, PROPOSED; later read from the player's Skyrim character through home-world authority). Ability format 0.2 carries the lines.
7. **Placeholders that remain (principle 14):** visuals (Minecraft gust and cloud particles) until prototype 5 decides between compositing and an effect player. The `force_shout` placeholder ability is no longer loaded (principle 16): without sampled Skyrim data the shout is unavailable and the player is told to run the importer. It remains only as the example file `protocol/examples/force_shout.json`.

Status: the importer samples 119 shouts and 71 sound events from the owner's install in about 8 seconds. The test client loads Unrelenting Force with 3 words and finds every sound file. The owner playtested it in single player on November 13, 2026: it works as expected.

## 9. Items and Inventory

| Rule | Status |
| --- | --- |
| Every item can travel to every world, e.g. Minecraft stone is still in your inventory in Skyrim. | DECIDED |
| An item may not function, or not function uniquely, in another world. Redstone travels but does nothing special in Skyrim. | DECIDED |
| Item behavior depends on the avatar: for Steve, stone in Skyrim stays a placeable, minable block. | DECIDED |
| Items are described by **traits** in the common language (for example "placeable block, stone" or "one-handed sword, iron"); each world handles traits, not individual items (4.13). | DECIDED |
| A registry of per-item rules exists only as **overrides** of the trait-based default; avatar profiles can override further; contributors add entries by pull request. *Supersedes "a registry sets each item's default behavior per world".* | DECIDED |
| Items with no matching trait travel as a generic item with no special function. | PROPOSED |
| The avatar kit (Steve's pickaxe, Dragonborn's Voice) travels with the avatar and is translated by each adapter. | PROPOSED |

Still to define: the profile format, how each item appears in the destination world, and balance caps.

## 10. Legal Guardrails

- Never distribute or commit game files. Game assets are only sampled at runtime from the player's own installs into a private local cache (4.10).
- Cross-game avatars are rendered or sampled from the player's own installs (4.4, 4.10); any model the project ships is original. Generated art is only for new things no supported game has (for example a portal's look), never a stand-in for a game's own asset (principle 16, 11.2). Use the player's own Minecraft skin.
- Keep "Minecraft", "Skyrim", "Mojang", and "Bethesda" out of the project name.
- Non-commercial (principle 13): no sales, paid features, paid early access, or ads.
- A free mod is still bound by Mojang's EULA and usage guidelines and by Bethesda's modding terms. Review them once, including whether they allow sampling (4.10); see O14.
- License: GPLv3 for the whole project. If SkyMP is chosen, confirm its terms are compatible first.
- Name: run a trademark search on "Ready Player-2" before building a community around it.

## 11. Contributor Strategy (PROPOSED)

- Monorepo: `hub`, `protocol`, `nexus`, `adapters/skyrim`, `adapters/minecraft`, and a template adapter.
- Adapter SDK with documentation, so adding a game means implementing a documented interface.
- Supported-games and item-rule registries that people improve by pull request.
- A conformance test suite every adapter must pass.
- Good first issues, architecture decision records, CI, and a Discord.
- A working demo before recruiting; moderation tools arrive with public worlds in phase 3.

### 11.1 How we work (DECIDED)

The project owner does not program yet and will learn along the way. Claude writes and edits most of the code and directs each step. The owner tests on their own PC, since Skyrim and Minecraft run there, and reports what happens with screenshots and log files. Prototypes are run single-player only as a development test; the product itself is online only.

### 11.2 Existing tools (DECIDED principle; tool choices PROPOSED)

Use existing tools when they genuinely help, as long as they keep to our rules. Ready Player-2 aims to be more polished and more connected than one-off mods, so tools serve the design rather than replace it.

**Universal Moder** (MIT, evaluated November 13, 2026; full report in `docs/research/universal-modder.md`):

- **Decision (O18):** not installed. The VS Code extension cannot install plugins, and with the owner testing personally its main benefit, the testing tools, is not needed. Claude reads its playbooks, field notes, and example code from GitHub when a step needs them. Originally recommended: install it as a Claude Code plugin. Use its in-game testing tools (screenshots, recording, and input sent only to the game window), so Claude can run part of each step's test; its Bethesda playbook for Phase 2 (SKSE with CommonLibSSE-NG, Address Library); and its showcase-video tooling for the Phase 1 milestone.
- **Not now:** its paid fal art generation, and its commands that publish field notes or PRs to its repository.
- **Compositing:** its working GTA V + Minecraft example composites one game's picture and depth into the other, relighting it from the host's light. It is worth testing for avatars and shout visuals in prototype 5.
- **Testing:** the owner keeps doing most testing personally (November 13, 2026). The testing tools are used only when the owner asks.
- **Rules that still apply when using it:** generated art only as a last resort for things no supported game has, with the owner's approval each time, and never with sampled game files as inputs. Nothing decompiled goes into the repository. Ask before Claude drives the mouse and keyboard. Read the plugin's hooks before trusting them. This project's CLAUDE.md wins where its instructions differ.

### 11.3 Planned dependencies (PROPOSED; from `docs/research/tools-survey.md`, verified November 13, 2026)

| Dependency | License | Role | Status |
| --- | --- | --- | --- |
| Fabric Loader, Fabric API, Loom | Apache-2.0 (UNVERIFIED for each) | Minecraft adapter | In use |
| Minecraft server transfers and cookies | Built into the game | Portals between Minecraft worlds; carrying an avatar ID across | Planned (prototype 4 onward); confirmed present in 26.3 |
| Mutagen | GPL-3.0-only | Reading Skyrim records for the importer | In use (0.54.4) |
| FFmpeg | LGPL-2.1+ or GPL, by build | Converting game audio | In use; players install it |
| Address Library for SKSE Plugins | Nexus Mods permissions, not open source (UNVERIFIED) | Skyrim plugins that survive game updates | In use from Phase 1b; players install it, never bundled |
| SKSE64 2.2.6 | SKSE's own terms (UNVERIFIED) | Loads SKSE plugins in Skyrim 1.6.1170 | In use from Phase 1b; from skse.silverlock.org; players install it, never bundled |
| CommonLibSSE-NG (alandtse fork) | GPL-3.0-or-later (checked November 14, 2026; earlier listed as MIT) | C++ foundation for the Skyrim adapter | In use: 16.5.0, pinned as a Git submodule; supports Skyrim 1.7.104 (`RUNTIME_SSE_1_7_104`). The GG fork is not needed |
| NiflySharp (NuGet "Nifly") | GPL-3.0 | Reading and writing Skyrim meshes in the importer | In use (1.1.0): Steve blocks, and the Dragonborn's body (step 5d) |
| SharpGLTF.Toolkit | MIT | Writing glTF files in the importer | In use from step 5d (1.0.7): the Dragonborn's body as `.glb` |
| jglTF (de.javagl jgltf-model and jgltf-model-builder) 2.0.4, with Jackson 2.13.4 | MIT; Jackson Apache-2.0 | Reading .glb files in the Minecraft mod (step 5d-2); writing the player's live appearance file (builder, step 5d-5b) | In use; bundled inside the mod jar |
| BCnEncoder.Net | MIT (UNVERIFIED) | Encoding and decoding DDS textures | In use (2.3.0) |
| PyNifly (with Blender) | GPL-3.0 (UNVERIFIED) | Converting Skyrim meshes to glTF | Not needed: replaced by NiflySharp plus SharpGLTF in the importer (November 16, 2026) |
| Universal Moder | MIT | Reference: playbooks, field notes, compositing example | Not installed; read on GitHub when needed |
| CustomMCglTF | MIT | glTF renderer for Minecraft | WATCH: 1.20.1 only. ArmorStand (LGPL-3.0) rejected for 5d: archived, 1.21.8 only, unstable API (`docs/research/avatar-rendering.md` 3.1) |
| cgltf 1.15 and stb_image (stb 2024-07-29) | MIT; stb MIT or public domain | Reading avatar files (glTF, PNG) in the Skyrim plugin | In use from step 5d-5; from vcpkg, header-only, compiled into the plugin (keep their notices with it) |
| DirectXTex (October 2025, with its dx11 feature) and stb_image_write | MIT; stb MIT or public domain | Decoding Skyrim's DDS textures, copying the face tint texture from the graphics card, and writing PNG for the live appearance file in the Skyrim plugin | In use from step 5d-6a; from vcpkg, compiled into the plugin (keep their notices with it) |
| SkyCraft | MIT | Steve in Skyrim: capture of Minecraft's posed player, shared-memory ring; drawing in Skyrim's pass next | USE (step 5b; `third_party/skycraft.md`) |
| IXWebSocket 12.1.0 | BSD-3-Clause | WebSocket client in the Skyrim plugin, for the bridge to the hub | In use from step 3 (November 14, 2026); from vcpkg, built without TLS; compiled into the plugin, so its license notice must ship with it |
| ASP.NET Core (with .NET 10) | MIT | WebSocket server in the hub | In use from step 3; comes with the .NET SDK |

**Studied, not depended on:** NucleDoom (LGPL-3.0 code; Minecraft 26.3; reference for taking over the player's input while a home-game menu is open, and for routing sound) and Plasmid (LGPL-3.0; temporary worlds and moving players into them; to study for instances and portals), see `docs/research/mashup-references.md`; Archipelago (MIT; its protocol shapes our item messages, 4.9.9), Wabbajack (model for one-click setup), Mod Organizer 2 and USVFS (MO2 is GPL-3.0; a model for installing without touching game folders). **Watch:** blender-hkx, SkyMeshGLTF. *VRM was listed for fallback avatars; dropped with principle 16.*

### 11.4 Criteria for adding a game (DECIDED)

A game can join Ready Player-2 only if it meets every point (principle 19). Contributors check this before starting an adapter.

1. An established mod loader or official modding support.
2. Multiplayer on self-hosted servers, natively or through mods.
3. No anti-cheat that blocks mods.
4. A mod can switch off its rendering and audio, so it can run in background mode.
5. Its assets are in formats that open-source tools can read, for sampling.
6. Its modding terms allow a free, non-commercial mod like this one.
7. Enough overlap with the common language to be worth connecting (a similar genre).

Added November 15, 2026 (PROPOSED; owner's claude.ai review, because principles 5 and 20 require them):

8. A mod can export its world collision near a player (solid shapes, as triangles).
9. Its player movement can collide with outside geometry (another world's triangles).
10. It accepts input injected from outside (keys and mouse from the visited world).
11. It can draw a 2D overlay over its own picture (the home game's HUD and menus).
12. It can hide its own HUD.
13. Its player character can be moved from outside, as a puppet of the visitor's home game (Claude Code's addition).
14. It can start straight into a world (a save or a server) without its menus, and its adapter can tell when the player is in the world and able to move (PROPOSED, November 23, 2026; the loading screen ends then).
15. Its launch, background start, character list and creation, server start and joining can be driven by the launcher through a launcher adapter (`docs/research/launcher-plan.md`) (PROPOSED, November 23, 2026).

Minecraft Java Edition (Fabric) and Skyrim Special Edition (SKSE) are expected to meet all seven; points 2 and 4 for Skyrim are confirmed by prototype 3 and Phase 1b.

## 12. Roadmap (DECIDED action plan, November 13, 2026; order revised November 14, 2026)

**Current order after Phase 1b (DECIDED November 14, 2026).** Principle 17 means travel no longer closes one game and opens the other: the game you leave goes to the background. So the core of travel is built in single player first, after one risk check, with multiplayer kept in mind and built once single player works:

| # | Step | Why here |
| --- | --- | --- |
| 1 | **Steve-block feasibility test** in the Skyrim test copy: a temporary test key places one block (Minecraft's real stone texture, sampled) and another removes it; check save/load and how NPCs react | The biggest remaining unknown (principle 12); if blocks cannot exist in Skyrim, the design changes. Steve's avatar and inventory are not needed to answer it |
| 2 | **Safe home:** holding cell, world time keeps running (online), protection, almost nothing drawn (empty room; built so "draw only the avatar" can be added for compositing), exact return | Every trip depends on it |
| 3 | **The bridge:** a minimal hub and a local connection between the Minecraft mod and the Skyrim plugin, in the common language | Nothing crosses between games without it; low risk |
| 4 | **The portal loop:** walk into a portal, the hub swaps which game is in front, the home game goes safely to the background, an item arrives through the ledger | The whole idea end to end in single player (replaces the old prototype 4, which closed and launched games) |
| 5 | **Avatar rendering:** the player's real character in the other world: sampled body, posed by the home game through pose streaming (4.4, item 1a, PROPOSED November 14, 2026); compositing only as an optional extra (O21) | Needs travel first |
| 6 | **Choose the Skyrim multiplayer layer (prototype 3), then multiplayer** | Kept in mind throughout; Skyrim is pinned to 1.6.1170 so both layers stay possible |

**Step 1 result (November 14, 2026): passed.** Generated stone blocks (sampled texture, box collision, BSX flag 2) appear in Skyrim, stack on every face, have collision, and persist through save and load (owner tested). NPC reactions not yet tested. Owner's note: it does not yet feel like Minecraft building; that feel needs Steve's input, hotbar, block outline, sampled place/break sounds, break progress, and the avatar (steps 3 to 5).

**Step 2 result (November 14, 2026): core passed.** The H test key (standing in for the portal) sends the character to the generated holding cell (dark room, 5 by 5 stone floor, walls three high) and back to the exact spot; the trip survives saving and loading (SKSE co-save). World time keeps running. Lessons: after a load the cell's persistent arrival marker is not in memory, so the plugin centers on the cell and then places the character on the arrival spot; blocks need object bounds and a BSFadeNode root to be drawn outdoors. Still to do: followers and horses (untested), the character's own timers while away (PROPOSED in 4.11), and tying travel to background mode once the portal exists (step 4).

**Step 3 result (November 14, 2026): passed (owner tested).** A .NET hub (`hub/ReadyPlayer2.Hub`, started with `scripts/start-hub.cmd`) passes JSON messages between the adapters over a local WebSocket (bridge protocol 0.1). Test commands: in Minecraft `/bridge`, `/bridge say <text>`, `/bridge travel away|back`; in the hub window `list`, `say`, `travel`, `bg`. Skyrim reports every trip (also from the H key) to the other games.

**Step 4 plan (PROPOSED, November 14, 2026):** three pieces, each tested by the owner. **4a, trips and window swapping:** the game being left reports `portal`; the hub tells the destination to arrive and the other game to depart (each in its own way: Minecraft background mode, Skyrim holding cell), then brings the destination's window to the front, leaving the other game behind it, not minimized (bridge protocol 0.2). Test triggers stand in for portals: the O key in Skyrim, `/bridge portal skyrim` in Minecraft, `portal <from> <to>` in the hub. **4b, portals you walk into:** a portal in each world (original look, labeled placeholder until designed) that sends `portal`. **4c, an item through the ledger:** stone carried from Minecraft arrives in Skyrim as the generated stone block (4.9, item 9). *4a passed (owner tested November 14, 2026: trips work both ways, repeated). Lesson: restoring a minimized borderless Skyrim left the Windows pointer showing over the game; leaving the other game behind instead of minimizing it (like an Alt-Tab, which Skyrim handles itself) fixed it (owner retested). Whether "behind, not minimized" costs the same as minimized is UNVERIFIED (the plugin's frame cap applies either way).*

**Order change (DECIDED by the owner, November 14, 2026):** with 4a working, the concept is proven; 4b (portals) and 4c (the ledger) are postponed, and step 5 (avatar rendering) comes next. The test triggers stand in for portals until then.

The phase descriptions below are kept for their detail; where their order differs, this table wins.

*These phases are the build plan. They are separate from the central server phases in section 5.*

**How every step works:** Claude Code builds one small piece. The owner tests it in the game and reports what happened (a screenshot or a precise description). Claude Code fixes anything wrong, commits the work to Git, and updates `docs/PROGRESS.md`. Small steps keep problems easy to find and sessions short.

**Phase 0: Foundation**

1. Organize the folders, `.gitignore`, license, and progress log. *Done.*
2. Create a GitHub repository and push the project. Keep it private until there is a demo worth showing, then make it public. *Open: needs the owner's GitHub account.*

**Phase 1: Dragonborn in Minecraft (prototype 1)**

1. Set up Minecraft modding with a separate test profile. *Done: portable JDK 25 and Fabric's development client (8.1).*
2. Write the first piece of the common language: just enough to describe one shout. *Done: [protocol/ability.md](protocol/ability.md) version 0.1 with a JSON Schema; the Minecraft adapter reads it and converts its neutral units.*
3. Evaluate the existing shout mods and decide whether to reuse one. *Done: neither is reused (`docs/research/shout-mods.md`). They use vanilla or hand-made effects, and one has Skyrim-named assets of unclear origin.*
4. Fus Ro Dah works in Minecraft through the common language, with placeholder sound and visuals. *Done; owner confirmed.*
5. Sample the real shout sound from the Skyrim install. *Done: importer version 1 samples words, timing, cooldowns, effects, conditions, and sounds (8.2); version 1.1 adds the spoken shout voice for all 10 player voices ("FUS!", the drawn-out "FUS..." while charging, then "RO!" or "RO DAH!" on release). Owner confirmed version 1; voice awaits the owner's test.*
6. ~~First version of the effect player~~ *Moved to after prototype 5 (owner's decision, November 13, 2026).* If avatar compositing works, Skyrim draws the shout's real visual effect and no effect player is needed. If it does not, build the generic NIF effect player then. Until then the shout keeps its placeholder visuals.
7. Check that a second player on a LAN world sees the shout. *Postponed (owner, November 13, 2026): single player first, multiplayer later. The shout is already decided on the server and its sounds are sent by name, so it is built to work in multiplayer.*

**Milestone (moved):** record the demo video of the Dragonborn shouting mobs across Minecraft once the real visuals exist, after prototype 5's compositing test or the effect player. No recruiting milestone: the owner recruits help personally if needed. *Phase 1 finished November 13, 2026: the owner confirmed the spoken voice and line of sight; tagged `prototype-1` after a tidy-up review.*

**Phase 1b: Home-game feasibility (prototype 5's core tests, moved up)**

The design now rests on running the home game in the background (principle 17), so its core feasibility tests come right after prototype 1, before Phases 2 to 4.

1. **Minecraft in the background behind Skyrim.** A Fabric background mode: no 3D world rendering, no audio, the character parked in an empty dimension, a capped frame rate. Measure RAM, CPU, and GPU with and without it; check that Minecraft keeps running unfocused and stays stable at a low frame rate. *Built November 13, 2026: `/rp2 background on|off` (a client mixin skips `GameRenderer.renderLevel`, another blocks every `SoundManager.play` request, frame rate capped at 10 with pause-on-focus-loss off, player parked in the `readyplayer2:limbo` void dimension and returned afterwards) and `scripts/measure.cmd`.*

   **Results (November 13 and 14, 2026, owner's PC; `docs/measurements/phase1b.csv`), Minecraft behind Skyrim (Skyrim in an interior, standing still):**

   | Minecraft behind Skyrim | CPU (of 16 threads) | GPU | RAM | Graphics memory |
   | --- | --- | --- | --- | --- |
   | Normal, unfocused (pause on focus loss off) | 1.4% | 1.6% | 2.3 GB | 0.5 GB |
   | Background mode | 0.4% | 0.2% | 2.3 GB | 0.5 GB |

   Skyrim alone used about 8% CPU, 14% GPU, and 2.1 GB RAM, and was unchanged with Minecraft behind it. Background mode cut Minecraft's CPU by about 70% and GPU by about 90%; RAM is the remaining cost and is not reduced yet. Entering and leaving worked (the owner saw the world disappear, menus still worked, and `off` returned them instantly). **Known issue:** entering background mode shows Minecraft's "Loading terrain" screen for 30 seconds, because Minecraft waits to draw the new area and background mode stops drawing; fix later by switching the client to background mode only after the dimension change finishes, or skipping that wait. **Conclusion:** Minecraft as a background home game is affordable on the owner's PC. Typical-PC numbers are still unmeasured.
2. **Skyrim behind Minecraft, without a plugin.** Skyrim minimized in an empty interior with `bAlwaysActive` set: measure the same, and check that it keeps running unfocused and behaves at a capped frame rate. *Passed November 14, 2026 (owner's PC, Skyrim in Dragonsreach, Minecraft in front). `bAlwaysActive=1` only works in `Skyrim.ini` `[General]`, not in `SkyrimPrefs.ini`. Skyrim then keeps running unfocused and minimized (its sound kept playing).*

   | Skyrim behind Minecraft | CPU (of 16 threads) | GPU | RAM | Graphics memory |
   | --- | --- | --- | --- | --- |
   | Hidden behind the Minecraft window | 8.2% | 13.5% | 1.8 GB | 1.8 GB |
   | Minimized | 8.2% | 1.4% | 1.8 GB | 1.6 GB |

   Minimizing alone stops most of Skyrim's drawing (GPU down about 90%). CPU (about 8%) and audio are unchanged, so the step 3 plugin targets CPU (a frame cap and skipping world updates) and blocking sound. A capped low frame rate was not tested: Skyrim has no built-in cap, so that also moves to step 3.
3. **Skyrim behind Minecraft, with an SKSE plugin.** Skip its 3D rendering and block its sound requests. This needs the Skyrim modding setup, so Phase 2's steps 1 and 2 (version check, toolchain) move here. *Step 3a passed November 14, 2026: toolchain built (Visual Studio 2022 Build Tools, vcpkg, CommonLibSSE-NG 16.5.0), the Skyrim 1.6.1170 test copy runs, and `ReadyPlayer2.dll` loads through SKSE 2.2.6 and detects when Skyrim goes to the background (owner confirmed; the save loads and plays). Next: 3b, sound blocking and a frame cap.* *Step 3b passed November 14, 2026 (plugin 0.3): while Skyrim is not the front window, its XAudio2 engine is stopped (nothing decoded or mixed; every sound resumes where it was) and the frame rate is capped at 10 fps in `IDXGISwapChain::Present` (Microsoft Detours). Version 0.2 refused new sounds and stopped playing ones instead, which left music and looping sounds missing after returning; the owner caught it, and pausing the engine replaced it.*

   | Skyrim behind Minecraft (owner's PC) | CPU (of 16 threads) | GPU | RAM |
   | --- | --- | --- | --- |
   | No plugin, hidden behind the window | 8.2% | 13.5% | 1.8 GB |
   | No plugin, minimized | 8.2% | 1.4% | 1.8 GB |
   | Background mode (plugin 0.3) | 1.5% | 2.3% | 1.9 GB |

   Low frame rate: the owner switched in and out many times and walked around afterwards with nothing odd. Only an interior with Lightsong standing still was tested; combat, physics objects, and scripted scenes in the background are UNVERIFIED.
4. **Record the results and decide:** confirm principle 17 or take the fallback decision (translate the avatar's own state), and set the hardware requirement.

   **Phase 1b result (November 14, 2026): passed.** Both directions work on the owner's PC: Minecraft behind Skyrim costs about 0.4% CPU, 0.2% GPU, and 2.3 GB RAM in background mode; Skyrim behind Minecraft about 1.5% CPU, 2.3% GPU, and 1.9 GB RAM. Principle 17 stands; the fallback decision is not needed. The background game's main cost is memory, not CPU or GPU. **Hardware requirement (PROPOSED):** what the visited game needs, plus about 3 GB of RAM for the background home game and a few percent of CPU. Measured on one high-end PC only; a typical PC is still to be measured (risk).

**Phase 2: Steve in Skyrim (prototype 2)**

1. ~~Check SKSE and multiplayer layer support for Skyrim 1.7.104; set up the Skyrim modding toolchain.~~ *Moved to Phase 1b, step 3. The multiplayer layers' support is still checked here, before prototype 3.*
3. Steve places and removes a block in Skyrim, using Minecraft's real textures and sounds, sampled from the owner's install.
4. Test the known problems: how NPCs behave around blocks, and what happens to save files (7.3).

**Phase 3: Choose the Skyrim multiplayer layer (prototype 3)**

Run the same block test on Skyrim Together Reborn and on SkyMP, and see which one lets another player see Steve's blocks. Measure the PC's load while doing so (4.7). Needs a second player (a friend or a second PC).

**Decision:** which Skyrim layer the project builds on (O1).

**Phase 4: The portal loop (prototype 4)**

The first version of the hub and item ledger (4.9): walk into a portal in Minecraft carrying stone, the hub closes Minecraft and opens Skyrim, and the stone is in your inventory. This is the first moment the whole idea works end to end.

**Phase 5: Home authority (prototype 5, 4.11)**

The core feasibility tests moved to Phase 1b. This phase builds the rest on top of them: home authority for the avatar's state (which also replaces 4.9's "one world at a time" with one authority per item), server-based authority, inventory overlays, and compositing. Translation remains the base layer whatever the result.

1. **Minecraft as Steve's home authority behind Skyrim** (the cheap direction): measure each background-mode subsystem's savings separately, and check that inventory changes made in Skyrim reach the Minecraft home game.
2. **Server-based home authority** on SkyMP and the Minecraft server, with no background client. List which calculations (for example armor reducing damage) only happen inside the running game.
3. **Skyrim as the Dragonborn's home authority behind Minecraft** (the hard direction): building on Phase 1b, check whether showing its inventory screen over Minecraft is practical.
4. **Avatar rendering (4.4).** (a) Compositing your own avatar: Skyrim renders only the Dragonborn (and his shout effects) from Minecraft's camera, and his image and depth are composited into Minecraft's frame, following Universal Moder's GTA V + Minecraft technique (11.2); measure the cost, and check depth sorting, animation sync, lag, and lighting. (b) Sampling avatars, required for other players under the two-game cap: convert the Dragonborn's model, skeleton, and animations (PyNifly) to glTF and render them in Minecraft with a skeletal renderer (port CustomMCglTF or write our own). Decide whether your own avatar uses (a) or (b). If compositing works for your own avatar's shout effects, it also replaces Phase 1, step 6 (the effect player) for them; other players' shout effects still need a sampled path.

**Decisions:** O20 (how avatars are shown in sessions with several games), and whether server-based authority can replace the background client for some games.

**After the prototypes**

1. Multiplayer portals between players and instance transfer.
2. The hub's interface, library scan, and one-click game setup.
3. The rendezvous service (server phase 2), then the central directory (server phase 3).
4. More avatar abilities, translated for both avatars.
5. More games through the adapter kit.
6. Still to place in this plan, carried over from the earlier roadmap: the full spec (protocol, avatar format, world manifest, instance and portal model); research on mining Skyrim terrain; seeing players who are in other games.

## 13. Open Decisions

| # | Question | Status |
| --- | --- | --- |
| O1 | Skyrim multiplayer layer: Reborn or SkyMP (7.1) | DECIDED for now: Reborn first (owner, November 23, 2026); revisit after prototype 3's tests |
| O11 | Quest privacy model: personal plus shared instances (7.2) | OPEN |
| O12 | Central directory as the long-term plan (section 5, phase 3) | PROPOSED |
| O13 | Project name trademark check | OPEN |
| O14 | One-time review of Mojang's and Bethesda's terms as they apply to a free mod, including sampling (section 10, 4.10) | OPEN |
| O15 | Home game always in background mode for every player (principle 17, 4.11) | DECIDED; Phase 1b passed on the owner's PC; typical-PC measurement still open |
| O16 | Damage translation and defense cap, default 50% (4.12) | PROPOSED |
| O17 | Visitor death in Skyrim: respawn at the arrival portal, lose carried Skyrim items (4.12) | PROPOSED |
| O18 | Install Universal Moder as a Claude Code plugin (11.2) | DECIDED: not installed. Its files (playbooks, field notes, example code) are read from GitHub when a step needs them |
| O19 | Message encoding: JSON over WebSocket for prototype 4, Protobuf later (4.1, 4.6) | PROPOSED |
| O20 | Several games in a session: how other players' avatars are shown (4.11) | DECIDED: two-game cap; others sampled from the viewer's own install (principle 18) |
| O21 | Your own avatar: composited by your home game, or sampled like everyone else's (4.4) | DECIDED (owner, November 16, 2026): drawn from your home game's live export in the shared format (4.4 item 1b) |
| O23 | Steve's bed in Skyrim as his respawn point and save (4.12 item 9, owner's idea) | OPEN; decide with O1 |
| O22 | Keeping an absent player's character safe in a shared multiplayer world, where time cannot be frozen per player (4.11) | OPEN; decide with O1 |
| O24 | Can one player keep several characters of the same kind (for example two Dragonborns with separate saves and inventories), or one per kind? (4.4 item 1e) | DECIDED (owner, November 23, 2026): several Dragonborns (separate saves); one Steve per Minecraft account with several worlds |
| S1-S5 | v1 scope (section 6) | PROPOSED |
| O3 details | Item profile format, how items appear, balance caps | OPEN |

## 14. Unverified Assumptions

- Pose streaming (4.4, item 1a): an SKSE plugin can keep the parked Dragonborn's animation updating while Skyrim draws nothing, drive it from outside, and read every bone each frame; the background home game can do this at the visited world's frame rate at an acceptable cost.
- Reborn's LICENSE file matches the GPLv3 statement in its README.
- SkyMP's license compatibility with GPLv3 and its repository's current activity. (Its player count is confirmed by Keizaal Online.)
- Skyrim terrain cannot be dug at runtime; NPC paths ignore placed blocks.
- Either layer can sync Steve's blocks, model, and abilities to other players.
- The visitor-item snapshot (SKSE co-save) works alongside the chosen layer.
- Hardware needs for a host running a game and a server together.
- Prototype 5: running Skyrim and Minecraft together needs roughly 32 GB of RAM without background mode (an unmeasured estimate).
- ~~Prototype 5: Skyrim keeps running while unfocused when `bAlwaysActive=1` is set in its settings file.~~ *Confirmed November 14, 2026, with the setting in `Skyrim.ini` `[General]` (Phase 1b, step 2).*
- Prototype 5: an SKSE plugin can skip Skyrim's 3D rendering, block its sound requests, and keep the menu layer, and Skyrim's physics and scripts tolerate a capped low frame rate.
- ~~The downgraded test copy runs outside the Steam folder.~~ *Confirmed November 14, 2026: it runs from `C:\Games\Skyrim RP2` through `skse64_loader.exe` with Steam running, after moving the 1.7-format `ContentCatalog.txt` aside. Whether the 1.7-era Anniversary Edition content works in it is still UNVERIFIED.*
- The two Skyrim versions share `%LOCALAPPDATA%\Skyrim Special Edition\ContentCatalog.txt`; switching versions needs it swapped, which the hub would do for players.
- Prototype 5: Skyrim's avatar-only image and depth can be exported each frame through an SKSE renderer hook or a ReShade add-on, fast enough to composite into Minecraft without visible lag.
- Universal Moder's `um win` tools need no admin rights, and its plugin hooks only put its tool on the PATH (code not yet read).
- Prototype 5: a game's server (SkyMP, Minecraft) holds enough of a character's state to act as home authority; armor and perk calculations may need the running game.
- A sampled Skyrim character model can be driven by Minecraft's player animations, and a sampled Minecraft model by Skyrim's, once converted (4.4).
- Mojang's and Bethesda's terms allow sampling: loading one game's assets from the player's own install into a different game at runtime (4.10; reviewed under O14).
- Prototype 1: the shout's key setting shows under "Ready Player-2" in Options > Controls (translation key format assumed).
- Sampled shout (8.2): in spell effect conditions, "Subject" is the affected actor and "Target" is the caster; a projectile's cone spread is a half-angle in degrees; a spell is delivered by its first effect's projectile; Skyrim plays only the delivering effect's release sound and the projectile's sound.
- Minecraft 26.3 positions only mono sounds in 3D (the importer converts to mono either way).
- SKSE 2.3.1 runs on Skyrim SE 1.7.104 (community report), CommonLibSSE-GG supports 1.7.104, and Skyrim Together Reborn and SkyMP support it (7.4). Address Library support is confirmed.
- Prototype 1: setting `needsSync` after `push()` sends the knockback to other players' screens (assumed to be the 26.x name for the older `hurtMarked`).

## 15. Known Risks

- Steve in Skyrim may deliver less than the vision (terrain, pathing, sync).
- Maintaining a fork of a large Skyrim multiplayer codebase.
- Game and framework updates breaking the mod.
- Hosts with weak PCs; slow game swaps at portals.
- Legal exposure from the name or from third-party terms.
- Too few contributors before a working demo exists.
- Sampling skinned models and animations (now required for other players' avatars) is the hardest sampling work and is not yet proven.
- Scaling limits (4.13): ownership splits players into groups, genre differences strain the common language, and maintenance grows per game.

## 16. Decision Log

| Date | Decision | Notes |
| --- | --- | --- |
| 2026-11-13 | Open source on GitHub, contributor-friendly | Core principle |
| 2026-11-13 | One-click Steam library integration | Minecraft needs non-Steam detection |
| 2026-11-13 | First games: Skyrim and Minecraft | Others later via the adapter SDK |
| 2026-11-13 | VRChat-style avatar selection and world-to-world travel |  |
| 2026-11-13 | Multiplayer is required | Harder path chosen deliberately |
| 2026-11-13 | Native participation: avatars are real player characters | Replaces the "ghost" framing |
| 2026-11-13 | One persistent avatar with a cross-world inventory |  |
| 2026-11-13 | The avatar shapes the rules; host world sets the physics | Two rule layers (4.2) |
| 2026-11-13 | Every item can travel to every world, even if it does not function there | Supersedes per-world exclusions |
| 2026-11-13 | Item rules: registry defaults plus avatar overrides |  |
| 2026-11-13 | Abilities: hybrid, data-driven first |  |
| 2026-11-13 | Local online play; anyone may run their own server; no paid cloud hosting for now |  |
| 2026-11-13 | Nexus phase 1 (host's hub) now, rendezvous service planned |  |
| 2026-11-13 | Avatar can log off in any world and resume there |  |
| 2026-11-13 | Steve's builds and breaks last forever | May be revisited; 5-minute expiry shelved |
| 2026-11-13 | Built for fun: anti-cheat and IP privacy not goals | Revisit if strangers join |
| 2026-11-13 | Death follows the rules of the world you are in |  |
| 2026-11-13 | Minecraft player data travels to any Minecraft world | Later enhancement |
| 2026-11-13 | Skyrim layer: Skyrim Together Reborn | Superseded: reopened the same day (see below) |
| 2026-11-13 | Progress belongs to each player; quests not shared | Refined: limited by the Skyrim layer (7.2) |
| 2026-11-13 | Scale through many small instances |  |
| 2026-11-13 | License GPLv3; name Ready Player-2 (provisional) |  |
| 2026-11-13 | Feasibility review: feasible in a narrower form; prototypes before more decisions |  |
| 2026-11-13 | Skyrim layer choice reopened | Reborn shares quests through a party leader; the OASIS goal favors persistent worlds |
| 2026-11-13 | Steve's blocks first; mining Skyrim terrain later |  |
| 2026-11-13 | Long-term goal restated: a Ready Player One-style interconnection of many games |  |
| 2026-11-13 | Online only: no offline single-player version | Private worlds are online instances; single-player runs are for development testing only |
| 2026-11-13 | Claude writes most of the code; the owner tests and learns along the way | See 11.1 |
| 2026-11-13 | Keizaal Online reviewed: evidence that SkyMP scales, not a base to build on | Strengthens the SkyMP lean for O1; a portal into Keizaal is a possible later partnership |
| 2026-11-13 | `MASTER_DESIGN.md` in the repository is the source of truth | Replaces the claude.ai copy; decisions are logged here directly, and NOTES.md was retired |
| 2026-11-13 | Prototype 1 built: Fabric mod with a data-driven Force Shout | Setup choices in 8.1 are PROPOSED until confirmed |
| 2026-11-13 | Non-commercial: no sales, paid features, paid early access, or ads | Principle 13; replaces "review terms before any monetization". A one-time terms review stays open (O14) |
| 2026-11-13 | Sampling: the hub's asset importer loads sounds, textures, simple models, and game data from the player's own installs into a private local cache | 4.10. Never redistributed or committed; behavior is not sampled. Priority: sounds, then textures and data, then simple models; no animations |
| 2026-11-13 | Sample first: anything in a supported game is sampled, never hand-recreated; generic converters and players only; placeholders temporary | Principle 14; 4.10 updated. Prototype 1's look, tuning, and name are now placeholders (8.1) |
| 2026-11-13 | Sampling plan approved and version 1 built: .NET importer with Mutagen and FFmpeg; generic shout translator with condition support in the Minecraft adapter; cache resource pack loaded by a client mixin | 8.2. Translation numbers PROPOSED; visuals and the spoken voice still placeholders |
| 2026-11-14 | Phase 1b, step 1 passed: Minecraft in background mode costs about 0.4% CPU, 0.2% GPU, and 2.3 GB RAM behind Skyrim on the owner's PC | Section 12. Known issue: 30-second loading screen when entering |
| 2026-11-14 | No time freeze for parked characters, even in single player: the game is online, so the world keeps running; the character is away in a holding cell and returns to the exact spot | 4.11, owner |
| 2026-11-14 | Build order revised: Steve-block feasibility test, safe home, bridge, portal loop, avatar rendering, then the multiplayer layer and multiplayer | Section 12. Owner: test whether blocks work before the bridge; a temporary test key stands in for Steve |
| 2026-11-14 | Parked home-game characters are kept safe (holding cell, frozen time, protection) in single player; multiplayer answer open | 4.11, O22 |
| 2026-11-14 | NucleDoom and Plasmid studied as references (both LGPL-3.0, Minecraft 26.3) | 11.3, `docs/research/mashup-references.md` |
| 2026-11-14 | Phase 1b passed: Skyrim background mode (plugin 0.3: audio engine paused, 10 fps cap) costs about 1.5% CPU, 2.3% GPU, 1.9 GB RAM behind Minecraft | Section 12. Principle 17 stands. Hardware requirement PROPOSED: visited game plus about 3 GB RAM |
| 2026-11-14 | Phase 1b, step 3a passed: our SKSE plugin loads in the Skyrim 1.6.1170 test copy and tracks front/background | Section 12 |
| 2026-11-14 | Version pins: Minecraft 26.3; Skyrim 1.6.1170, in a separate downgraded test copy | 7.4, 8.1. Owner delegated ("do what is best for the project's success"). 1.6.1170 is the only version both multiplayer layers support; 1.7.104 would rule out SkyMP |
| 2026-11-14 | Skyrim plugins are copied straight into `Data\SKSE\Plugins` with every added file listed, not installed through Mod Organizer 2 | Owner left it to Claude ("whatever is better for getting it to work"); MO2's support for Skyrim 1.7 is unconfirmed |
| 2026-11-14 | Skyrim adapter built on CommonLibSSE-NG 16.5.0 (GPL-3.0-or-later), Visual Studio 2022 Build Tools, vcpkg; SKSE 2.3.1 and Address Library 13 for Skyrim 1.7.104 | 11.3; Phase 1b, step 3. *SKSE 2.3.1 for 1.7.104 superseded the same day by the 1.6.1170 pin: SKSE 2.2.6.* |
| 2026-11-14 | Phase 1b, step 2 passed: Skyrim keeps running behind Minecraft with `bAlwaysActive=1` in Skyrim.ini; minimized it costs about 8% CPU, 1.4% GPU, 1.8 GB RAM | Section 12. CPU and audio left for the step 3 plugin |
| 2026-11-14 | Background frame cap applies only while nothing from that game is on screen; menus and composited avatars run at full frame rate | 4.11. Owner's requirement; rule PROPOSED |
| 2026-11-14 | Bridge 0.1: local WebSocket hub (.NET), JSON messages, IXWebSocket in the Skyrim plugin, Java's built-in WebSocket in the Minecraft mod | 4.6, 11.3, `protocol/bridge.md`. PROPOSED by Claude. Owner tested it in both games: works |
| 2026-11-14 | JSON, not Protobuf, for messages between the adapters and the local hub | 4.6, `protocol/bridge.md`. DECIDED (owner). Protobuf stays planned for hub to Nexus; the .NET hub and the WebSocket libraries stay PROPOSED |
| 2026-11-14 | Step 4 split into 4a (trips and window swapping), 4b (walk-in portals), 4c (an item through the ledger); bridge 0.2 adds `portal` and `trip`, and each adapter decides how to arrive and depart | Section 12, `protocol/bridge.md`. PROPOSED by Claude |
| 2026-11-14 | 4a passed; 4b (portals) and 4c (ledger) postponed; step 5 (avatar rendering) next | Section 12. DECIDED (owner): "the concept is working" |
| 2026-11-14 | Hub leaves the game behind instead of minimizing it | `protocol/bridge.md`. Restoring a minimized Skyrim left the Windows pointer showing; owner confirmed the fix |
| 2026-11-14 | Avatars must move exactly as in their home game, all animations working (owner's requirement); method: pose streaming, the home game animates the parked character and streams its skeleton pose to the visited world, which draws the sampled body. Compositing becomes optional; Steve still goes first | 4.4 item 1a, section 12. Requirement DECIDED (owner); pose streaming PROPOSED (from the owner's claude.ai discussion, reviewed by Claude Code) |
| 2026-11-14 | Step 5a go/no-go passed (pose streaming works in Skyrim); research for 5b to 5d: VRM bone names plus VMC layout for the stream, Steve in Skyrim by geometry streaming reusing SkyCraft (MIT, same game versions), SkyCraft's shared-memory link for per-frame data, ArmorStand as the base for the skinned Dragonborn in Minecraft. Mashup research confirms our two-games-running method | 4.4 item 1a, `docs/research/avatar-rendering.md`. Test results: owner; recommendations PROPOSED (Claude Code) |
| 2026-11-14 | Avatar method: a combination. Steve in Skyrim by geometry streaming adapted from SkyCraft (MIT; Minecraft poses and captures Steve, Skyrim draws him); the Dragonborn in Minecraft by pose streaming (5a) with a skinned renderer; our travel, bridge and hub stay; a shared-memory avatar link (SkyCraft's ring layout) carries per-frame data | 4.4 item 1a, section 12 step 5, `third_party/skycraft.md`. DECIDED (owner: "if our method is better use it or a combination", choice delegated to Claude Code) |
| 2026-11-15 | Principle 5 changed: an avatar keeps its home game's movement (speed, jumping, falling, fall damage), inventory and HUD, attack pace and own sounds; the visited world sets terrain, collision and damage units. Steve in Skyrim must feel exactly like Minecraft's Steve (step 5e) | Principle 5, section 12 step 5. DECIDED (owner) |
| 2026-11-15 | Controls and menus follow the character, not the game: the home game's keys (from its own settings) and only the avatar's own menus in every world; temporary "Skyrim menu" button in Minecraft's pause menu for testing | Principle 20. DECIDED (owner). Step 5e-1 confirmed by the owner the same day (HUD, inventory, camera) |
| 2026-11-15 | Unified avatar rule "body once, pose per frame" for every avatar (Steve's geometry stream to become part shapes once plus per-frame transforms); overlays only for 2D personal screens (HUD, menus), never 3D bodies; two efficiency items to measure | 4.4 items 1b to 1d. PROPOSED (owner's claude.ai discussion); Claude Code's review: the gain is for multiplayer, local geometry streaming is cheap, so switch when multiplayer avatars are built |
| 2026-11-15 | How Steve gets Minecraft movement in Skyrim (step 5e-4): while on a trip his Minecraft body stands in a new empty "away" dimension, 2048 blocks tall and aligned with Skyrim's coordinates (1 block = 70 units); Skyrim's collision streams to Minecraft as triangles, Minecraft's own physics moves him and Skyrim's player follows as a puppet (SkyCraft's method). Only on a trip; with the Y key alone Skyrim still moves him. Replaces the "limbo" parking dimension (kept only to rescue players saved in it) | Section 12 step 5e-4. PROPOSED (Claude Code); built November 15, untested |
| 2026-11-15 | Generalize the avatar link into game-neutral roles before more games: collision export and import in one triangle format, a visitor puppet, a neutral control vocabulary (move, jump, sneak, sprint, attack, use, inventory), each world's scale and axes in its manifest, and `protocol/avatar-link.md` as part of the common language. Shared memory stays the transport for per-frame data; the message format becomes neutral. Do it in step 5d, building the Dragonborn direction on the general roles | Owner's claude.ai review; Claude Code agrees. PROPOSED |
| 2026-11-15 | Game criteria 8 to 13 added (collision export, outside collision, injected input, 2D overlay, hiding the HUD, puppet player) | 11.4. PROPOSED |
| 2026-11-15 | Before planning 5d: go/no-go test of Minecraft blocks as collision in Skyrim's Havok physics for the Dragonborn's movement. Evidence it can work: SkyCraft's DigPhysics.cpp already adds Minecraft's blocks to the surfaces Havok's character controller moves against (its NPCs stand on and bump into blocks). Unproven: whole Minecraft terrain, and its addresses are for Skyrim 1.7.104. If it fails, principle 5 may need an exception for that direction | Section 12 step 5d. PROPOSED |
| 2026-11-15 | Each visiting avatar needs its own visitor body in the visited world (its own Skyrim character), not the home avatar's save | 4.8 item 4. OPEN |
| 2026-11-16 | One method for every character: appearance file (glTF) plus appearance description (game IDs) plus pose stream; own avatar exported live by the home game, others built by each viewer's sampler; one drawer per visited game; triangle streaming kept for Steve only until replaced | 4.4 item 1b, O21, `protocol/avatar-link.md`. DECIDED (owner: "sounds good go ahead"); formats PROPOSED |
| 2026-11-16 | Build for many games from the start, so work is not redone when games are added; only 3D games for now (Doom was only an example) | 4.13, 11.4. DECIDED (owner) |
| 2026-11-16 | 5d method: our own renderer in Minecraft (skinned on the CPU, drawn as a normal entity; ArmorStand rejected: archived, 1.21.8 only, unstable API); the body is rebuilt on each viewer's PC from their own Skyrim install by the importer (NiflySharp to glTF with SharpGLTF), from a short appearance description; the player's face is OPEN | `docs/research/avatar-rendering.md` 3.1, 11.3. PROPOSED (Claude Code) |
| 2026-11-16 | Owner's idea: Steve's bed in Skyrim sets his respawn point and saves, as in Minecraft; unsure how it works with online Skyrim servers | 4.12 item 9, O23. OPEN (owner's idea; mechanics to decide with O1) |
| 2026-11-15 | Order after 5e-2: 5e-3 (sounds), then 5d (the Dragonborn in Minecraft, starting with its go/no-go test) because how it works is still unknown; the rest of 5e-5 (hunger, bows, shields, item use, lighting) waits; the Skyrim multiplayer layer after that | Section 12 step 5. DECIDED (owner) |
| 2026-11-15 | Step 5e-2 combat numbers and Steve's death in Skyrim: damage shares with standard health 20 and 100; Minecraft's death skipped while visiting, Steve returns to his arrival spot with his items; no Skyrim skill training for Steve | 4.12 item 8. PROPOSED (Claude Code; follows items 1, 5 and 7). SkyCraft instead kills the Skyrim player, which reloads the save |
| 2026-11-13 | Two-game cap: each player runs only the visited world plus their own home game; other avatars sampled from the viewer's install | Principle 18. Resolves O20. Makes sampling models and animations required (4.4, 4.10) |
| 2026-11-13 | Only easily moddable games, each with full support for being visited and being a home; criteria checklist added | Principle 19, 11.4. Two-role idea not adopted |
| 2026-11-13 | Scaling rules: one adapter per game, common formats as hubs (glTF, Ogg, the common language), items described by traits with per-item rules as overrides | 4.13, section 9. Known limits recorded |
| 2026-11-13 | Home game always runs in background mode for every player; avatar's own systems never translated | Principle 17. DECIDED pending Phase 1b; fallback decision: translate the avatar's own state. Replaces 4.7's one-client rule |
| 2026-11-13 | Prototype 5's core feasibility tests moved up to Phase 1b, before Phase 2 | Section 12. Phase 2's version check and toolchain move into Phase 1b |
| 2026-11-13 | Voice type read from the player's newest Skyrim save (race and sex, then the race's default voice); shouts need line of sight | Importer and adapter |
| 2026-11-13 | Owning the games is required, with no fallbacks: every player owns every game used in their session; the hub checks libraries before joining | Principle 16. Owner chose "the session's games" over "every supported game". Fallback sounds, models, VRM, and the placeholder ability removed |
| 2026-11-13 | Single player first, multiplayer later, always designed with multiplayer in mind; LAN check postponed; no recruiting milestone | Principle 9 note; Phase 1 steps 7 and milestone |
| 2026-11-13 | Existing shout mods evaluated: not reused | `docs/research/shout-mods.md` |
| 2026-11-13 | Spoken shout voice sampled (importer 1.1); ability format 0.2 adds `voice` | 8.2 item 6; `protocol/ability.md` |
| 2026-11-13 | Effect player (Phase 1, step 6) and the demo video moved to after prototype 5 | Compositing may make the effect player unnecessary; placeholder visuals stay until then |
| 2026-11-13 | Universal Moder not installed; read its files on GitHub when needed | O18. The VS Code extension cannot install plugins, and the owner tests personally |
| 2026-11-13 | Stay on Minecraft 26.3 | 8.1. Native transfers and cookies are present; the survey's 1.21.x recommendation predates knowing we were on 26.3 |
| 2026-11-13 | Planned dependencies recorded from the tools survey | 11.3; survey verified and corrected in `docs/research/tools-survey.md` |
| 2026-11-13 | Item messages and ledger to follow Archipelago's patterns (namespaced IDs, per-world data packages, indexed resync) | 4.9.9. PROPOSED, for prototype 4 |
| 2026-11-13 | Owner keeps testing personally; Universal Moder approved, testing tools only on request | 11.2, O18 |
| 2026-11-13 | Quality bar: Ready Player One-level polish; avatars appear as themselves at home-game fidelity | Principle 15. Owner's requirement: the actual Dragonborn in Minecraft |
| 2026-11-13 | Avatar appearance comes from the home game, by compositing or sampling; project-made or generated models are fallback only | 4.4. Supersedes the earlier appearance wording. *Fallback part superseded the same day by principle 16* |
| 2026-11-13 | Use existing tools when they help; Universal Moder evaluated and recommended as a plugin | 11.2 and `docs/research/universal-modder.md`. Install waits on the owner (O18); avatar compositing added to prototype 5 |
| 2026-11-13 | Ability format 0.1 written as the first common-language spec, with neutral units | `protocol/ability.md` and schema. PROPOSED. Adapter and content files converted; shout behavior unchanged |
| 2026-11-13 | Build plan adopted: phases 0 to 5 with a build, test, fix, commit loop per step | Section 12 replaced. Steps already finished are marked done |
| 2026-11-13 | Death rule changed: only items native to the world you die in follow its death rules; home gear and other worlds' items stay with you; origin decides | Principle 7; supersedes "for everything you carry". Owner chose option (b) |
| 2026-11-13 | Prototype 5 added: home-world authority with background mode, tested by background client and by server | 4.11. Challenges 4.7 and 4.9; open option O15 until tested |
| 2026-11-13 | Translation is the always-on base layer; home-world authority is an optional upgrade on the same common-language messages | 4.11. *"Optional upgrade" superseded the same day by principle 17 (required, pending Phase 1b).* One system with an upgrade, not two systems. PROPOSED |
| 2026-11-13 | Damage crosses worlds as a share of health plus a type, with a defense cap (default 50%); the visited world decides death | 4.12. PROPOSED (O16); visitor death in Skyrim PROPOSED (O17) |
| 2026-11-13 | Avatars may use sampled models, not only original ones | 4.4. Original models stay as the PROPOSED fallback for viewers without the source game and for animation. *Fallback superseded by principle 16* |
| 2026-11-16 | Live exporter format (5d-5b): every model Minecraft draws for the player is its own set of bones (body parts keep their plain names, others get the model's name in front); held items ride rigidly on the hand bone; dye and tint colours travel as vertex colours (COLOR_0); the hurt flash travels as an overlay flag in the pose (link version 15) | `protocol/avatar-link.md` sections 4, 6 and 9. PROPOSED (Claude Code) |
| 2026-11-16 | Build order after Steve moves to the shared method: first the Dragonborn really working in Minecraft (playable, not only drawn), then the Skyrim multiplayer layer | Section 12; `docs/PROGRESS.md`. DECIDED (owner) |
| 2026-11-18 | The Dragonborn in Minecraft keeps Skyrim's own movement (option A): Minecraft's terrain becomes **real collision objects** in Skyrim's physics, not invisible planes added to the character controller. Reason: the planes (5d-0) hold him up, but Skyrim's ground check never accepts them (two fixes failed: he floats and cannot jump again), and arrows, items, bodies and the camera would ignore them. Option B (Minecraft moves him with Skyrim's numbers) is the fallback if A proves impossible | Section 12 step 5d; supersedes the planes method of the 2026-11-15 go/no-go entry. DECIDED (owner). How the objects are made (one placed object per block first, merged shapes later) is PROPOSED (Claude Code) |
| 2026-11-18 | 5d-7 plan: Minecraft sends the chunk sections near the Dragonborn (owner's idea), each block's own collision boxes merged into large boxes in the mod; Skyrim places them from a generated set of invisible power-of-two boxes in a new empty interior cell, positions relative to an anchor; new link ring (version 17); then Skyrim moves Minecraft's player. Owner's bevel idea kept as a small adjustable bevel, added only if he catches on edges | `docs/research/minecraft-terrain-in-skyrim.md`; section 12 step 5d. DECIDED (owner confirmed the plan, November 18) |
| 2026-11-18 | After the 5d-7a test: while in Minecraft the Dragonborn's jump reaches Minecraft's 1.25 blocks (Skyrim's is about 1.09, barely one block); he walks up ledges up to 0.6 blocks as in Minecraft; the boxes are hidden but solid in the end (shown for tests); Minecraft's water becomes Skyrim water so he swims the Skyrim way. Order: jump and hidden boxes, slabs and stairs, water after 5d-7b. Method for the step: a step assist lifting him from the box list (Skyrim has no step-height setting), in place of hidden ramps | Section 12 step 5d; `docs/PROGRESS.md` 5d-7. DECIDED (owner); the step-assist method is PROPOSED (Claude Code), ramps the fallback |
| 2026-11-18 | 5d-7b2: the visiting Dragonborn is played from Minecraft's window with Skyrim's own controls (principle 20): Skyrim's movement keys from its control map and the mouse go to Skyrim, which moves and turns him with its own handlers; Minecraft's camera follows Skyrim's camera. For now only movement and look: other keys and the mouse buttons stay Minecraft's (chat, commands and its pause menu for tests) until Skyrim's menus and combat can be shown in Minecraft | Section 12 step 5d; `docs/PROGRESS.md` 5d-7. PROPOSED (Claude Code), applies DECIDED principle 20 |
| 2026-11-19 | 5d-7c: long walks in Minecraft. Skyrim's space for the visiting Dragonborn has a limited size (it throws him back past its edge), so the world is re-centred instead of the space made endless (owner's idea: "have the world move but don't actually move the Dragonborn"). When he gets far from the space's centre (about 150 blocks), a second copy of all boxes is placed shifted by whole sections while he keeps walking on the old ones; once the copy is solid, he is moved by the same amount in one frame and the old copy is deleted, so there is no pause. Minecraft always gets his real position. Built after the 0.36 test confirms the space's size is the cause | Section 12 step 5d; `docs/PROGRESS.md` 5d-7. DECIDED (owner, "seems like a good solution"); the cause it rests on is UNVERIFIED until the 0.36 test |
| 2026-11-19 | Multiplayer priority for visitors: every fix must also work with several players; your own visiting avatar must stay exactly in sync with your own game, while other players' visitors may lag or drift a little ("you won't really notice"). First use: each player's own client tells the server it is the visiting Dragonborn, so the server stops correcting that player's Skyrim-driven moves (any client can claim it; a server setting to refuse it is PROPOSED for later) | Section 12 step 5d; `docs/PROGRESS.md` 5d-7. DECIDED (owner); the claim-and-trust method is PROPOSED (Claude Code) |
| 2026-11-19 | Characters: the launcher's picker sets your character (for now the Dragonborn or Steve), and you stay that character in every world for the whole session; no switching mid-game. Many Dragonborns and many Steves can exist, each a separate character, like choosing a class in an MMO. Test switches (J, Y) are test tools only | Section 4.4 item 1e. DECIDED (owner). Open: several characters of one kind per player |
| 2026-11-19 | While the Dragonborn visits Minecraft he takes Skyrim's fall damage (his home game's rule), for now. O24 (several characters of one kind per player) stays open | Section 4.12; `docs/PROGRESS.md` 5d-7. DECIDED (owner), for now |
| 2026-11-19 | Minecraft's water for the visiting Dragonborn: Skyrim's own kind of placed water (an activator whose mesh holds a swim box on Havok's water layer), generated by the importer in 125 sizes; Minecraft sends merged water columns with the terrain; water objects are reused, not removed, while he plays (crash risk). Steve's swimming in Skyrim's placed rivers is left for later polishing | Section 12 step 5d; `docs/research/minecraft-water-in-skyrim.md`. DECIDED (owner: "sounds good build the test") |
| 2026-11-19 | Water method for the visiting Dragonborn (5d-8b): one big invisible swim piece (512 x 512 blocks, 384 deep: all of Minecraft's height, owner, November 19) in the middle of the space, on near Minecraft water, moved only for a new water height; replaces the earlier ProcessInWater idea and the piece grids, since every join between pieces costs Skyrim a frame of water | Section 12 step 5d; `docs/research/minecraft-water-swim-gaps-summary.md`. Owner's choice; DECIDED (owner's test passed, November 19: long lake swim, two re-centrings, no dips) |
| 2026-11-19 | Build order: the Dragonborn in Minecraft is finished first (his real character: race, face, worn armour and weapons; his combat; Skyrim's interface over Minecraft), before the Skyrim multiplayer layer | Section 12; `docs/PROGRESS.md`. DECIDED (owner). Sub-order PROPOSED: real character, combat, interface |
| 2026-11-19 | 5d-6a: Skyrim's live exporter writes the player's own character (every visible shape of the third-person 3D: body, sculpted face, hair, armour, weapons) as a .glb in the folder ReadyPlayer2/cache/skyrim/avatar/live under %LOCALAPPDATA% when the look changes; its path goes with the pose (avatar link 22). The file's bind pose is the pose at export time, not the skeleton's rest pose (the drawer only needs matching inverse bind matrices). Face tint, skin tint and normal maps later (5d-6b) | `protocol/avatar-link.md` sections 2, 4 and 10; `adapters/skyrim/src/DragonbornExporter.cpp`. PROPOSED (Claude Code) |
| 2026-11-20 | Order after 5d-6a: skin tint (5d-6b), then camera parity (Minecraft's camera where Skyrim's is while he visits), then Skyrim's interface over Minecraft; the missing finger bones (live skeleton 50 of 99) wait; TEMPORARY diagnostics stay until surely unneeded | `docs/PROGRESS.md` 5d-6. DECIDED (owner) |
| 2026-11-20 | Skyrim's interface over Minecraft as an overlay: Skyrim's menus drawn into a see-through texture (one interception of the Scaleform movie's Display), sent through a new picture buffer, drawn last by Minecraft; compass, activation prompt and enemy health hidden at first; all input to Skyrim while one of its menus is open | `docs/research/skyrim-interface-in-minecraft.md`. DECIDED (owner confirmed the plan, November 20). His Skyrim menus do not pause the world, here or in Skyrim multiplayer: DECIDED (owner) |
| 2026-11-20 | Shaders in Minecraft: try Iris (with Sodium) and a shader pack now, in the test client only, then make the visiting Dragonborn lit realistically; the spell crash is dropped unless it happens again | `third_party/iris-sodium.md`; `docs/PROGRESS.md`. DECIDED (owner). Method for his lighting (his Skyrim normal and shine maps as labPBR maps for the pack) PROPOSED |
| 2026-11-20 | Order: the Dragonborn's combat in Minecraft before perfecting his lighting. Combat method: the mirror of Steve's combat (invisible Skyrim stand-ins for Minecraft's mobs so Skyrim's own combat decides his hits; mob hits land through Skyrim's own hit code) | `docs/research/dragonborn-combat-in-minecraft.md`. Order and method DECIDED (owner: "go ahead") |
| 2026-11-22 | Death follows the visited world's normal rules for every visitor: in Minecraft the normal death screen, death message and respawn at his bed or the world spawn (the Dragonborn as Steve); items always drop on death in Minecraft and never in Skyrim, whatever game the visitor is from (Minecraft drops not built yet); Skyrim fall damage stays for the visiting Dragonborn | 4.12 items 7 and 10; replaces the PROPOSED "back to where he arrived" rule in `docs/research/dragonborn-combat-in-minecraft.md`. DECIDED (owner) |
| 2026-11-23 | Prototype 3 research: v1 on Skyrim Together Reborn (real quests, NPCs and dungeons for groups of up to 8), SkyMP kept for a later persistent shared world; Steve's blocks and every visitor's avatar travel through our own coordinator, so blocks no longer decide the layer; tests: STR with our plugin on one PC first, a cheap SkyMP compatibility check, then two players | 7.1; `docs/research/skyrim-multiplayer-layer.md`. PROPOSED (Claude Code) |
| 2026-11-23 | Skyrim layer: Skyrim Together Reborn first, "and see how it goes"; SkyMP stays possible. Later, our own launcher (the hub) is where you select your character and host a server | 7.1, 4.1; O1. DECIDED (owner). How the hub starts Skyrim Together's launcher (or does its loading itself) is part of test 1 |
| 2026-11-23 | Death with Skyrim Together: during a Dragonborn visit his Skyrim health never reaches zero, so Skyrim Together's death system never starts; Minecraft runs the death and he kneels (animation only) until respawn; deaths in Skyrim follow Skyrim Together's system | 4.12 item 11. DECIDED (owner: "go with option A"; a ragdoll was tried and dropped for the kneel) |
| 2026-11-23 | Launcher: main screen Play and Settings; Play lists characters from every game, create or pick, then Find World (host or join); characters change only in the launcher; Avalonia; Prism Launcher for Minecraft; 8-bit arcade look; all multiplayer connecting from the launcher; travel through our own overlay, portals optional; a written launcher adapter per game | 4.1, 4.4 item 1e, 11.4 items 14 and 15; `docs/research/launcher-plan.md`. DECIDED (owner, through a claude.ai discussion); the overlay's build (a launcher window over the game) PROPOSED |
| 2026-11-23 | Only two games ever run (home game and current world); other games start only on travel, behind our loading screen, and close when left; no pre-starting; host servers start on demand. O24: several Dragonborns; one Steve per Minecraft account with several worlds | Principle 18, 4.4 item 1e, O24. DECIDED (owner) |
| 2026-11-23 | Loading screens last until the next game is loaded and ready to swap over (no fixed length), and end with the player in the next world able to move: no main menu; each game starts straight into the world and reports ready. Travel overlay and loading screen drawn inside the games like the existing overlays (owner's idea, so true fullscreen stays possible; replaces the floating-window build) | 4.1, 11.4 item 14; `docs/research/launcher-plan.md`. DECIDED (owner) |
| 2026-11-23 | Launcher L1 development tools: until the character screen (L2) Settings picks the home game and Skyrim Together on or off; each game card has a Start button (test tool while trips need both games); the hub log and command box sit on the games screen; start time measured to "loaded and connected" until L2 adds the real ready signal (owner: "all those test tools are good with me"). | Owner, after the L1 test; docs/research/launcher-plan.md |
| 2026-11-23 | Character screen redesign: an MMO-style selection screen with one circle per game (corrected by the owner the same day from one circle per character), each circle pixel art inspired by its game with no heads, the stone and blocky ring styles; clicking a circle shows that game's characters and saves or worlds with pictures; our 8-bit style, no 3D; plan first, build later. Layout details PROPOSED | `docs/research/launcher-plan.md`, "Character screen layout". DECIDED (owner, after the L2a test) |
| 2026-11-24 | Launcher L3: Skyrim connects by itself through a small `--connect <address>` option added to Skyrim Together in our own copy of its source, offered to its project (A1); Minecraft hosting in L3 by our mod opening the host's world to the network (Open to LAN), the dedicated server stays in L4 (B); joining by the host's IP address, no invite codes (C; owner: "no need for invite codes"). Whether internet play later needs the rendezvous service (section 5, phase 2) or port forwarding: not changed, to confirm with the owner | `docs/research/launcher-plan.md`, "L3 plan". DECIDED (owner) |
| 2026-11-25 | Sessions follow the host: a joiner always joins the world the host is in now (for example a Dragonborn host visiting Minecraft: friends join Minecraft); when the host travels, everybody travels with them; a player who leaves for another world by themselves becomes the host of that world, and friends can join them there. Only two games run per player (home game and the world visited); no Minecraft server on demand: the world is served by the host's own game (Open to LAN, Skyrim Together's server). Travel through our own overlay menu, the same in every game. Real Minecraft accounts (the account check stays on). The host's picked world is the shared one | Section 5, launcher plan "L4 plan". DECIDED (owner, November 25: "if i am hosting as the dragon born and am in MC when a player joins they will join into MC. If the host travels to a new world it brings everybody"); details still open (launcher plan, "L4 plan", questions) |
| 2026-11-25 | Each Dragonborn has one Minecraft world of his own, made on his first trip to Minecraft; a friend's character in the host's world has that world's inventory until the cross-world inventory; owning every game in Ready Player-2 is a requirement; when a player leaves alone, the group stays with the host and anyone may leave too (to that player or anywhere, as their own host); no backups before sharing a world | Section 5, 4.4 item 1e, launcher plan "L4 plan". DECIDED (owner) |
| 2026-11-25 | Easy install before group travel: launcher step L6 (player package and setup screen) moves ahead of group travel, and the second PC is its first test; install in as few steps as possible. Prism Launcher and Address Library (unchanged, crediting meh321) ship with Ready Player-2 | Launcher plan "L6 findings"; third_party/. Order DECIDED (owner); shipping both PROPOSED |
| 2026-11-26 | Player install (L6): one Setup.exe (Inno Setup, per user, no administrator rights); the Skyrim 1.6.1170 copy is a full copy next to the Steam library (about 20 GB); Steam sign-in for its files by QR code or name and password; SKSE downloaded from its own site on the player's PC (its rules forbid shipping it) | Launcher plan "L6 plan". DECIDED (owner); the SKSE download PROPOSED |
| 2026-11-28 | Group travel built in steps L4b-1 to L4b-5: the session carries the game the host is in (`host_world`, session protocol 0.2) and joiners' launchers follow by themselves (start that game in the host's world, then the same trip); then start on travel with the Dragonborn's own Minecraft world, Minecraft changing worlds by itself, Steve following into Skyrim, leaving alone | Launcher plan "L4b plan". PROPOSED (Claude Code); open for the owner: which Skyrim save Steve's visits load, and the Dragonborn's world settings |
| 2026-11-28 | Steve following the host into Skyrim loads a hidden visitor character, made by the launcher the first time (our plugin starts a new game, skips the opening, saves); the player never plays it. The Dragonborn's own Minecraft world (made on his first trip there) is survival, normal difficulty, random seed, named after him | Launcher plan "L4b plan". DECIDED (owner, November 28) |
| 2026-11-28 | Minecraft shaders for players: off by default; a launcher Settings switch turns them on, and then they stay on at every start. The shader pack (Complementary Reimagined, personal-use licence) is downloaded from Modrinth onto the player's PC when switched on, never shipped | Launcher 0.7.3; third_party/iris-sodium.md. DECIDED (owner, November 28) |
| 2026-11-28 | Updates from GitHub Releases: an installed launcher checks for a newer release at start and in Settings (CHECK FOR UPDATES), downloads the installer, checks its SHA-256 and installs it, then starts again; releases are made with scripts/publish-release.ps1. The repository goes public (owner's choice); before that, Prism is no longer shipped but downloaded by setup from its own GitHub release, so our installer never carries Prism's Microsoft sign-in key | Launcher 0.8.0; third_party/prism-launcher.md. Updater and going public DECIDED (owner); not shipping Prism PROPOSED (Claude Code), owner said go ahead |
| 2026-11-28 | Try the CSVO graphics modlist (Wabbajack, Community Shaders, about 150 mods, Skyrim 1.6.1170) with Ready Player-2: installed by each player with Wabbajack (never bundled; the second PC reuses this PC's downloads); the launcher would start Skyrim through CSVO's Mod Organizer 2; both PCs run the same CSVO for multiplayer | Launcher plan "CSVO option". Trying it DECIDED (owner); the plan PROPOSED (Claude Code) |

## 17. How We Use This Document

- When a decision is made, mark it DECIDED and add a line to the Decision Log.
- When something changes, update the relevant section and note why in the log.
- Mark facts we rely on but have not confirmed as UNVERIFIED, and remove the label once a source or test confirms them.
- At the start of future sessions, read this document before proposing changes.
