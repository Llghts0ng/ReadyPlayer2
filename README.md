# Ready Player-2

An open-source, non-commercial mod platform that links real games into one network of worlds.
You pick one persistent avatar (for example Steve or the Dragonborn), travel between games through
portals, and keep your abilities and a cross-world inventory. First games: Minecraft Java Edition
(Fabric) and Skyrim Special Edition. Licensed under GPLv3.

**Status:** early prototypes. Prototype 1, a Dragonborn shout in Minecraft, builds and loads in a
test client.

You need your own copies of the supported games. The project never includes or shares game files:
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
| `cache/` | Your sampled game files; never uploaded |

## Getting started

See [docs/setup.md](docs/setup.md).
