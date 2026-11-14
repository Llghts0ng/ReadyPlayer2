# Developer setup (Windows)

## What you need

1. **Git** (the installer is in `Tools/`).
2. **Java Development Kit 25.** The project uses a portable copy, unpacked to
   `Tools/jdk-25.0.5+8/`. Download "Eclipse Temurin 25, Windows x64, JDK, .zip" from
   adoptium.net and unzip it there. Nothing is installed system-wide.
3. **.NET 10 SDK** for the importer: `winget install Microsoft.DotNet.SDK.10`.
4. **FFmpeg** on your PATH (the importer converts game audio with it), for example the
   gyan.dev Windows build.
5. **Your own copies** of Skyrim Special Edition and Minecraft Java Edition.
6. **Internet access** on the first build: Gradle and NuGet download Minecraft, Fabric, Mutagen,
   and libraries.

## Step 1: sample your Skyrim install

1. Copy `importer/game-paths.example.json` to `importer/game-paths.local.json` and fill in your
   Skyrim folder.
2. Double-click `importer/run-importer.cmd`.

It reads your game files and your newest save's header (never changes them) and writes shout data,
sounds, the spoken shout voices, and your character's voice type into `cache/`, which is never
uploaded. You must own Skyrim: without this step the shout is unavailable (there is no
placeholder). To use a different character than your newest save, run the importer with
`--save <path to the .ess file>`.

## Step 2: run the test client

Double-click `adapters/minecraft/run-test-client.cmd`.

This starts a separate test copy of Minecraft with the mod loaded. It stores its worlds and
settings in `adapters/minecraft/run/` and never touches your normal `.minecraft` folder. It plays
offline under a test username, so it cannot join online servers; that is expected.

## Using the shout

- **Hold Z** to shout (change it in Options > Controls > Ready Player-2). Like Skyrim, holding
  longer reaches more words; the shout fires when you let go, or by itself at the last word.
- Words, timing, cooldowns, range, cone, push, damage, sounds, and your character's spoken voice all
  come from your Skyrim data, scaled by `content/translation/skyrim.json`. Shouts need line of sight.
- A tap says "FUS!"; holding says "FUS..." and then "RO!" or "RO DAH!" when you let go.
- Test commands: `/rp2 shout 1` (or 2 or 3) shouts that many words as if you held the key;
  `/rp2 cooldown` clears your cooldown.
- The visuals (gusts and clouds) are still placeholders, until prototype 5 decides how Skyrim's own
  effects are shown.

## Building the mod file

From `adapters/minecraft/`, with `JAVA_HOME` pointing at the JDK: `gradlew build`.
The mod file appears in `adapters/minecraft/build/libs/`.
