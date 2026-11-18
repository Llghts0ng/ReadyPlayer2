# Ready Player-2: instructions for Claude Code

## Read first
At the start of every session, read `docs/PROGRESS.md` (the live state: now, open tasks, the owner's test queue; short
on purpose) and, before building, `docs/dev-notes.md` (how to build and check each part, and pitfalls already found, so
fixes are never undone). Old detail lives in `docs/history/<year>-<month>.md` and `git log`: open them only when needed.

After each finished step: update PROGRESS.md (keep it under about 150 lines; finished items leave it), add a 3 to 5
line entry at the top of "Sessions" in the current month's history file, and add any non-obvious lesson to dev-notes.

Before proposing changes, read the relevant sections of `MASTER_DESIGN.md` in this folder. It
records every decision, open question, and unverified assumption for the project. This file is the
source of truth; the older copy in the project owner's claude.ai account is no longer kept in sync.

## Saving usage (owner's request)
- After each finished step, update `docs/PROGRESS.md` and tell the owner it is a good moment to
  start fresh with `/clear`. Never rely on a long conversation as memory; PROGRESS.md is the memory.
- Read `MASTER_DESIGN.md` by section (find headings first), only what the step needs, not whole.
- Say when a task is routine (doc edits, measurements, small fixes) so the owner can switch to a
  lighter model with `/model`, and when to switch back for hard engineering.
- Prefer small scripts in `scripts/` for repeated actions (launching test games, collecting logs).
- After the owner tests, read the logs with `scripts\collect-logs.ps1` (only Ready Player-2's lines, repeats folded)
  instead of whole log files.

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

## Contributors (more than one person, each with an AI)
The project owner (GitHub: Llghts0ng) decides; other contributors help with the code, usually through their own AI.
- Ask who you are working with if it is unclear. With a contributor, explain at their level, but decisions are still the
  owner's: record a contributor's or your own choice as PROPOSED, and only the owner's confirmed choices as DECIDED.
- Work on a branch named for the task (for example `dragonborn-ground-check`), never directly on `main`. Pull `main`
  before starting. The owner merges into `main` after testing.
- Claim a task before building it: put your name on its line in `docs/PROGRESS.md` ("[name] working on this"), so two
  people never build the same thing. Keep PROGRESS.md edits small, since everyone edits it.
- In-game tests that need the owner's games and judgement (feel, Skyrim) go to "Tests waiting for the owner".
- Commit messages say who worked on the change. Never commit game files, `cache/`, `Tools/` or `*.local.json`.
- New contributors: set up with `docs/setup.md`.

## Working rules
- Point out when an idea is weak or incorrect. Do not agree just to agree.
- Always use the best method or tool available for a job (owner's standing rule). Prefer
  established tools and libraries, such as Mutagen for Skyrim data, over hand-written code; write
  your own only when no suitable tool exists or it is a throwaway check, and say why.
- Keep game installs where Steam and the launchers put them. Prefer leaving the owner's original
  installs unchanged (separate test copies or profiles are usually more reliable); changing them is
  allowed when it is clearly the better way, with a backup first and a record of every change
  (owner's clarification, November 14, 2026). Install mods the normal way.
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

## Build plan (master doc section 12)
Phases 0 to 5: foundation; Dragonborn in Minecraft (prototype 1); home-game feasibility (Phase 1b,
prototype 5's core tests moved up); Steve in Skyrim (prototype 2);
choose the Skyrim multiplayer layer (prototype 3); portal loop (prototype 4); home authority
(prototype 5). The current phase and next step are at the top of `docs/PROGRESS.md`.

Every step follows one loop: build one small piece, the owner tests it in the game and reports
(screenshot or precise description), fix what is wrong, commit, update `docs/PROGRESS.md`.

## Folder layout
Each folder has a README saying what belongs there.
- `docs/`                guides, research notes, `PROGRESS.md`
- `protocol/`            the common language (effects, items, avatars)
- `content/`             data: `avatars/`, `abilities/`, `item-rules/`
- `adapters/minecraft/`  Fabric mod
- `adapters/skyrim/`     Skyrim plugin
- `importer/`            sampling tools that read the player's game files
- `hub/`                 launcher app (later)
- `nexus/`               session coordinator (later)
- `third_party/`         records and licenses of reused mods and tools
- `scripts/`             test helpers, such as the Phase 1b measurement script
- `cache/`               sampled game files; ignored by Git, never committed
- `Tools/`               local developer tools (portable JDK); ignored by Git

Git habits: commit after every working step with a clear message, tag milestones (for example
`prototype-1`), and run a tidy-up review at the end of each prototype.
