# The launcher's libraries and font (hub/ReadyPlayer2.Hub)

Added November 23, 2026, for launcher step L1 (`docs/research/launcher-plan.md`; Avalonia DECIDED by the owner).

| What | Version | Licence | How it is used |
| --- | --- | --- | --- |
| Avalonia UI (`Avalonia`, `Avalonia.Desktop`, `Avalonia.Themes.Fluent`) | 12.2.0 | MIT | NuGet packages in `ReadyPlayer2.Hub.csproj`; the launcher window |
| Press Start 2P (pixel font) | from google/fonts, `ofl/pressstart2p` (downloaded November 23, 2026) | SIL Open Font License 1.1 | Committed unchanged in `hub/ReadyPlayer2.Hub/Assets/Fonts/` with its `OFL.txt`; built into the program |
| ASP.NET Core | comes with .NET 10 | MIT | the bridge's WebSocket server (as before) |
| SharpCompress | 0.50.12 | MIT | NuGet; unpacks SKSE's .7z archive on the player's PC (setup, launcher L6b) |

Sources: https://avaloniaui.net and https://www.nuget.org/packages/Avalonia,
https://github.com/google/fonts/tree/main/ofl/pressstart2p (copyright 2012 The Press Start 2P Project Authors).

The OFL allows bundling the font with software, including GPLv3 software, as long as the font keeps its licence and is not
sold on its own. "Press Start 2P" is a Reserved Font Name: if the font file is ever changed, the changed font must be
renamed.
