# Test keys and commands (cheat sheet)

Everything you can press or type to test Ready Player-2. All of these are TEMPORARY test controls; real portals and menus
replace them later. Keep this file open while testing.

## Starting

| Shortcut on the Desktop | What it starts |
| --- | --- |
| Ready Player-2 | The launcher, which runs the hub (the bridge between the games; needed for trips, O key, `/bridge`). Play opens the character screen; PLAY AS starts that game straight into the picked save or world. Each game's card has a Start button that opens a world straight away (for trips). Replaces "RP2 1 - Hub" |
| RP2 2 - Minecraft test | The Minecraft test copy with the mod (`adapters\minecraft\run\`) |
| RP2 3 - Skyrim test | The Skyrim test copy with the plugin. Opens Steam first and waits until you are signed in |

## Skyrim keys (in the game, not in a menu)

| Key | What it does | Step |
| --- | --- | --- |
| Y | Show Steve in place of your character (Minecraft must be running, in a world). Y again: back. Since launcher L2c a trip with Steve picked does this by itself | 5b |
| F5 | While Steve is shown: first or third person (Steve's keys follow Minecraft's) | 5e-1 |
| J | With Minecraft open in a world: go onto Minecraft's real terrain around Minecraft's player (visible stone boxes in an empty space; his jump reaches Minecraft's 1.25 blocks there; since 5d-7b Minecraft's player follows him; since 5d-7b2 he can be played from Minecraft's window with Skyrim's movement keys and the mouse; since 5d-7c the ground keeps up as he walks, and blocks broken or placed in Minecraft change in Skyrim too; since 5d-8b Minecraft's water is Skyrim water there (one big invisible swim piece, plugin 0.58), so he swims). J again: back where you were. Shift+J: hide or show the boxes (they stay solid). Do not save or load while there | 5d-7a |
| K / L | Place a Minecraft stone block where you look / remove the block you look at | 1 |
| H | Send your character to the safe holding cell and back | 2 |
| O | A trip to Minecraft (needs the hub). Since launcher L2c, with the Dragonborn picked it takes him onto Minecraft's terrain (what J does) | 4a |
| N | TEMPORARY stand-in experiment: places test person A (our stand-in, AI off), then B (our stand-in, AI on; E talks), then C (a vanilla person, AI off), each staggering 1 s later. Shift+N disables the last one placed (one per press) | 6d-1 |
| U | The 5a pose test (189 seconds of automatic actions). U again: stop | 5a |

Skyrim's own keys that tests use (when Steve is not shown; Skyrim's defaults): C toggles auto-move (he keeps running),
Alt held = sprint, Ctrl = sneak, R = draw or sheathe a weapon, F = first or third person, Space = jump.
While Steve is shown his keys are Minecraft's: Ctrl = sprint, Shift = sneak, F5 = view.

## Minecraft chat commands (press T, type, press Enter)

| Command | What it does | Step |
| --- | --- | --- |
| `/dragonborn` | Your body becomes the Dragonborn (moves with Skyrim's Dragonborn while Skyrim runs). Again: back to Steve. Since launcher L2c, with the Dragonborn picked in the launcher this happens by itself | 5d-2, 5d-3 |
| `/dragonborn steve` | The Dragonborn's drawer shows Steve as sampled by the importer. Again: off | 5d-4 |
| `/bridge` | Is the hub connected, and which games | 3 |
| `/bridge say <text>` | Show a message in the other games | 3 |
| `/bridge travel away` or `back` | Send the Skyrim character to the safe home, or back | 3 |
| `/bridge portal skyrim` | A trip to Skyrim (with Steve picked he is shown there by himself; with the Dragonborn picked he comes home). In the launcher's HUB box: `portal minecraft skyrim` | 4a |

Minecraft's own keys that tests use: F5 = first or third person. Minecraft does not pause behind Skyrim's window while Skyrim is connected (the mod handles it; no F3+P needed).

## Logs (what to send back)

- Skyrim: `Documents\My Games\Skyrim Special Edition\SKSE\ReadyPlayer2.log`
- Minecraft: `C:\ReadyPlayer2\adapters\minecraft\run\logs\latest.log`
- Or just tell Claude Code "I tested it": it can read both files itself.
