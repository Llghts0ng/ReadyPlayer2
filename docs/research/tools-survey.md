# Tools and projects survey

*Researched November 13, 2026 by the owner's assistant. Verified and corrected by Claude Code the
same day; corrections are marked **Checked**. Licenses and maintenance status were checked on each
project's own page where possible; anything not confirmed is marked UNVERIFIED. MIT and GPL-3.0
code can both be used in our GPL-3.0 project.*

Verdicts: **USE** = adopt or depend on it. **STUDY** = learn from its design; don't depend on it.
**WATCH** = promising but not ready, or not needed yet.

## 1. Cross-game bridges (the closest precedents)

### Universal Moder (STUDY + USE as an agent toolkit)

github.com/rehan-remade/universal-modder · MIT · **Checked:** about 9.7k stars (not 8.9k).
Skills and a CLI that help coding agents mod games the user owns. Its GTA V + Minecraft example runs
real Minecraft inside GTA V over a local WebSocket, with Minecraft's color and depth composited into
GTA's frame. Full evaluation: [universal-modder.md](universal-modder.md). **Checked:** the field note
does explain how frames cross processes (named shared memory, then a ReShade add-on shader), so its
example source is the reference for compositing.

### Archipelago (STUDY)

archipelago.gg · **Checked:** MIT (repository LICENSE) · Python. A multi-game randomizer: players
in different games share one session, and an item found in one game is delivered to a player in
another through a server. Its protocol is a close precedent for our common language and item
ledger. Study and proposal: [archipelago-protocol.md](archipelago-protocol.md). Whether Archipelago
itself supports Minecraft or Skyrim is UNVERIFIED and does not matter for us.

## 2. Minecraft side

### Native server transfers and cookies (USE)

