# Research: tools for sampling Skyrim into Minecraft

*November 13, 2026. Answers task 2 in PROGRESS.md. Facts not confirmed by an official source or a
local test are marked UNVERIFIED.*

## What is actually in the owner's Skyrim install (checked locally, read-only)

- **Sounds:** `Skyrim - Sounds.bsa` holds 5,929 `.wav` and 269 `.xwm` files. The shout's own sounds
  are `.wav` files under `sound\fx\voc\shout\` (for example the "unrelentingforce\thunder" set and
  `impact\push`). Spoken shout voice lines are `.fuz` files (lip-sync data plus xWMA audio) in
  `Skyrim - Voices_en0.bsa`, chosen per voice type through dialogue records.
- **Data:** `Skyrim.esm` holds a full chain for the shout, confirmed by reading the records:
  shout record (SHOU) → three words (WOOP), each with its own spell (SPEL) and recovery time →
  magic effects (MGEF) with magnitudes and an effect archetype → sound descriptors (SNDR) → the
  `.wav` files above. Each word has two effects: a push and a damage effect, with values rising per word.
- **Visuals:** effect meshes such as `meshes\magic\voicepushprojectilered01.nif` and the
  `meshes\mps\mpspush*.nif` particle meshes, in `Skyrim - Meshes0/1.bsa`. Textures are `.dds` in
  `Skyrim - Textures0-8.bsa`.
- `Update.esm`, the DLC masters, Anniversary Edition content and other plugins can override
  `Skyrim.esm` records. A correct importer must resolve the load order and use the winning record,
  not read `Skyrim.esm` alone.

## 1. Extracting files from Skyrim's archives (.bsa)

| Tool | Language | License | Maintenance | Notes |
| --- | --- | --- | --- | --- |
| Mutagen archive reader (part of Mutagen) | C# | GPL-3.0 (UNVERIFIED for this part) | Active | Same library as the data reader below; that it reads SSE archives is UNVERIFIED. |
| `ba2` crate (bsa-rs) | Rust | 0BSD (confirmed in Cargo.toml) | Version 2.0.0; current activity UNVERIFIED | Reads and writes every Creation Engine archive type, Morrowind to Starfield. |
| BSArch | Delphi, command line | UNVERIFIED (described as freeware; its code is merged into xEdit) | Ships with xEdit | Proven tool, but awkward to call from our code. |
| Our own reader | any | ours (GPLv3) | — | The format is simple: a 40-line read-only directory lister worked on the owner's files. Compressed files need LZ4 frame decoding. |

## 2. Converting Skyrim audio to Ogg

| Tool | License | Maintenance | Notes |
| --- | --- | --- | --- |
| **FFmpeg** | LGPL-2.1+; some builds GPL | Very active | Already installed on the owner's PC (`C:\ffmpeg`, August 2026 build). Confirmed locally: it decodes xWMA (`wmav2`) and encodes Ogg Vorbis (`libvorbis`). Handles the `.wav` files directly; `.fuz` needs its small header split off first to get the xWMA part. |
| vgmstream | permissive (UNVERIFIED) | Active (UNVERIFIED) | Decoder only; would still need an encoder for Ogg. |

Minecraft plays Ogg Vorbis, and only mono sounds are positioned in 3D (UNVERIFIED for 26.3), so
the converter should down-mix to mono.

## 3. Reading effect and shout settings from Skyrim's data files

| Tool | Language | License | Maintenance | Notes |
| --- | --- | --- | --- | --- |
| **Mutagen** | C# (.NET) | GPL-3.0 (stated for older releases; current release UNVERIFIED) | Active: prerelease builds through May 2026; recent versions target .NET 10 | Typed access to every record type, load-order and override resolution, localized strings. GPL-3.0 matches ours. |
| Spriggit | C# | GPL-3.0 | Active | Built on Mutagen; dumps a plugin to YAML or JSON. Useful for inspecting records, not for the importer itself. |
| xEdit (SSEEdit) | Delphi | UNVERIFIED | Active | The standard human tool; a GUI with scripting, not a library. |
| Our own reader | any | ours | — | Worked for a read-only peek, but would have to re-implement load order, overrides and localized strings. Not recommended beyond prototypes. |

## 4. Converting Skyrim models into something a Fabric mod can render

Minecraft has no loader for real triangle meshes or for NIF files, so whatever we use, the mod
needs its own generic mesh renderer.

| Tool | Language | License | Maintenance | Notes |
| --- | --- | --- | --- | --- |
| nifly | C++ | UNVERIFIED (believed GPL-3.0) | Active; used by BodySlide and Outfit Studio | Reads and writes SSE NIF files. |
| NiflySharp | C# | UNVERIFIED | Active (UNVERIFIED) | C# rewrite of nifly, fits a .NET importer. |
| PyNifly | Python (Blender add-on) | UNVERIFIED | Active; needs Blender 4.4+ | Good for manual conversion and checking; too heavy to run inside the importer. |
| NifSkope | C++ (GUI) | BSD (per SourceForge) | Maintained across several forks | Viewer; its OBJ export is reported as unreliable. |
| DirectXTex texconv (textures) | C++ | MIT (confirmed) | Active, by Microsoft | Converts `.dds` (including BC7) to PNG; Windows only. |

Skinned (character) meshes also need Skyrim's skeleton and animations, which sampling skips (4.10).
Static effect meshes are much easier.

## Recommendation: first version of a generic effect player for Unrelenting Force

**Build the importer as a small .NET command-line program in `importer/`, using Mutagen.** The
chain from a shout to its sounds runs through four record types plus load-order overrides, and
Mutagen already handles all of that, under a license that matches ours. The hub (planned in
Tauri) can run this program later. FFmpeg does the audio; NiflySharp and texconv come later for
visuals.

Version 1 covers sounds and data, following the sampling priority (4.10). Visuals stay
placeholders until version 2.

1. **Importer, generic for every shout.** It resolves the load order in the owner's install, walks
   each SHOU → words → SPEL → MGEF → SNDR, extracts the referenced sound files, converts them to mono
   Ogg with FFmpeg, and writes into `cache/`:
   - a Minecraft resource pack folder (`sounds.json` plus the `.ogg` files);
   - one sampled-ability JSON per shout: name, words, recovery time per word, and each word's effects
     (archetype and magnitude) with their sound events.
2. **Generic translation, not hand-tuning.** A table in `content/` maps Skyrim effect archetypes to
   our effect vocabulary (push to `knockback`, damage to `damage`) and sets the host-world scaling
   from Skyrim units to Minecraft units (4.2). This replaces the hand-entered numbers in
   `force_shout.json`.
3. **Mod side.** The mod loads the cache's resource pack at runtime and plays the sampled sound
   events. Holding Z charges through one, two or three words like Skyrim, and the cooldown follows each
   word's recovery time. This is behavior, so it is our own code. How to register a resource pack
   from a folder at runtime in 26.3 is UNVERIFIED. Libraries such as YARRP do it on older versions.
4. **Version 1.1:** the spoken shout voice lines (`.fuz` in the voices archive, picked through dialogue
   records for the player's voice type).
5. **Version 2: generic NIF effect player.** It reads NIF particle systems (emitter rate, lifetime,
   speed, size, color) and their textures, and plays them with Minecraft's particle engine. This is
   the hardest piece and needs its own research spike. Effect shaders such as refraction will only be
   approximated.

**Multiplayer consequences:** the server uses the host's cache for the shout's data. Each client plays
sounds from its own cache. A player who does not own Skyrim hears the placeholder.

**Owner action needed before building:** install the .NET SDK. The PC has only .NET 5.0, and current
Mutagen needs .NET 8 or newer (UNVERIFIED which minimum).

## Sources

- Mutagen: https://github.com/Mutagen-Modding/Mutagen, https://libraries.io/nuget/Mutagen.Bethesda/0.26.4
- Spriggit: https://github.com/Mutagen-Modding/Spriggit, https://libraries.io/nuget/Spriggit.Engine
- ba2 crate: https://docs.rs/crate/ba2/2.0.0
- BSArch: https://www.nexusmods.com/newvegas/mods/64745, https://github.com/TES5Edit/TES5Edit/
- nifly and NiflySharp: https://github.com/ousnius/nifly, https://www.nuget.org/packages/nifly
- PyNifly: https://github.com/BadDogSkyrim/PyNifly/
- NifSkope: https://sourceforge.net/projects/niftools/, https://github.com/niftools/nifskope/releases
- texconv: https://github.com/microsoft/DirectXTex/wiki/texconv
- Runtime resource packs: https://github.com/RubixDev/YARRP
