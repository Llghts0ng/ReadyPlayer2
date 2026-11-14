# Progress log

Read this at the start of every session. At the end of every session, add a new entry at the top
of "Sessions" and update "Tasks". Decisions go in `MASTER_DESIGN.md`, not here.

## Tasks

Open, in rough order:

1. ~~Step 1a: playtest the shout~~ Done: the owner confirmed the shout works.
2. ~~Research before building~~ Done: see [research/sampling-tools.md](research/sampling-tools.md).
   Approved by the owner and built as importer version 1 (master design 8.2).
2a. ~~Playtest the sampled shout~~ Done: the owner confirmed it works as expected.
2b. Next sampling steps: the spoken shout voice (version 1.1), then research the generic NIF
   effect player for visuals (version 2).
3. **Multiplayer check for prototype 1:** a second player on a LAN world sees the shout.
4. **Owner to confirm:** master design 8.1 setup choices (PROPOSED); whether donations for server
   costs are allowed (section 5, phase 3); the Git author name to use on commits.
5. **Before prototype 2:** check whether SKSE, Skyrim Together Reborn, and SkyMP support
   Skyrim 1.7.104 (the owner's version; master design 7.4).
6. Prototype 5 (home-world authority, master design 4.11 and section 12), after the earlier
   prototypes: start with a Minecraft client in background mode behind Skyrim.
7. Tag `prototype-1` in Git once prototype 1 is done; tidy-up review at that milestone.

## Sessions

### 2026-11-13

**Done**
- Read CLAUDE.md and MASTER_DESIGN.md. Downloaded a portable JDK 25 into `Tools/` (checksum verified).
- Built prototype 1: Fabric mod for Minecraft 26.3 with a JSON-defined "Force Shout" (Z key or
  `/rp2 shout`), resolved on the server. The test client launches and loads the mod without errors.
- Recorded decisions in MASTER_DESIGN.md: it is now the source of truth; non-commercial (principle
  13); sampling (4.10); sampled avatar models allowed (4.4); sample first (principle 14).
- Organized the repository into the long-term folder layout, with a README in each folder, a
  stricter `.gitignore` (cache and game file types), and this progress log. Moved the shout's ability
  file to `content/abilities/`.
- Located the game installs for sampling (read-only) and saved them in
  `importer/game-paths.local.json` (ignored by Git; `game-paths.example.json` shows the format).
  - Skyrim SE 1.7.104 at the Steam default path, with Anniversary Edition content. Data archives
    total about 17 GB: sounds in `Skyrim - Sounds.bsa`, shout and effect records in `Skyrim.esm`.
  - Minecraft launcher folder `%APPDATA%\.minecraft`. Only 26.2 is downloaded there (asset index 32);
    the mod targets 26.3 (asset index 34), which the launcher fetches the next time it runs the
    latest release. Sounds are in `assets/objects` (named through `assets/indexes`); textures,
    models, and data are inside each version's jar.

- Owner playtested the shout: it works (step 1a).
- Researched sampling tools and confirmed locally, read-only: the shout's sounds are `.wav` in
  `Skyrim - Sounds.bsa`; `Skyrim.esm` links shout → words → spells → effects → sounds; FFmpeg on
  this PC decodes xWMA and encodes Ogg. Report in `docs/research/sampling-tools.md`.

- Installed the .NET 10 SDK (winget). Built `importer/` (Mutagen 0.54.4 and FFmpeg): it samples
  119 shouts and 71 sound events into `cache/` in about 8 seconds. Reworked the mod: multi-word
  shouts charged by holding Z, a generic Skyrim shout translator with condition support, a
  translation table in `content/translation/skyrim.json`, and a client mixin that loads the cache's
  sound pack. Verified in the test client log: the sampled shout loads with 3 words, the pack is
  active, and no sound files are missing.

- Recorded in MASTER_DESIGN.md: new death rule (principle 7, superseding the old one), prototype 5
  "home-world authority with background mode" (4.11, roadmap), translation as the base layer with
  home authority as an optional upgrade, and the damage and death translation (4.12).

**Broken or unconfirmed**
- Owner playtested the sampled shout: it works as expected (task 2a).
- Owner's PC (read locally): 61.6 GB RAM, AMD Ryzen 7 9800X3D (8 cores, 16 threads),
  NVIDIA GeForce RTX 5070 Ti. Relevant to a possible two-games-at-once test.
- The shout's visuals are still placeholders under principle 14; its sounds, numbers, and name are
  now sampled.
- Commits use a placeholder author name ("Ready Player-2").

**Next**
- Owner playtests the sampled shout (task 2a); then tune, and start version 1.1 (spoken voice).
