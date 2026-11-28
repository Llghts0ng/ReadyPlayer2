# Iris, Sodium and Complementary Reimagined (Iris and Sodium downloaded into the Prism instance; Complementary downloaded only when the player switches shaders on; none shipped)

Added November 20, 2026, at the owner's request ("lets try shaders right now"), to see whether shaders work with our mod and
make the lighting more realistic.

| What | Version | Licence | How it is used |
| --- | --- | --- | --- |
| Iris Shaders (shader loader) | 1.11.7+26.3-fabric | LGPL-3.0-only | `localRuntime` in `adapters/minecraft/build.gradle` (Modrinth Maven): loaded by the test client, never bundled into or required by our mod |
| Sodium (renderer Iris needs) | mc26.3-0.9.2-fabric (stable; 0.9.3 is beta) | Polyform Shield 1.0.0 | same |
| Complementary Reimagined (shader pack) | r5.10 | custom (personal use; see its License.txt) | downloaded into `adapters/minecraft/run/shaderpacks/` (ignored by Git); switched on in `run/config/iris.properties` |

Sources: https://modrinth.com/mod/iris, https://modrinth.com/mod/sodium, https://modrinth.com/shader/complementary-reimagined
(licences read from Modrinth's project data, November 20, 2026).

Iris's default keys in Minecraft: K turns shaders on and off, O opens the shader pack screen, R reloads the pack. While the
Dragonborn visits, keys go to Skyrim, so use them outside a visit.

Known harmless warning at start: "Failed to resolve uniform inIceCaves ... Unknown variable: BIOME_ICE_CAVES" (the pack names
a biome Minecraft 26.3 does not have).

## Players (launcher 0.7.3, November 28, 2026)

Shaders are off by default; the launcher's Settings switch MINECRAFT SHADERS turns them on, and then they are on at
every Minecraft start (DECIDED, owner, November 28, 2026). Complementary Reimagined's licence allows personal use only,
so it is never in the installer: when shaders are on and the pack is missing, the launcher downloads r5.10 from Modrinth
(`https://cdn.modrinth.com/data/HVnmMxH1/versions/RKfUB9VC/ComplementaryReimagined_r5.10.zip`, SHA-1 ce5f3039...) into
the Prism instance's `shaderpacks\` and writes `enableShaders` and `shaderPack` in its `config\iris.properties`
(`hub/ReadyPlayer2.Hub/Prism.cs`, `SetShaders`). Off writes `enableShaders=false` and keeps the pack.
