// Where the launcher finds everything it starts or copies (launcher step L6a; launcher plan, "L6 plan").
//
// Two setups, told apart by where the program runs:
// - Development: the program was built inside the project folder (MASTER_DESIGN.md is above it). Paths point into the
//   project: the newest plugin and mod builds, the project's cache\ and Tools\ folders, Fabric's test client.
// - Installed: the player package (ReadyPlayer2-Setup.exe, hub/installer/ReadyPlayer2.iss) put the program into
//   %LOCALAPPDATA%\ReadyPlayer2\app, with package.json beside it. Everything we ship is in that folder; everything the
//   player makes (settings, logs, the sampled cache, Prism's data) is one level up, in %LOCALAPPDATA%\ReadyPlayer2.
//
// Layout of the app folder (written by scripts\build-package.ps1):
//   ReadyPlayer2.exe and its .NET files    the launcher (self-contained: no .NET to install)
//   package.json                           what is inside and which versions
//   importer\                              the importer (self-contained), ModelDump.java
//   skyrim\Data\                           files that go into the player's Skyrim copy's Data folder: our plugin,
//                                          Address Library's 1.6.1170 files, our Skyrim Together build
//   minecraft\                             our mod's jar
//   tools\PrismLauncher\, tools\DepotDownloader\, tools\ffmpeg\
//   licenses\, CREDITS.txt

using System.Text.Json.Nodes;

namespace ReadyPlayer2.Launcher;

static class Install
{
    /// <summary>The project folder in the development setup, or null when installed.</summary>
    public static string? RepoRoot { get; } = FindRepoRoot();

    /// <summary>The folder this program runs from (the app folder when installed).</summary>
    public static string AppFolder { get; } = AppContext.BaseDirectory.TrimEnd(Path.DirectorySeparatorChar);

    /// <summary>Installed by the player package (package.json beside the program, and not inside the project).</summary>
    public static bool Installed { get; } = RepoRoot == null && File.Exists(Path.Combine(AppFolder, "package.json"));

