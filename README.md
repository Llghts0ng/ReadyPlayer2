# Ready Player-2

An open-source, non-commercial mod platform that links real games into one network of worlds.
You pick one persistent avatar almost like choosing a class in an MMO. That decides how you play and how you interact with each world. Travel between games through
portals, and keep your avatars abilities and a cross-world inventory. First games: Minecraft Java Edition
(Fabric) and Skyrim Special Edition. Licensed under GPLv3.

**Status:** early prototypes. Prototype 1 is done: the Dragonborn's Unrelenting Force works in
Minecraft with its real words, timing, cooldowns, sounds, and spoken voice, sampled from the player's
own Skyrim install (single player; visuals are still placeholders). Steve mostly works in Skyrim minus building and some combat issues.

You need your own copies of every game used in your session. The project never includes or shares game files:
it reads assets from your own installs at runtime ("sampling") into a private local cache.

## Where things are

| Folder | What it holds |
| --- | --- |
| `MASTER_DESIGN.md` | Every decision, open question, and unverified assumption (source of truth) |
| `docs/` | Setup guide, research notes, and the progress log |
| `protocol/` | The common language every game shares (effects, items, avatars) |
| `content/` | Data: avatars, abilities, item rules |
| `adapters/minecraft/` | The Minecraft (Fabric) mod |
| `adapters/skyrim/` | The Skyrim plugin |
| `importer/` | Sampling tools that read your game files into the cache |
| `hub/` | Launcher app (later) |
| `nexus/` | Session coordinator (later) |
| `third_party/` | Notes and licenses for reused mods and tools |
| `scripts/` | Test helpers, such as the Phase 1b measurement script |
| `cache/` | Your sampled game files; never uploaded |

## Getting started

See [docs/setup.md](docs/setup.md).
