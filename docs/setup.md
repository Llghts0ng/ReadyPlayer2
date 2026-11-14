# Developer setup (Windows)

## What you need

1. **Git** (the installer is in `Tools/`).
2. **Java Development Kit 25.** The project uses a portable copy, unpacked to
   `Tools/jdk-25.0.5+8/`. Download "Eclipse Temurin 25, Windows x64, JDK, .zip" from
   adoptium.net and unzip it there. Nothing is installed system-wide.
3. **Internet access** on the first build: Gradle downloads Minecraft, Fabric, and libraries.

## Prototype 1: run the test client

Double-click `adapters/minecraft/run-test-client.cmd`.

This starts a separate test copy of Minecraft with the mod loaded. It stores its worlds and
settings in `adapters/minecraft/run/` and never touches your normal `.minecraft` folder. It plays
offline under a test username, so it cannot join online servers; that is expected.

## Using the shout

- Press **Z** to shout (change it in Options > Controls > Ready Player-2).
- Or type `/rp2 shout` in chat.
- Everything alive in a 70 degree cone up to 10 blocks in front of you takes 1 heart of damage and
  is thrown back. Cooldown: 5 seconds.
- Tune it in `adapters/minecraft/src/main/resources/readyplayer2/abilities/force_shout.json`,
  then restart the test client.

## Building the mod file

From `adapters/minecraft/`, with `JAVA_HOME` pointing at the JDK: `gradlew build`.
The mod file appears in `adapters/minecraft/build/libs/`.
