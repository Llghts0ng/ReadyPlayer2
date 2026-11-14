# Evaluation: existing Minecraft shout mods (Phase 1, step 3)

*November 13, 2026. From each mod's Modrinth page and source repository. Items not found are marked
UNVERIFIED.*

## Minecraft Shouts (by Anxietie)

- **License:** GPL-3.0-only (Modrinth; the repository LICENSE is the GPLv3 text).
- **Versions:** Minecraft 1.20.1, Fabric. Last updated about two years ago.
- **Shouts:** 14, including Unrelenting Force, unlocked with Ender Dragon souls and word walls.
- **How it works:** a key (H) sends a packet; the server finds faced mobs in a 4-block box with an
  angle and line-of-sight check, then applies vanilla damage and knockback. Cooldowns are stored on
  the server.
- **Look and sound:** vanilla Minecraft particles and sounds only. Its README: "Sadly, I couldn't get
  permission from Bethesda to use the real game audio from Skyrim."
- **Hold-to-charge words:** not found (UNVERIFIED).

## Dragon Shouts / Skyrimcraft (by ryankshah)

- **License:** MIT, with extra conditions on its Modrinth page (credit and a link back).
- **Versions:** Minecraft 1.21 to 1.21.1, Fabric and NeoForge; pre-release, last updated about two
  years ago.
- **Shouts:** 12, from word walls.
- **How it works:** shouts spawn custom projectile entities with their own renderers (for example
  `UnrelentingForceEntity`). Knockback, damage and network handling were not read (UNVERIFIED).
- **Assets:** the repository contains many models and textures named after Skyrim content (Giant,
  dragon, Sabre Cat, Daedric shield, race heads) with no statement of where they came from.

## Verdict: do not reuse either

- Neither does anything our adapter cannot already do. Ours samples every shout's real data and sounds
  from the player's install (master design 8.2), has hold-to-charge words on Skyrim's timing, and
  evaluates Skyrim's own conditions.
- Their visuals are vanilla particles (Minecraft Shouts) or hand-made entity effects (Dragon Shouts).
  Both are the hand-recreation that principle 14 rules out, and neither helps the generic effect
  player or compositing question (moved to after prototype 5).
- Dragon Shouts' Skyrim-named models and textures have unclear origin, so taking anything from that
  repository is a licensing risk. Minecraft Shouts' server-side hit check (angle plus line of sight)
  is a useful reminder: our cone has no line-of-sight check yet (noted as a possible improvement).

## Sources

- https://modrinth.com/mod/dXeQej8n ; https://github.com/Anxietie/Minecraft-Shouts
- https://modrinth.com/mod/nhGREeOu ; https://github.com/ryankshah/skyrimcraft (branch dev-neo-1.20.4) ;
  https://github.com/ryankshah/skyrimcraft/wiki/Dragon-Shouts
