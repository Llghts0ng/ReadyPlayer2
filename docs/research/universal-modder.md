# Evaluation: Universal Moder

*November 13, 2026. Based on reading the repository's own files (README, LICENSE, the
mod-any-game, mashup-mods, game-automation and fal-assets skills, the Bethesda and Minecraft engine
playbooks, the safety reference, and the GTA V + Minecraft field note). Not read: its CLI source
code, its reverse-engineering, recon, showcase-video and publish skills, and its Skyrim field notes.
Claims about those are UNVERIFIED.*

## What it is

An MIT-licensed toolkit (github.com/rehan-remade/universal-modder, about 9.7k stars) of skills,
a command-line tool (`um`), agents and about 265 game field notes that let a coding agent mod PC
games the player owns. It installs into Claude Code as a plugin:
`/plugin marketplace add rehan-remade/universal-modder`, then
`/plugin install universal-modder@universal-modder`. A session-start hook puts the `um` tool on the
PATH. Prerequisites: Git, Python 3.10+, FFmpeg (all present on the owner's PC); `uv` recommended
(not installed); Blender only for 3D-to-sprite renders.

**Relation to Ready Player-2.** Same ground rules (owned games only, nothing redistributed, a local
bridge between running games, an agent doing most of the coding). Different goal: it makes one-off
mashups of one game inside another; we are building a network with a common language, persistent
avatars, inventories that travel, multiplayer, and each world's rules respected. It is a tool for
us, not a replacement.

## 1. Should we install it, and what would we use?

**Recommendation: yes, install it as a Claude Code plugin, with the owner's go-ahead, and use these parts.**

| Part | Use for us | Notes |
| --- | --- | --- |
| **In-game testing (`um win`)** | The biggest win. `um win shot` screenshots the game window (works for GPU games), `um win record` records video with audio, and `um win drive` sends keys and mouse input only to the game window. Claude could run parts of each step's test itself (for example hold Z and screenshot the result), so the owner tests less. | `um win drive` refuses to send input while another app is in front, and the skill says to ask before long automated sessions. It takes over the mouse and keyboard while it runs. Which Windows APIs it uses and whether it needs admin rights: UNVERIFIED. |
| **Bethesda playbook** | Phase 2 setup: SKSE64 plugins built with CommonLibSSE-NG, Address Library for version-independent addresses, logs and plugin locations, "pin the game version". | It does not mention Skyrim 1.7.x, so our version check (Phase 2, step 1) is still needed. |
| **Minecraft playbook** | Matches what we already do (Fabric, Mixin, Loom, version triple). | Its notes use older Fabric versions for 26.3 (Loader 0.19.5, API 0.161.0); ours are newer. No conflict. |
| **Showcase video** | The Phase 1 milestone video. | Skill not read; UNVERIFIED. |
| **Field notes** | Other modders' lessons for Skyrim and Minecraft. | Its Skyrim notes were not read. |

**Not now:** the `fal` art generation (paid per use, sends prompts and input files to fal's
servers); the field-note sharing and PR commands (they publish to its repository).

## 2. Is its compositing approach worth testing?

**Yes, as a rendering option for prototype 5, and possibly for shout visuals.** Its GTA V +
Minecraft example (status "working") runs both games unmodified side by side:

- A local WebSocket carries the camera, ground and inputs one way and game events the other.
- Minecraft's picture **with its depth** goes to GTA through shared memory. A ReShade add-on shader
  depth-tests it against GTA's own depth buffer, so blocks sit correctly in front of and behind
  GTA's scenery.
- **Lighting:** "Minecraft is relit from a blurred copy of GTA's light".
- **Lag:** Minecraft renders slightly behind GTA's camera, and the compositor re-projects the image
  to hide it.

**For us:** Skyrim would render only the Dragonborn (and his shout effects) from Minecraft's camera.
His image and depth would be composited into Minecraft's frame, which our Fabric mod can do inside
Minecraft's own renderer without ReShade on that side. This is the only route that shows the actual
Dragonborn with his real animations. It could also show the real Unrelenting Force visual effect,
which would replace much of the planned NIF effect player (Phase 1, step 6).

**Costs and risks to measure:**
- Skyrim must keep rendering. Background mode becomes "render the avatar only" instead of
  "render nothing".
- In multiplayer, every viewer who owns Skyrim needs their own Skyrim rendering every Skyrim avatar
  near them, from their camera. That is heavy for a player who only came to play Minecraft. Viewers
  who do not own Skyrim cannot render or sample it, so they see a fallback.
- Getting Skyrim's avatar-only image and depth out of the game needs an SKSE renderer hook or a
  ReShade add-on on the Skyrim side (UNVERIFIED).
- Lighting mismatch, depth sorting, animation sync, and lag, as in the field note.

## 3. Conflicts with our rules

| Its approach | Our rule | How to handle it |
| --- | --- | --- |
| Generated art through fal (paid, external) | Sample first (principle 14); non-commercial; never upload game files | Generation only as a last resort for things no supported game has, and only with the owner's approval per use. Never send sampled game files or screenshots of game assets to fal as inputs. |
| Reverse-engineering and decompiling tools | Never commit game files or anything copied from the games | Same as its own rule ("never ships game files or decompiled code"). Analysis of the owner's copy is fine; nothing decompiled goes into the repository. |
| Sharing field notes and opening PRs on its repository | Owner decides what is published | Only with the owner's explicit approval, case by case. |
| Driving the owner's mouse and keyboard | Outward-facing or hard-to-undo actions need confirmation | Ask at the start of each test session. Check that the owner is idle first, as its skill says. |
| Plugin hooks run code at every session start | Read what runs before running it | Read the plugin's hook and `um` source before or right after installing. |
| Its own CLAUDE.md and skills give instructions | This project's CLAUDE.md and master design are the source of truth | Where they disagree, ours wins. |

No conflict on licensing: MIT code can be used in a GPLv3 project if its license notice is kept
(record anything reused in `third_party/`).

## Sources

- https://github.com/rehan-remade/universal-modder (README, LICENSE)
- skills/mod-any-game/SKILL.md, skills/mod-any-game/references/engines/bethesda.md,
  .../engines/minecraft.md, .../references/safety.md
- skills/mashup-mods/SKILL.md, skills/game-automation/SKILL.md, skills/fal-assets/SKILL.md
- knowledge/games/gta-v/minecraft-passthrough.md
