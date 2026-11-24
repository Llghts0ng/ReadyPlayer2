# The Ready Player-2 launcher: plan

November 23, 2026. Owner's request: "lets build the single launcher, we will plan before starting anything"; earlier the
same day: "our own launcher where you select your character and host a server" (master design 4.1, 4.4 item 1e). Nothing
here is built yet; every choice below is PROPOSED until the owner confirms it.

## What it replaces

Today a test session takes three Desktop shortcuts started in order (RP2 1 hub, RP2 2 Minecraft test client, RP2 3 or 3T
Skyrim test copy), a Skyrim Together connect by hand (Right Ctrl, 127.0.0.1), and test keys to pick who you are (J sends
the Dragonborn into Minecraft, Y shows Steve in Skyrim). The launcher turns that into one window: choose your character,
then Play, Host or Join.

## What the player sees (version 1)

1. **Characters.** A list of your characters, each with a kind (Dragonborn or Steve, more kinds as games are added), a
   name, and its home save (a Skyrim save, or a Minecraft world). Create, rename, delete. Pick one: you are that character
   for the whole session (DECIDED, 4.4 item 1e). Open question O24 decides whether you can have several of one kind.
2. **Play** (alone, on this PC): starts the hub, your character's home game in front and the other game in background
   mode, connects them, and loads your character. Trips then use that character; the J and Y test keys are no longer
   needed (they stay for developers).
3. **Host** (play with friends): Play, plus the game servers started for you: Skyrim Together's server (as RP2 3T does now)
   and, later, a Minecraft server with our mod. Shows the address friends need (and whether the router lets them in).
4. **Join:** type a host's address; the launcher connects both games to that host's servers.
5. **Status and help:** which games and tools are found and ready (Skyrim test copy, SKSE, Skyrim Together, Minecraft,
   Fabric and our mod), what is missing and how to fix it, and a button that gathers logs for a bug report.

## How it is built (PROPOSED)

- **One .NET program.** The hub is already .NET (C#), and so is the importer; the launcher window is added on top of the
  same program, so the bridge, trips, game windows and the importer all run inside the launcher. No second language.
- **Window toolkit: Avalonia UI** (MIT licence, .NET, runs on Windows and Linux, actively maintained). Master design 4.1
  suggested Tauri; Tauri would add Rust and a web front end beside the .NET hub, with messages between the two, for no gain
  here. WPF would also work but is Windows-only (a Linux server host later would need the hub without it).
- **Starting Minecraft for real players: Prism Launcher** (GPLv3), not our own login code. Minecraft needs a Microsoft
  sign-in; Prism already does that properly, keeps separate instances (ours: Minecraft 26.3 + Fabric + our mod), and can
  be started from the command line straight into an instance and a server (flag names UNVERIFIED; check before use).
  During development the launcher keeps starting Fabric's test client as RP2 2 does.
- **Starting Skyrim:** as RP2 3 and 3T do now (the test copy through SKSE, or through Skyrim Together's launcher with
  `--exePath`). Skyrim Together has no command-line option to connect to a server (checked in its source): joining
  automatically needs either a small addition to Skyrim Together (a `--connect address` option, offered back to its
  project, which is GPLv3) or our plugin asking its interface to connect. To decide in step L3.
- **Settings and characters** stored as small JSON files in `%LOCALAPPDATA%\ReadyPlayer2\`.

## Steps (each one built, tested by the owner, committed)

- **L1. The window and Play.** Avalonia window around today's hub; the RP2 1 to 3T shortcuts' work done from buttons
  (development setup: test copy, test client); status of each game; one "Ready Player-2" Desktop shortcut.
- **L2. Characters.** The character list and picker; the chosen character decides which game is home (in front) and
  which is in the background, and trips use it without J or Y. Needs O24 answered.
- **L3. Host and Join on one PC, then on a home network.** Skyrim Together's server from the launcher; joining by address
  (Skyrim Together's connect: see above). The two-player test (prototype 3, test 3) fits here when a friend can join.
- **L4. Minecraft for real players.** Prism Launcher instance set up by the launcher; Microsoft sign-in through Prism; a
  Minecraft server with our mod for hosting.
- **L5. Setup and checks ("one click", master design 4.5).** Find the games; make the Skyrim 1.6.1170 test copy
  (downgrade through Steam's depots, today done by hand); install SKSE, Address Library, Skyrim Together, Fabric and our
  mod; warn when a game update breaks something.

## Decisions for the owner

1. The order L1 to L5, starting with L1 (the window and Play).
2. Avalonia (.NET) for the window, instead of Tauri.
3. Prism Launcher for starting Minecraft with real accounts (L4).
4. O24: several characters of the same kind per player (for example two Dragonborns with separate saves), or one per kind?