    /// <summary>%LOCALAPPDATA%\ReadyPlayer2: settings, logs, the cache. Shared by test instances (they keep only their
    /// settings and logs apart, Settings.Folder).</summary>
    public static string UserFolder { get; } =
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "ReadyPlayer2");

    /// <summary>One line for the log: which setup this is.</summary>
    public static string Describe() => RepoRoot is { } r ? $"development setup (project folder {r})"
        : Installed ? $"installed package {PackageVersion} ({AppFolder})"
        : $"neither installed nor in the project folder ({AppFolder}); games cannot be started";

    public static string PackageVersion
    {
        get
        {
            try { return JsonNode.Parse(File.ReadAllText(Path.Combine(AppFolder, "package.json")))?["version"]?.GetValue<string>() ?? "?"; }
            catch (Exception e) when (e is IOException or System.Text.Json.JsonException or InvalidOperationException) { return "?"; }
        }
    }

    /// <summary>Sampled game files (avatars, sounds), read by the Minecraft mod. The Skyrim plugin always writes to
    /// %LOCALAPPDATA%\ReadyPlayer2\cache itself.</summary>
    public static string CacheFolder => RepoRoot is { } r ? Path.Combine(r, "cache") : Path.Combine(UserFolder, "cache");

    /// <summary>Our Skyrim plugin to copy into the Skyrim copy before each start: the newest build (development) or
    /// the packaged one. Null when there is none.</summary>
    public static string? SkyrimPlugin => Existing(RepoRoot is { } r
        ? Path.Combine(r, "adapters", "skyrim", "build", "release", "ReadyPlayer2.dll")
        : Path.Combine(AppFolder, "skyrim", "Data", "SKSE", "Plugins", "ReadyPlayer2.dll"));

    /// <summary>The files we put into the player's Skyrim copy's Data folder (installed only; L6b copies them in).</summary>
    public static string? SkyrimDataPackage => Installed ? ExistingFolder(Path.Combine(AppFolder, "skyrim", "Data")) : null;

    /// <summary>Our Minecraft mod's jar: adapters/minecraft/build/libs (version from gradle.properties) or the
    /// packaged one. Null when there is none.</summary>
    public static string? MinecraftMod
    {
        get
        {
            if (RepoRoot is { } r)
            {
                var folder = Path.Combine(r, "adapters", "minecraft");
                var props = Path.Combine(folder, "gradle.properties");
                if (!File.Exists(props)) return null;
                var version = File.ReadLines(props).FirstOrDefault(l => l.StartsWith("version=", StringComparison.Ordinal))?["version=".Length..].Trim();
                return Existing(Path.Combine(folder, "build", "libs", $"readyplayer2-minecraft-{version}.jar"));
            }
            var packaged = Path.Combine(AppFolder, "minecraft");
            return Directory.Exists(packaged)
                ? Directory.GetFiles(packaged, "readyplayer2-minecraft-*.jar").OrderDescending().FirstOrDefault()
                : null;
        }
    }

    /// <summary>The importer (launcher L6b-2): packaged, or the project's Release build. Null when there is none.</summary>
    public static string? ImporterExe => Existing(RepoRoot is { } r
        ? Path.Combine(r, "importer", "ReadyPlayer2.Importer", "bin", "Release", "net10.0", "ReadyPlayer2.Importer.exe")
        : Path.Combine(AppFolder, "importer", "ReadyPlayer2.Importer.exe"));

    /// <summary>Where setup puts Prism Launcher when installed: downloaded from Prism's own GitHub release on the
    /// player's PC (launcher 0.8.0; not shipped, so our installer never carries Prism's Microsoft sign-in key), outside
    /// the app folder so updates keep it. Its data lives in %LOCALAPPDATA%\ReadyPlayer2\prism.</summary>
    public static string PrismToolFolder => Path.Combine(UserFolder, "tools", "PrismLauncher");

    /// <summary>The downloaded Prism Launcher (installed only), or null when not downloaded yet (setup's Minecraft line).</summary>
    public static string? PackagedPrism => Installed ? Existing(Path.Combine(PrismToolFolder, "prismlauncher.exe")) : null;

    public static string PackagedPrismData => Path.Combine(UserFolder, "prism");

    /// <summary>The Ready Player-2 Skyrim copy (1.6.1170 with SKSE): the folder in Settings (L6b fills it in), else in
    /// the development setup the test copy named in importer/game-paths.local.json (skyrim_play_copy). Null: not made yet.</summary>
    public static string? SkyrimCopy(Settings settings)
    {
        if (settings.SkyrimCopy is { Length: > 0 } s) return s;
        if (RepoRoot is not { } r) return null;
        try
        {
            var local = Path.Combine(r, "importer", "game-paths.local.json");
            if (File.Exists(local) && JsonNode.Parse(File.ReadAllText(local))?["skyrim_play_copy"]?.GetValue<string>() is { Length: > 0 } copy)
                return copy;
        }
        catch (Exception e) when (e is IOException or System.Text.Json.JsonException or InvalidOperationException) { }
        return @"C:\Games\Skyrim RP2";
    }

    /// <summary>Where the start times are recorded: docs/measurements in the project, else the user folder.</summary>
    public static string LaunchTimesFile => RepoRoot is { } r
        ? Path.Combine(r, "docs", "measurements", "launch-times.csv")
        : Path.Combine(UserFolder, "launch-times.csv");

    private static string? Existing(string path) => File.Exists(path) ? path : null;
    private static string? ExistingFolder(string path) => Directory.Exists(path) ? path : null;

    private static string? FindRepoRoot()
    {
        for (var dir = new DirectoryInfo(AppContext.BaseDirectory); dir != null; dir = dir.Parent)
            if (File.Exists(Path.Combine(dir.FullName, "MASTER_DESIGN.md"))) return dir.FullName;
        return null;
    }
}
