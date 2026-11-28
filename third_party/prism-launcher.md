# Prism Launcher (downloaded by setup on the player's PC since launcher 0.8.0; no longer shipped)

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

## Downloaded, not shipped (launcher 0.8.0, November 28, 2026)

Before the repository goes public (owner's choice), Prism is no longer inside our installer: our installer would
otherwise hand out Prism's Microsoft sign-in key (its client ID), and nothing says another project may do that. Setup's
Minecraft line downloads the official portable 11.1.1 build from Prism's own GitHub release (SHA-256 ab35a770...) into
`%LOCALAPPDATA%\ReadyPlayer2\tools\PrismLauncher` (outside the program folder, so updates keep it), removes
`portable.txt`, and starts it with `--dir %LOCALAPPDATA%\ReadyPlayer2\prism` as before (`hub/ReadyPlayer2.Hub/Prism.cs`,
`Download`). A PC updated from an older install keeps its sign-in: only the program is downloaded again.
