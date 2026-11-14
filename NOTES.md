# Ready Player-2: working notes

Copy the decision log entries below back into the master design document (section 16).

## Decision log

| Date | Decision | Notes |
| --- | --- | --- |
| 2026-11-13 | Prototype 1 targets Minecraft Java 26.3 with Fabric Loader 0.20.1 and Fabric API 0.166.2+26.3 | Latest stable release with Fabric support on this date. 26.x uses Mojang's own code names (no Yarn mappings) and needs Java 25. |
| 2026-11-13 | Developer JDK: portable Eclipse Temurin 25.0.5 in `Tools/` (not committed) | Avoids a system-wide install; the Minecraft launcher's bundled Java cannot compile code. |
| 2026-11-13 | First shout is named "Force Shout", not Skyrim's own shout name or dragon words | Keeps Bethesda's content out of the project (section 10). Uses only Minecraft's built-in sounds and particles. |
| 2026-11-13 | Ability files are JSON using the effect vocabulary (`damage`, `knockback` so far); the Minecraft adapter chooses sounds and particles | First concrete use of section 4.3. Format lives in the Minecraft adapter until `protocol/` exists. |
| 2026-11-13 | Shout input: key Z (rebindable) plus a `/rp2 shout` command; the server decides hits | Server-side resolution means every player sees the same result in multiplayer. |
| 2026-11-13 | Prototype testing uses Fabric's development client (`run-test-client.cmd`), not the owner's normal launcher profile | Nothing is installed into `.minecraft`; uses an offline test username. A real launcher profile comes with the multiplayer test. |

## Prototype 1 status

- [x] Mod builds
- [ ] Test client launches with the mod loaded
- [ ] Shout knocks back and damages mobs in a cone
- [ ] Cooldown message appears when shouting again too soon
- [ ] Second player on a LAN world sees the shout (multiplayer check)

## UNVERIFIED (prototype 1)

- The key-binding category shows as "Ready Player-2" in Options > Controls (translation key format assumed).
- Setting `needsSync` after `push()` sends the knockback to other players' screens (assumed to be the 26.x name for the old `hurtMarked`).
- The tuning numbers (range 10, 70 degree cone, 2 damage, strength 2.5) feel right; expect to adjust after playtesting.