Added in Minecraft Java 1.20.5 (snapshot 24w03a). A server can send a client to another server with
a transfer packet; the receiving server must set `accepts-transfers=true`. Cookies of up to 5 KiB
each carry data between servers during a transfer. **Checked:** present in Minecraft 26.3, our
version (`ClientboundTransferPacket`, `ClientboundStoreCookiePacket`,
`ServerboundCookieResponsePacket`, and the server's `acceptsTransfers` setting).

For us: portals between Minecraft worlds need no proxy, and a cookie can carry an avatar ID or
session token. Velocity (PaperMC's proxy) also accepts transferred players, if we ever need a proxy.

### CustomMCglTF (WATCH; was USE)

modrinth.com/mod/customgltf · **Checked:** MIT · Fabric · client-side only. Loads, animates and
renders glTF models in Minecraft, including skeletal animation. Based on MCglTF by TimLee9024.

**Checked:** maintained only for Minecraft 1.20.1 (Java 17, Fabric Loader 0.14.21); the project page
says older 1.20.4 builds are no longer maintained. Using it on our version (26.3) means porting it
across several years of Minecraft rendering changes. Changed to WATCH until avatar route (b) is
chosen (master design 4.4); route (a), compositing, may make it unnecessary.

### Existing shout mods (WATCH)

Minecraft Shouts (GPL-3.0, Fabric, 1.20.1, unmaintained about two years) and Dragon Shouts /
Skyrimcraft (MIT, Fabric and NeoForge, 1.21.1, pre-release). Licenses and status not re-checked:
UNVERIFIED. Probably unnecessary now that our adapter samples Skyrim's own shout data; still useful
as reference code (Phase 1, step 3).

## 3. Skyrim side

### Address Library for SKSE Plugins (USE)

nexusmods.com/skyrimspecialedition/mods/32444. Maps stable IDs to each Skyrim version's memory
addresses, so a plugin built on it keeps working across game updates.

**Checked:** the All-in-One package (version 13, uploaded August 27, 2026) covers all game versions
up to **1.7.104.0**, the owner's version. Plugins still have to be built for the new library format;
older plugins may need rebuilding. Its distribution license is Nexus Mods permissions, not an open
source license (UNVERIFIED): each player installs it from Nexus, and we never bundle it.

### CommonLibSSE-NG, or the CommonLibSSE-GG fork (USE; fork choice open)

The standard C++ foundation for SKSE plugins. **Checked:** MIT. Mainline CommonLibSSE-NG supports
SE, AE (1.6.x) and VR, but no 1.7.x support was found, and its last push may be from 2024
(UNVERIFIED). **CommonLibSSE-GG**, an MIT fork, adds native 1.7.99 support and is used by Enderal SE.
Support for 1.7.104 is UNVERIFIED. Phase 2, step 1 decides which one.

### Mod Organizer 2 and USVFS (STUDY)

**Checked:** MO2 is GPL-3.0 (several listings agree). USVFS, its virtual file system, is a separate
library meant to be usable by other applications; its license is UNVERIFIED. MO2 installs mods
without changing the real game folder, which matches our rules. Compatibility with Skyrim Together
Reborn and SkyMP is UNVERIFIED.

### Wabbajack (STUDY)

github.com/wabbajack-tools/wabbajack · GPL-3.0 (not re-checked: UNVERIFIED). Rebuilds a whole Skyrim
mod setup from a manifest without redistributing assets. The model for the hub's one-click setup:
install a pinned, tested set of frameworks (SKSE, Address Library, multiplayer layer, our adapter)
from a manifest.

## 4. Sampling Skyrim data and assets

### Mutagen (USE: in use)

**Checked:** GPL-3.0-only (NuGet), version 0.54.4 in use since November 13, 2026. It reads shouts,
words, spells, magic effects, conditions, projectiles, sound descriptors, globals and game settings
from the owner's install (master design 8.2). Effect shaders are not yet tested.

### PyNifly (USE, for avatar route b)

github.com/BadDogSkyrim/PyNifly · Blender add-on, Windows only, Blender 4.4+. Imports and exports
Skyrim meshes (skinned and unskinned), skeletons, and HKX animations. License stated as GPL-3.0 by the
survey; not confirmed: UNVERIFIED. The best candidate for converting the Dragonborn's meshes,
skeleton and animations to glTF through Blender, run without a window from the importer.

### blender-hkx (WATCH)

MIT, but needs the proprietary Havok SDK, which cannot be redistributed, and reads only 32-bit
(original Skyrim) animation files. PyNifly is the better route.

### SkyMeshGLTF (WATCH)

Converts Skyrim meshes to glTF in batch, but is early-stage and does not handle rigged models or
animation.

## 5. Avatar compositing (avatar route a: the real Dragonborn rendered by Skyrim)

Skyrim SE draws with DirectX 11; Minecraft draws with OpenGL. Frames can be shared between them
with DirectX 11 shared texture handles opened in OpenGL through `WGL_NV_DX_interop2` or
`GL_EXT_memory_object`. Driver support across NVIDIA, AMD and Intel is UNVERIFIED. Universal Moder's
example uses named shared memory instead, which is simpler and slower.

ReShade's add-on API gives access to a DirectX 11 game's depth buffer, and the Universal Moder GTA V
example builds on it. It could export the avatar's color and depth from Skyrim. Study that
example's source before building prototype 5's compositing test.

## 6. Avatar standards (WATCH)

VRM, an open avatar format built on glTF, is being standardized with the Khronos Group. A reasonable
format for fallback avatars (for viewers who do not own an avatar's home game).

## 7. The Minecraft version decision

**Checked: the test client uses Minecraft Java 26.3** (Fabric Loader 0.20.1, Fabric API
0.166.2+26.3, Java 25), the newest stable release. 26.x is the version line after 1.21.11, so it is
newer than every version the original survey considered.

- Transfers and cookies (1.20.5+): **available** in 26.3.
- CustomMCglTF (1.20.1): needs porting to 26.3 if we use it.
- Dragon Shouts (1.21.1) and Minecraft Shouts (1.20.1): only reference code, so their version does
  not matter.

**Recommendation: stay on 26.3.** Going back to 1.21.x would gain nothing (transfers exist in both)
and would mean rebuilding the mod on older code names. Going back to 1.20.1 would lose native
transfers. The only tool that pulls toward an older version is CustomMCglTF, which we may not need
(route a) and may port or replace (route b).

## Sources

- Universal Moder: https://github.com/rehan-remade/universal-modder
- Archipelago: https://archipelago.gg/faq/en/ ; protocol:
  https://github.com/ArchipelagoMW/Archipelago/blob/main/docs/network%20protocol.md ; license:
  https://github.com/ArchipelagoMW/Archipelago/blob/main/LICENSE
- Minecraft 24w03a (transfers, cookies): https://minecraft.net/en-us/article/minecraft-snapshot-24w03a
- Velocity transfer setting: https://github.com/PaperMC/Velocity/issues/1469
- CustomMCglTF: https://modrinth.com/mod/customgltf
- Minecraft Shouts: https://modrinth.com/mod/dXeQej8n ; Dragon Shouts: https://modrinth.com/mod/nhGREeOu
- Address Library: https://www.nexusmods.com/skyrimspecialedition/mods/32444?tab=files
- Skyrim 1.7.104 setup reports: https://rpgmodding.blogspot.com/2026/09/skyrim-171040-skse-231-address-library.html
- CommonLibSSE-NG: https://github.com/CharmedBaryon/CommonLibSSE-NG ; CommonLibSSE-GG note:
  https://git.eddoursul.win/enderal/enderalse/commit/3717bc50b95fb3255b87fa381d68cc68fda1e6cd
- Mod Organizer 2: https://github.com/Modorganizer2/modorganizer/releases
- Wabbajack: https://github.com/wabbajack-tools/wabbajack
- Mutagen: https://github.com/Mutagen-Modding/Mutagen
- PyNifly: https://github.com/BadDogSkyrim/PyNifly/
- blender-hkx: https://github.com/jgernandt/blender-hkx
- SkyMeshGLTF: https://github.com/nlaha/SkyMeshGLTF
- VRM and Khronos: https://www.khronos.org/news/permalink/the-khronos-group-and-vrm-consortium-collaborate-to-advance-international-standardization-of-the-vrm-3d-avatar-file-format
