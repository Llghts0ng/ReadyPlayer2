# Tools in the player package, and the tool that builds it (launcher L6a, November 26, 2026)

`scripts\build-package.ps1` downloads these from their official releases into `Tools\package-downloads\` (not committed),
checks each against the SHA-256 written in the script, and puts them into the package (`hub/installer/CREDITS.txt` lists
everything shipped, with credits). Prism Launcher: `prism-launcher.md`; Address Library: `address-library.md`; our Skyrim
Together build: `skyrim-together.md`.

| What | Version and file | Licence | Why |
| --- | --- | --- | --- |
| DepotDownloader (SteamRE) | 3.4.0, `DepotDownloader-windows-x64.zip` (self-contained, 33 MB; SHA-256 41c9e9f0...) | GPL-2.0 (its `LICENSE` is in the zip, shipped as `licenses\DepotDownloader-LICENSE.txt`) | L6b: gets Bethesda's Skyrim 1.6.1170 files with the player's own Steam account |
| FFmpeg, LGPL build by BtbN | 9.0 shared, `ffmpeg-n9.0.2-982-g836df4e858-win64-lgpl-shared-9.0.zip` (release `autobuild-2026-11-26-12-56`; SHA-256 f7ba27e7...); only `ffmpeg.exe` and its DLLs are shipped | LGPL (its `LICENSE.txt`); source at ffmpeg.org | the importer converts Skyrim's sounds to Ogg Vorbis (needs `libvorbis`; the script checks it is in the build) |
| Inno Setup (build tool only, not shipped) | 6.7.3, `winget install JRSoftware.InnoSetup --scope user` (no administrator rights) | Inno Setup License (free, also for commercial use) | builds `ReadyPlayer2-Setup-<version>.exe` from `hub/installer/ReadyPlayer2.iss` (DECIDED, owner, November 26) |

- BtbN deletes its dated releases after a while. The downloaded zip is kept in `Tools\package-downloads\`; when it is
  gone and the address no longer works, pick a newer `win64-lgpl-shared` build and write its name and SHA-256 into the
  script.
- The system FFmpeg on this PC (`C:\ffmpeg`, gyan.dev "full" build) is GPL with many extra libraries: fine for
  development, but not what the package ships.

## Downloaded by the launcher on the player's PC (not shipped; launcher L6b)

- SKSE 2.2.6 from its own site (`https://skse.silverlock.org/beta/skse64_2_02_06.7z`, SHA-256 d7297f1a..., November 26,
  2026), unpacked with SharpCompress (MIT): only `skse64_loader.exe` and `skse64_1_6_1170.dll` go into the copy.
- Bethesda's Skyrim 1.6.1170 files through DepotDownloader, with the player's own Steam account.
- Minecraft 26.3's game file and libraries and Mojang's Java 25 (`java-runtime-epsilon`) from Mojang's servers
  (`piston-meta.mojang.com` version list, `launchermeta.mojang.com` Java list), each checked against Mojang's SHA-1, for
  the importer (`hub/ReadyPlayer2.Hub/MojangFiles.cs`). The same files every Minecraft launcher downloads.
