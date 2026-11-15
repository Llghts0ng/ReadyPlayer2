# Research: other game-mashup projects (November 14, 2026)

*The owner's assistant reviewed three sources; Claude Code checked NucleDoom's and Plasmid's
repositories directly. Items not checked are marked UNVERIFIED.*

## NucleDoom (STUDY; useful)

github.com/Patbox/nucledoom: plays Doom inside Minecraft. **Checked:** a Fabric mod on Minecraft
**26.3** (Loader 0.19.5, Fabric API 0.161.0+26.3), last updated September 29, 2026. Its code and
non-game assets are **LGPL-3.0** (the repository LICENSE says so; the bundled Doom WAD files and
the Mocha Doom engine have their own licenses, which we never use). LGPL-3.0 code can be used in our
GPLv3 project if its notices are kept.

Techniques that apply to us (source files named in its repository):

- **Taking over the player's controls** (`game/DoomGameController.java`): it locks the camera to an
  invisible entity, freezes the player, and reads raw keyboard and mouse input on the server. We need
  the same when a home-game menu (for example the Dragonborn's Skyrim inventory) is open over
  Minecraft: input must go to the background game instead of moving the character (4.11).
- **Routing another game's sound through Minecraft's sound system** (`doomwrapper/.../MinecraftSoundDriver.java`,
  `SoundMap.java`). A reference if sampled sounds ever need finer control.
- **Plasmid** (github.com/NucleoidMC/plasmid, **checked: LGPL-3.0**, updated October 30, 2026), the
  framework it is built on: manages temporary game worlds and moving players into them on a server.
  It overlaps with our instance and portal design on the Minecraft side, and possibly the empty
  "limbo" dimension of background mode. Whether to depend on it is UNVERIFIED; study before building
  our own.

Not useful: it draws Doom on Minecraft map items (low resolution, limited palette), far below the
quality bar (principle 15), so it is not a route for avatars or effects.

## daily.dev article on merging Modern Warfare 2 and Skate 3 (a warning)

The project decompiled both games and rewrote them in another engine. Even with AI it relied on years
of earlier human reverse engineering and weeks of manual tuning. Take-Two had a fan rewrite of
GTA III (re3) taken down in 2021: owning a game does not give the right to distribute code derived from
reverse engineering it. This supports our rules: only games with established mod loaders (11.4), and
nothing decompiled in the repository.

## merging.games (little for us)

A beginner's guide to starting a mashup with Claude Code and a directory of 37 mashups. Its advice
(start with one mechanic, test the unchanged game first, change one thing at a time) is what this
project already does. Skywind (Morrowind inside Skyrim, requires owning both games) is another
precedent for the ownership rule (principle 16), alongside Skyblivion.

## Sources

- https://github.com/Patbox/nucledoom (LICENSE, gradle.properties, source tree)
- https://github.com/NucleoidMC/plasmid
- https://daily.dev/posts/ai-merging-games-in-2026-explained--dr9pgjuym
- https://merging.games/merging-games-with-ai/
