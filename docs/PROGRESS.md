# Progress log

Read this at the start of every session. At the end of every session, add a new entry at the top
of "Sessions" and update "Tasks". Decisions go in `MASTER_DESIGN.md`, not here.

## Tasks

Open, in rough order:

1. ~~Step 1a: playtest the shout~~ Done: the owner confirmed the shout works.
2. ~~Research before building~~ Done: see [research/sampling-tools.md](research/sampling-tools.md).
   **Waiting on the owner** to approve the recommendation (a .NET importer using Mutagen and FFmpeg;
   version 1 = sampled sounds and data) and to install the .NET SDK.
3. **Multiplayer check for prototype 1:** a second player on a LAN world sees the shout.
4. **Owner to confirm:** master design 8.1 setup choices (PROPOSED); whether donations for server
   costs are allowed (section 5, phase 3); the Git author name to use on commits.
5. **Before prototype 2:** check whether SKSE, Skyrim Together Reborn, and SkyMP support
   Skyrim 1.7.104 (the owner's version; master design 7.4).
6. Tag `prototype-1` in Git once prototype 1 is done; tidy-up review at that milestone.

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

**Broken or unconfirmed**
- The shout's sound, particles, numbers, and name are placeholders under principle 14.
- Commits use a placeholder author name ("Ready Player-2").

**Next**
- Owner approves (or changes) the research recommendation and installs the .NET SDK; then Claude
  builds importer version 1 (sampled shout sounds and data).
