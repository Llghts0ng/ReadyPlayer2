# Prism Launcher (installed on the owner's PC; planned to ship with Ready Player-2)

- What: the open-source Minecraft launcher that starts Minecraft for real players (launcher L4a, DECIDED by the owner,
  November 23, 2026). https://github.com/PrismLauncher/PrismLauncher
- Licence: GPL-3.0-only for its code; logo and related assets CC BY-SA 4.0; third-party parts listed in its COPYING.md
  (Qt LGPLv3 and others). Its README: "You are free to fork, redistribute and provide custom builds as long as you
  follow the terms of the license".
- On this PC: 11.1.1, installed November 25, 2026 with `winget install PrismLauncher.PrismLauncher --scope user`
  (`%LOCALAPPDATA%\Programs\PrismLauncher`, data in `%APPDATA%\PrismLauncher`). To uninstall: Windows' Apps list.
- Shipping it (L6, PROPOSED): the official portable build `PrismLauncher-Windows-MSVC-Portable-11.1.1.zip` (SHA-256
  ab35a770fb06d89d2ccc098079db5db329fb4e68f42b72babd8b095efde3d2d7), unchanged, with its licence and notices and a link
  to its source (tag 11.1.1). Open question before a public release: whether its built-in Microsoft sign-in key may be
  shipped inside another program (its README invites questions as a GitHub issue; asking is the owner's call).
