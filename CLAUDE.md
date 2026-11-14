# Ready Player-2: instructions for Claude Code

## Read first
Before proposing changes, read `MASTER_DESIGN.md` in this folder. It records every decision,
open question, and unverified assumption for the project. This file is the source of truth;
the older copy in the project owner's claude.ai account is no longer kept in sync.

## The project in one paragraph
Ready Player-2 is an open-source (GPLv3) mod platform that links real games into one
Ready Player One-style network of worlds. A player picks one persistent avatar (for example
Steve or the Dragonborn), travels between games through portals, keeps their abilities and a
cross-world inventory, and plays as a native participant in each world. First games:
Minecraft Java Edition (Fabric) and Skyrim Special Edition. Online only; multiplayer required.

## Who you are working with
The project owner does not program yet and is learning along the way. You write and edit most
of the code. Explain each step in plain language, give one clear instruction at a time when the
owner must act (install something, launch a game, click something), and tell them exactly what
to send back (a screenshot, a log file, an error message). Never assume they know a term; define
it briefly the first time.

## Working rules
- Point out when an idea is weak or incorrect. Do not agree just to agree.
- Keep game installs where Steam and the launchers put them. Never move or modify original game
  files; install mods the normal way, into a separate test profile for Minecraft.
- Never commit or redistribute game files or anything copied from Skyrim or Minecraft. Committed
  assets are original. Game assets may only be sampled at runtime from the player's own installs
  (master doc 4.10).
- Sample first (master doc principle 14): never hand-recreate a sound, texture, model, effect, or
  stat that exists in a supported game. Build generic converters or players instead; placeholders
  are temporary and must be labeled as such.
- The project is non-commercial: never add sales, paid features, paid early access, or ads.
- Commit work with Git in small, clearly described steps so anything can be undone.
- When a decision is made or changed, update the relevant section of `MASTER_DESIGN.md` and add
  a line to its Decision Log (section 16). Only the owner's confirmed choices are DECIDED; your own
  recommendations go in as PROPOSED until the owner confirms them.
- Mark facts you rely on but have not confirmed as UNVERIFIED.

## Current phase: prototypes (master doc section 12)
1. Dragonborn shout in Minecraft (Fabric mod). Start here.
2. Steve block in single-player Skyrim (development test only).
3. The same block in multiplayer on Skyrim Together Reborn and on SkyMP; decides the Skyrim layer.
4. Portal loop: close one game, settle the item ledger, launch the other.

## Folder layout (planned)
- `adapters/minecraft/`  Fabric mod
- `adapters/skyrim/`     Skyrim plugin
- `hub/`                 launcher app
- `nexus/`               session coordinator
- `protocol/`            shared message schemas
- `docs/`                design notes and guides
