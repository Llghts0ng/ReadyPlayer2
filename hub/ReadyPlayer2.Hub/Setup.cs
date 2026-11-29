// The setup checklist (launcher step L6b; launcher plan, "L6 plan"). Each line checks one thing the games need and, where
// it can, fixes it itself; the setup screen (MainWindow) shows the lines and their FIX buttons. Lines, in order:
//   steam     Steam and Skyrim Special Edition found (Steam's own library list)
//   copy      the Ready Player-2 Skyrim copy: a full copy of the Steam install (DECIDED, owner, November 26, 2026), next
//             to the Steam library that holds Skyrim, never sharing files with it
//   version   Skyrim 1.6.1170 in the copy: Bethesda's own files for that version through DepotDownloader, signed in to
//             the player's Steam account (QR code or name and password, DECIDED, owner, November 26), plus steam_appid.txt
//   skse      SKSE 2.2.6, downloaded from SKSE's own site on this PC (it may not be shipped; launcher plan, "L6 findings")
//   files     our plugin, Address Library and our Skyrim Together build put into the copy's Data folder (from the package)
//   settings  bAlwaysActive=1 in SkyrimPrefs.ini (Skyrim keeps running behind Minecraft), after a backup
//   prism     signed in to Microsoft in Prism Launcher
//   sample    the importer reads the player's own games: shouts, the blocks plugin in the copy, Steve (L6b-2); Minecraft's
//             files and Java come from Mojang first (MojangFiles.cs)
// In the development setup most lines only check (the test copy was made by hand, docs/setup.md).

using System.Diagnostics;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using Microsoft.Win32;
using SharpCompress.Archives;

namespace ReadyPlayer2.Launcher;

enum LineState { Checking, Done, Missing, Working, Failed, Waiting }

sealed class SetupLine(string id, string title)
{
    public string Id { get; } = id;
    public string Title { get; } = title;
    public LineState State { get; set; } = LineState.Checking;
    /// <summary>What was found, what is being done, or what the player must do.</summary>
    public string Detail { get; set; } = "";
    /// <summary>The line can fix itself (its FIX button shows).</summary>
    public bool CanFix { get; set; }
}

/// <summary>How to sign in to Steam for DepotDownloader.</summary>
sealed record SteamSignIn(bool Qr, string User = "", string Password = "");

sealed partial class Setup(Settings settings, Log log)
{
    public const string SkyrimAppId = "489830";
    public const string SkyrimVersion = "1.6.1170.0";
    /// <summary>Bethesda's depots and manifests for Skyrim 1.6.1170 (docs/setup.md).</summary>
    private static readonly (string Depot, string Manifest)[] Depots =
    [
        ("489831", "8442952117333549665"),
        ("489832", "8042843504692938467"),
        ("489833", "1914580699073641964"),
    ];
    private const string SkseUrl = "https://skse.silverlock.org/beta/skse64_2_02_06.7z";
    private const string SkseSha256 = "d7297f1a1d613e5265e1af4dbbfe8bd37a32719c1ccef363fc6187fa6eba0848";  // November 26, 2026
    public const string SksePage = "https://skse.silverlock.org/";
    private static readonly string[] SkseFiles = ["skse64_loader.exe", "skse64_1_6_1170.dll"];

    public List<SetupLine> Lines { get; } =
    [
        new("steam", "STEAM AND SKYRIM"),
        new("copy", "READY PLAYER-2 SKYRIM COPY"),
        new("version", "SKYRIM 1.6.1170"),
        new("skse", "SKSE"),
        new("files", "READY PLAYER-2 FILES IN SKYRIM"),
        new("settings", "SKYRIM SETTINGS"),
        new("prism", "MINECRAFT SIGN-IN (PRISM)"),
        new("sample", "YOUR GAMES SAMPLED"),
    ];

    /// <summary>Raised on any thread when a line changes.</summary>
    public event Action? Changed;
    /// <summary>DepotDownloader's QR code (true = dark module), raised whenever Steam shows a new one.</summary>
    public event Action<bool[,]>? QrCode;
    /// <summary>DepotDownloader asks for a Steam Guard code: the question; answer with <see cref="Answer"/>.</summary>
    public event Action<string>? Question;

    private Process? depot;
    /// <summary>A line is being fixed. Lines are fixed independently (the Steam sign-in can run while Prism waits).</summary>
    public bool Busy => Lines.Any(l => l.State == LineState.Working);

    /// <summary>Test options (--setup-source, --setup-copy): a stand-in Steam Skyrim folder and copy, for checks on the
    /// development PC without touching the real ones.</summary>
    public string? TestSource { get; init; }

    public SetupLine Line(string id) => Lines.First(l => l.Id == id);
    public bool AllDone => Lines.All(l => l.State == LineState.Done);

    // ---------------------------------------------------------------- finding things

    /// <summary>Steam's folder (HKCU\Software\Valve\Steam, SteamPath), or null.</summary>
    public static string? SteamFolder =>
        Registry.GetValue(@"HKEY_CURRENT_USER\Software\Valve\Steam", "SteamPath", null) is string p && Directory.Exists(p)
            ? Path.GetFullPath(p) : null;

    /// <summary>Steam's libraries (steamapps\libraryfolders.vdf), the Steam folder first.</summary>
    public static List<string> SteamLibraries()
    {
        var list = new List<string>();
        if (SteamFolder is not { } steam) return list;
        list.Add(steam);
        var vdf = Path.Combine(steam, "steamapps", "libraryfolders.vdf");
        if (!File.Exists(vdf)) return list;
        foreach (Match m in VdfPath().Matches(File.ReadAllText(vdf)))
        {
            var path = Path.GetFullPath(m.Groups[1].Value.Replace(@"\\", @"\"));
            if (Directory.Exists(path) && !list.Contains(path, StringComparer.OrdinalIgnoreCase)) list.Add(path);
        }
        return list;
    }

    [GeneratedRegex("\"path\"\\s+\"([^\"]+)\"")]
    private static partial Regex VdfPath();
    [GeneratedRegex("\"installdir\"\\s+\"([^\"]+)\"")]
    private static partial Regex VdfInstallDir();

    /// <summary>Skyrim Special Edition's Steam folder and the library that holds it, or nulls.</summary>
    public (string? Skyrim, string? Library) FindSkyrim()
    {
        if (TestSource != null) return (TestSource, Path.GetDirectoryName(TestSource));
        foreach (var lib in SteamLibraries())
        {
            var acf = Path.Combine(lib, "steamapps", $"appmanifest_{SkyrimAppId}.acf");
            if (!File.Exists(acf)) continue;
            var dir = VdfInstallDir().Match(File.ReadAllText(acf)) is { Success: true } m ? m.Groups[1].Value : "Skyrim Special Edition";
            var folder = Path.Combine(lib, "steamapps", "common", dir);
            if (File.Exists(Path.Combine(folder, "SkyrimSE.exe"))) return (folder, lib);
        }
        return (null, null);
    }

    /// <summary>Where the copy is or will be: Settings, else the development test copy, else next to the Steam library
    /// that holds Skyrim ("ReadyPlayer2 Skyrim" in that library's folder).</summary>
    public string? CopyFolder()
    {
        if (TestSource != null && settings.SkyrimCopy.Length == 0) return Path.Combine(Path.GetDirectoryName(TestSource)!, "ReadyPlayer2 Skyrim");
        if (Install.SkyrimCopy(settings) is { } c) return c;
        return FindSkyrim().Library is { } lib ? Path.Combine(lib, "ReadyPlayer2 Skyrim") : null;
    }

    public static string SkyrimPrefs => DocumentsPrefs;

    public static string DocumentsPrefs { get; } = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
        "My Games", "Skyrim Special Edition", "SkyrimPrefs.ini");

    // ---------------------------------------------------------------- checking

    /// <summary>Checks every line (quick: no downloads, no copying).</summary>
    public void CheckAll()
    {
        foreach (var line in Lines) if (line.State != LineState.Working) Check(line);
        Changed?.Invoke();
    }

    private void Set(SetupLine line, LineState state, string detail, bool canFix = false)
    {
        line.State = state;
        line.Detail = detail;
        line.CanFix = canFix;
        Changed?.Invoke();
    }

    private void Check(SetupLine line)
    {
        try { CheckOne(line); }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException or InvalidOperationException)
        {
            Set(line, LineState.Failed, $"could not check: {e.Message}");
        }
    }

    private void CheckOne(SetupLine line)
    {
        var dev = Install.RepoRoot != null && TestSource == null;
        var copy = CopyFolder();
        var copyStarted = copy != null && File.Exists(Path.Combine(copy, "SkyrimSE.exe"));
        // Made = finished: MakeCopy writes its marker last (the development test copy was made by hand, without one).
        // SkyrimSE.exe alone is not enough: it is copied early, so a copy stopped halfway looked made, while the Skyrim
        // start (which reads the copy's place from Settings, saved only at the end) said it was missing (owner, Nov 27).
        var copyMade = copyStarted && (File.Exists(Path.Combine(copy!, CopyMarker)) || (dev && settings.SkyrimCopy.Length == 0));
        if (copyMade && settings.SkyrimCopy.Length == 0 && !dev)
        {
            settings.SkyrimCopy = copy!;
            settings.Save();
        }
        if (Modlist.Folder is { } modlist && CheckModlistLine(line, modlist)) return;
        switch (line.Id)
        {
            case "steam":
                var (skyrim, _) = FindSkyrim();
                if (SteamFolder == null && TestSource == null) Set(line, LineState.Missing, "Steam is not installed. Install Steam (store.steampowered.com), sign in, then CHECK AGAIN.");
                else if (skyrim == null) Set(line, LineState.Missing, "Skyrim Special Edition (or Anniversary Edition) is not installed in Steam. Install it from your Steam library, then CHECK AGAIN.");
                else Set(line, LineState.Done, skyrim);
                break;
            case "copy":
                if (copyMade) Set(line, LineState.Done, copy!);
                else if (FindSkyrim().Skyrim is not { } source) Set(line, LineState.Waiting, "waits for Skyrim in Steam");
                else if (copyStarted) Set(line, LineState.Missing, $"the copy in {copy} stopped before it finished. FIX carries on where it stopped (files already copied are kept).", canFix: true);
                else Set(line, LineState.Missing, $"a full copy of {source} (about {Gb(FolderSize(source))}) goes to {copy}. Your Steam install is never changed.", canFix: true);
                break;
            case "version":
                if (!copyMade) { Set(line, LineState.Waiting, "waits for the copy"); break; }
                var version = FileVersionInfo.GetVersionInfo(Path.Combine(copy!, "SkyrimSE.exe")).FileVersion ?? "?";
                var appId = File.Exists(Path.Combine(copy!, "steam_appid.txt"));
                if (version == SkyrimVersion && appId) Set(line, LineState.Done, $"Skyrim {version}");
                else if (DepotDownloaderExe == null) Set(line, LineState.Missing, $"the copy is Skyrim {version}; DepotDownloader is missing (development setup: docs/setup.md, or build the package once)");
                else Set(line, LineState.Missing, version == SkyrimVersion ? "steam_appid.txt is missing" : $"the copy is Skyrim {version}. Bethesda's files for 1.6.1170 come from Steam: sign in below (once).", canFix: true);
                break;
            case "skse":
                if (!copyMade) { Set(line, LineState.Waiting, "waits for the copy"); break; }
                var missing = SkseFiles.Where(f => !File.Exists(Path.Combine(copy!, f))).ToList();
                if (missing.Count == 0) Set(line, LineState.Done, "SKSE 2.2.6 (skse.silverlock.org)");
                else Set(line, LineState.Missing, "SKSE 2.2.6 is downloaded from its own site, skse.silverlock.org, and put into the copy.", canFix: true);
                break;
            case "files":
                if (!copyMade) { Set(line, LineState.Waiting, "waits for the copy"); break; }
                if (Install.SkyrimDataPackage is { } package)
                {
                    var stale = StaleFiles(package, Path.Combine(copy!, "Data")).Count;
                    if (stale == 0) Set(line, LineState.Done, "our plugin, Address Library (by meh321) and Skyrim Together");
                    else Set(line, LineState.Missing, $"{stale} files to put into the copy's Data folder", canFix: true);
                }
                else
                {
                    var need = new[] { @"SKSE\Plugins\versionlib-1-6-1170-0.bin", @"SkyrimTogetherReborn\SkyrimTogether.exe" }
                        .Where(f => !File.Exists(Path.Combine(copy!, "Data", f))).ToList();
                    if (need.Count == 0) Set(line, LineState.Done, "Address Library and Skyrim Together (development setup)");
                    else Set(line, LineState.Missing, $"missing: {string.Join(", ", need)} (development setup: docs/setup.md)");
                }
                break;
            case "settings":
                if (!File.Exists(SkyrimPrefs)) Set(line, LineState.Missing, "Skyrim has not made its settings yet: start Skyrim once from Steam (to its main menu), quit, then CHECK AGAIN.");
                else if (AlwaysActive(File.ReadAllLines(SkyrimPrefs))) Set(line, LineState.Done, "bAlwaysActive=1 (Skyrim keeps running behind Minecraft)");
                else Set(line, LineState.Missing, "adds bAlwaysActive=1 to SkyrimPrefs.ini, so Skyrim keeps running behind Minecraft (a backup is made first)", canFix: true);
                break;
            case "prism":
                if (!settings.MinecraftPrism) Set(line, LineState.Done, "not used: Minecraft's test client is chosen in Settings (development)");
                else if (Prism.Exe == null) Set(line, LineState.Missing, dev ? "Prism Launcher is not installed (winget install PrismLauncher.PrismLauncher)" : "downloads Prism Launcher (open-source, approved by Microsoft for Minecraft sign-in) from its own GitHub page, then opens it: finish its first-start setup and sign in to your Microsoft account. Ready Player-2 never sees your password.", canFix: !dev);
                else if (Prism.SignedIn) Set(line, LineState.Done, "signed in to Microsoft");
                else Set(line, LineState.Missing, "opens Prism Launcher: finish its first-start setup and sign in to your Microsoft account (Accounts, top right). Prism has Microsoft's approval for this; Ready Player-2 never sees your password.", canFix: true);
                break;
            case "sample":
                if (!copyMade) { Set(line, LineState.Waiting, "waits for the copy"); break; }
                var have = new[]
                {
                    (Path.Combine(Install.CacheFolder, "skyrim", "shout_settings.json"), "shouts"),
                    (Path.Combine(copy!, "Data", "ReadyPlayer2.esl"), "blocks"),
                    (Path.Combine(Install.CacheFolder, "minecraft", "avatar", "steve.glb"), "Steve"),
                };
                var lacking = have.Where(h => !File.Exists(h.Item1)).Select(h => h.Item2).ToList();
                if (lacking.Count == 0) Set(line, LineState.Done, "shouts, Minecraft's blocks for Skyrim, and Steve (from your own games)");
                else if (Install.ImporterExe == null) Set(line, LineState.Missing, "the importer is not built (development: cd importer\\ReadyPlayer2.Importer; dotnet build -c Release)");
                else Set(line, LineState.Missing, $"reads your own Skyrim and Minecraft (never changing them) to make {string.Join(", ", lacking)}. Minecraft's files come from Mojang first (about 150 MB). Takes a few minutes.", canFix: true);
                break;
        }
    }

    /// <summary>Skyrim from an MO2 modlist (Modlist.cs): the copy's four lines become checks of the list (it is made with
    /// its own tools, so they only check), the settings line reads the profile's ini files and the blocks are looked
    /// for in our mod. False: the line is not one of these (checked as usual).</summary>
    private bool CheckModlistLine(SetupLine line, string modlist)
    {
        switch (line.Id)
        {
            case "copy":
                var problems = Modlist.Problems(modlist);
                if (problems.Count == 0) Set(line, LineState.Done, $"not needed: Skyrim runs from the modlist in {modlist} (Settings)");
                else Set(line, LineState.Missing, $"the modlist in {modlist}: {string.Join("; ", problems)}. Or choose RP2 COPY in Settings.");
                return true;
            case "version":
                var exe = Modlist.GameRoot(modlist) is { } root ? Path.Combine(root, "SkyrimSE.exe") : null;
                var version = exe != null && File.Exists(exe) ? FileVersionInfo.GetVersionInfo(exe).FileVersion ?? "?" : null;
                if (version == SkyrimVersion) Set(line, LineState.Done, $"Skyrim {version} (the modlist's own)");
                else Set(line, LineState.Missing, version == null ? "the modlist's Skyrim was not found" : $"the modlist's Skyrim is {version}; Ready Player-2 needs {SkyrimVersion}");
                return true;
            case "skse":
                var loader = Modlist.GameRoot(modlist) is { } r ? Path.Combine(r, "skse64_loader.exe") : null;
                if (loader != null && File.Exists(loader)) Set(line, LineState.Done, "SKSE (the modlist's own)");
                else Set(line, LineState.Missing, "the modlist's Skyrim has no SKSE (skse64_loader.exe)");
                return true;
            case "files":
                var mod = Modlist.Mod(modlist);
                if (File.Exists(Path.Combine(mod, "SKSE", "Plugins", "ReadyPlayer2.dll"))) Set(line, LineState.Done, $"in the mod \"{Modlist.ModName}\" (our plugin is updated there at each start)");
                else Set(line, LineState.Missing, $"the mod \"{Modlist.ModName}\" has no plugin (see the modlist line)");
                return true;
            case "settings":
                if (Modlist.Inis(modlist).Any(f => File.Exists(f) && AlwaysActive(File.ReadAllLines(f)))) Set(line, LineState.Done, "bAlwaysActive=1 (in the modlist's profile)");
                else Set(line, LineState.Missing, $"adds bAlwaysActive=1 to {Modlist.Inis(modlist)[0]}, so Skyrim keeps running behind Minecraft (a backup is made first)", canFix: true);
                return true;
            case "sample":
                if (File.Exists(Path.Combine(Install.CacheFolder, "skyrim", "shout_settings.json"))
                    && File.Exists(Path.Combine(Modlist.Mod(modlist), "ReadyPlayer2.esl"))
                    && File.Exists(Path.Combine(Install.CacheFolder, "minecraft", "avatar", "steve.glb")))
                    Set(line, LineState.Done, "shouts, Minecraft's blocks for Skyrim (in the mod), and Steve (from your own games)");
                else if (Install.ImporterExe == null) Set(line, LineState.Missing, "the importer is not built (development: cd importer\\ReadyPlayer2.Importer; dotnet build -c Release)");
                else Set(line, LineState.Missing, "reads your own Skyrim and Minecraft (never changing them) to make shouts, blocks and Steve; the blocks go into the modlist's mod. Takes a few minutes.", canFix: true);
                return true;
        }
        return false;
    }

    /// <summary>The importer, run twice: everything but Steve (shouts, the blocks plugin in the copy), then Steve. Minecraft's
    /// files and Java are Mojang's own, downloaded first (MojangFiles.cs).</summary>
    private async Task Sample(SetupLine line)
    {
        var version = Prism.MinecraftVersion;
        if (!MojangFiles.Ready(version)) await MojangFiles.Get(version, s => Set(line, LineState.Working, s));
        var skyrim = FindSkyrim().Skyrim ?? throw new InvalidOperationException("Skyrim was not found in Steam");
        // A modlist: the blocks are written into a staging "copy" (the importer writes into <copy>\Data), then copied
        // into our mod, which is the modlist's equivalent of the Data folder.
        var staging = Modlist.Folder != null ? Path.Combine(Install.UserFolder, "modlist-blocks") : null;
        if (staging != null) Directory.CreateDirectory(Path.Combine(staging, "Data"));
        var common = new List<string>
        {
            "--skyrim", skyrim, "--cache", Install.CacheFolder, "--minecraft", MojangFiles.Folder,
            "--play-copy", staging ?? CopyFolder()!, "--java", MojangFiles.Java!,
        };
        await RunImporter(line, common, "shouts and blocks");
        if (staging != null && Modlist.Folder is { } modlist) CopyTree(Path.Combine(staging, "Data"), Modlist.Mod(modlist));
        await RunImporter(line, [.. common, "--only", "steve"], "Steve");
    }

    private void CopyTree(string from, string to)
    {
        var files = Directory.GetFiles(from, "*", SearchOption.AllDirectories);
        foreach (var f in files)
        {
            var target = Path.Combine(to, Path.GetRelativePath(from, f));
            Directory.CreateDirectory(Path.GetDirectoryName(target)!);
            File.Copy(f, target, overwrite: true);
        }
        log.Write($"Setup: {files.Length} sampled block files put into {to}.");
    }

    private async Task RunImporter(SetupLine line, List<string> args, string what)
    {
        var info = new ProcessStartInfo(Install.ImporterExe!)
        {
            UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true,
            WorkingDirectory = Path.GetDirectoryName(Install.ImporterExe!)!,
        };
        foreach (var a in args) info.ArgumentList.Add(a);
        log.Write($"Setup: the importer samples {what}.");
        Set(line, LineState.Working, $"sampling {what}");
        using var p = Process.Start(info)!;
        var last = "";
        var errors = new StringBuilder();
        var err = Task.Run(async () => { string? l; while ((l = await p.StandardError.ReadLineAsync()) != null) lock (errors) errors.AppendLine(l); });
        string? text;
        while ((text = await p.StandardOutput.ReadLineAsync()) != null)
        {
            if (text.Trim().Length == 0) continue;
            last = text.Trim();
            log.Write($"  importer: {last}");
            Set(line, LineState.Working, $"sampling {what}: {(last.Length > 90 ? last[..90] + " ..." : last)}");
        }
        await p.WaitForExitAsync();
        await err;
        if (p.ExitCode != 0)
        {
            var why = errors.ToString().Split('\n').FirstOrDefault(l => l.Trim().Length > 0)?.Trim() ?? last;
            throw new InvalidOperationException($"the importer stopped while sampling {what}: {why}");
        }
    }

    // ---------------------------------------------------------------- fixing

    /// <summary>Fixes one line; a Steam sign-in is needed for "version".</summary>
    public async Task Fix(string id, SteamSignIn? steam = null)
    {
        if (Line(id).State == LineState.Working) return;
        var line = Line(id);
        Set(line, LineState.Working, "starting");
        try
        {
            switch (id)
            {
                case "copy": await MakeCopy(line); break;
                case "version": await Downgrade(line, steam ?? throw new InvalidOperationException("sign in to Steam first")); break;
                case "skse": await InstallSkse(line); break;
                case "files": await Task.Run(() => PutFiles(line)); break;
                case "settings": FixSettings(line); break;
                case "prism": await SignInPrism(line); break;
                case "sample": await Sample(line); break;
            }
            log.Write($"Setup: {line.Title} done.");
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException or InvalidOperationException
                                  or HttpRequestException or TaskCanceledException or System.ComponentModel.Win32Exception
                                  or SharpCompress.Common.ArchiveException)
        {
            log.Write($"Setup: {line.Title} failed: {e.Message}");
            Set(line, LineState.Failed, e.Message, canFix: true);
            CheckAllExcept(line);
            return;
        }
        line.State = LineState.Checking;  // CheckAll skips lines still marked Working, so this one must leave that state
        CheckAll();
    }

    private void CheckAllExcept(SetupLine failed)
    {
        foreach (var l in Lines) if (l != failed && l.State != LineState.Working) Check(l);
        Changed?.Invoke();
    }

    /// <summary>Copies the whole Steam install, file by file (files already copied with the right size are skipped, so
    /// a stopped copy carries on).</summary>
    private async Task MakeCopy(SetupLine line)
    {
        var (source, _) = FindSkyrim();
        var target = CopyFolder();
        if (source == null || target == null) throw new InvalidOperationException("Skyrim was not found in Steam");
        await Task.Run(() =>
        {
            try { Directory.CreateDirectory(target); }
            catch (UnauthorizedAccessException)
            {
                // A Steam library this Windows user may not write to: use the same drive's top folder instead.
                target = Path.Combine(Path.GetPathRoot(target)!, "ReadyPlayer2 Skyrim");
                Directory.CreateDirectory(target);
            }
            var files = Directory.GetFiles(source, "*", SearchOption.AllDirectories);
            long total = files.Sum(f => new FileInfo(f).Length), done = 0;
            long toCopy = files.Where(f => !SameSize(f, Path.Combine(target, Path.GetRelativePath(source, f)))).Sum(f => new FileInfo(f).Length);
            var free = new DriveInfo(Path.GetPathRoot(target)!).AvailableFreeSpace;
            if (toCopy + (2L << 30) > free)
                throw new InvalidOperationException($"not enough free space on {Path.GetPathRoot(target)}: the copy needs {Gb(toCopy)} more, {Gb(free)} is free");
            log.Write($"Setup: copying Skyrim ({files.Length} files, {Gb(total)}) from {source} to {target}.");
            var shown = DateTime.MinValue;
            foreach (var f in files)
            {
                var to = Path.Combine(target, Path.GetRelativePath(source, f));
                if (!SameSize(f, to))
                {
                    // Copied under another name, then renamed: a copy stopped in the middle never leaves a cut-off
                    // file under the real name.
                    Directory.CreateDirectory(Path.GetDirectoryName(to)!);
                    File.Copy(f, to + ".rp2part", overwrite: true);
                    File.Move(to + ".rp2part", to, overwrite: true);
                }
                done += new FileInfo(f).Length;
                if (DateTime.Now - shown > TimeSpan.FromSeconds(1))
                {
                    shown = DateTime.Now;
                    Set(line, LineState.Working, $"copying: {Gb(done)} of {Gb(total)} ({100.0 * done / Math.Max(total, 1):0}%), {Path.GetFileName(f)}");
                }
            }
            // Last: the marker that says the copy is complete.
            File.WriteAllText(Path.Combine(target, CopyMarker), $"Ready Player-2 Skyrim copy of {source}, {files.Length} files, finished {DateTime.Now:yyyy-MM-dd HH:mm}.\r\n");
        });
        settings.SkyrimCopy = target;
        settings.Save();
        log.Write($"Setup: the Skyrim copy is {target}.");
    }

    /// <summary>Written into the copy when every file is there.</summary>
    public const string CopyMarker = "ReadyPlayer2-copy.txt";

    public string? DepotDownloaderExe
    {
        get
        {
            // Test only: RP2_DEPOTDOWNLOADER names a stand-in (scripts\fake-depotdownloader.cmd) to check the questions.
            if (Environment.GetEnvironmentVariable("RP2_DEPOTDOWNLOADER") is { Length: > 0 } fake && File.Exists(fake)) return fake;
            var installed = Path.Combine(Install.AppFolder, "tools", "DepotDownloader", "DepotDownloader.exe");
            if (Install.Installed && File.Exists(installed)) return installed;
            var dev = Install.RepoRoot is { } r ? Path.Combine(r, "Tools", "package", "app", "tools", "DepotDownloader", "DepotDownloader.exe") : null;
            return dev != null && File.Exists(dev) ? dev : null;
        }
    }

    /// <summary>Downloads Bethesda's 1.6.1170 files straight into the copy with DepotDownloader, signed in to Steam.
    /// The password goes to DepotDownloader only (on its command line, on this PC) and is never written to a log.</summary>
    private async Task Downgrade(SetupLine line, SteamSignIn steam)
    {
        var copy = CopyFolder()!;
        var version = FileVersionInfo.GetVersionInfo(Path.Combine(copy, "SkyrimSE.exe")).FileVersion;
        if (version != SkyrimVersion)
        {
            var info = new ProcessStartInfo(DepotDownloaderExe ?? throw new InvalidOperationException("DepotDownloader is missing"))
            {
                UseShellExecute = false, CreateNoWindow = true,
                RedirectStandardOutput = true, RedirectStandardError = true, RedirectStandardInput = true,
                StandardOutputEncoding = Encoding.UTF8,
                WorkingDirectory = Install.UserFolder,
            };
            info.ArgumentList.Add("-app"); info.ArgumentList.Add(SkyrimAppId);
            info.ArgumentList.Add("-depot"); foreach (var d in Depots) info.ArgumentList.Add(d.Depot);
            info.ArgumentList.Add("-manifest"); foreach (var d in Depots) info.ArgumentList.Add(d.Manifest);
            info.ArgumentList.Add("-dir"); info.ArgumentList.Add(copy);
            if (steam.Qr) info.ArgumentList.Add("-qr");
            else
            {
                info.ArgumentList.Add("-username"); info.ArgumentList.Add(steam.User);
                info.ArgumentList.Add("-password"); info.ArgumentList.Add(steam.Password);
            }
            log.Write($"Setup: downloading Skyrim 1.6.1170's files from Steam ({(steam.Qr ? "QR code sign-in" : $"signed in as {steam.User}")}) into {copy}.");
            Set(line, LineState.Working, "connecting to Steam");
            using var p = Process.Start(info)!;
            depot = p;
            lastDepotLines.Clear();
            // Both streams the same way: DepotDownloader writes its Steam Guard questions and sign-in errors to its
            // error stream (ConsoleAuthenticator.cs in its source, 3.4.0), its QR code and progress to the normal one.
            await Task.WhenAll(ReadDepotStream(p.StandardOutput, line), ReadDepotStream(p.StandardError, line));
            await p.WaitForExitAsync();
            depot = null;
            if (FileVersionInfo.GetVersionInfo(Path.Combine(copy, "SkyrimSE.exe")).FileVersion != SkyrimVersion)
            {
                string? why;
                lock (lastDepotLines)
                    why = lastDepotLines.LastOrDefault(l => l.Contains("fail", StringComparison.OrdinalIgnoreCase) || l.Contains("error", StringComparison.OrdinalIgnoreCase)
                        || l.Contains("denied", StringComparison.OrdinalIgnoreCase) || l.Contains("not available", StringComparison.OrdinalIgnoreCase)
                        || l.Contains("unable", StringComparison.OrdinalIgnoreCase) || l.Contains("rejected", StringComparison.OrdinalIgnoreCase))
                        ?? lastDepotLines.LastOrDefault();
                throw new InvalidOperationException($"the download did not finish: {why ?? $"DepotDownloader ended with code {p.ExitCode}"}");
            }
            // DepotDownloader keeps its own notes in the folder it downloads to; the copy does not need them.
            var notes = Path.Combine(copy, ".DepotDownloader");
            if (Directory.Exists(notes)) Directory.Delete(notes, recursive: true);
        }
        // Skyrim started outside Steam (by SKSE or Skyrim Together) needs to know its Steam app id.
        await File.WriteAllTextAsync(Path.Combine(copy, "steam_appid.txt"), SkyrimAppId);
    }

    private readonly List<string> lastDepotLines = [];
    private int qrShown;

    /// <summary>Reads one of DepotDownloader's streams character by character: its questions ("Please enter ...") end
    /// without a new line, and its QR code is a block of lines.</summary>
    private async Task ReadDepotStream(StreamReader reader, SetupLine line)
    {
        var current = new StringBuilder();
        List<string>? qr = null;
        var buffer = new char[4096];
        while (true)
        {
            var readTask = reader.ReadAsync(buffer, 0, buffer.Length);
            // A question waits for an answer without a new line: show it once output pauses.
            if (await Task.WhenAny(readTask, Task.Delay(700)) != readTask)
            {
                if (current.Length > 0 && current.ToString().Contains("enter", StringComparison.OrdinalIgnoreCase))
                {
                    var q = current.ToString().Trim();
                    current.Clear();
                    log.Write($"  steam: {q}");
                    Set(line, LineState.Working, "Steam Guard: type the code below");
                    Question?.Invoke(q);
                }
                await readTask;
            }
            var n = await readTask;
            if (n == 0) break;
            for (var i = 0; i < n; i++)
            {
                var c = buffer[i];
                if (c == '\r') continue;
                if (c != '\n') { current.Append(c); continue; }
                var text = current.ToString();
                current.Clear();
                // The QR code: after "Use the Steam Mobile App to sign in with this QR code:", a block of lines drawn
                // with two characters per square, blank quiet-zone lines around it. Every refresh (about every 20 s)
                // prints "The QR code has changed:" and then that same heading again, so any heading line starts afresh
                // (taking the second heading as a row once squashed the picture into one line; owner, November 26).
                if (text.Contains("QR code", StringComparison.OrdinalIgnoreCase) && text.TrimEnd().EndsWith(':')) { qr = []; continue; }
                if (qr != null)
                {
                    if (text.Trim().Length > 0 && !text.Any(char.IsLetterOrDigit)) { qr.Add(text); continue; }
                    if (text.Trim().Length == 0 && qr.Count == 0) continue;  // the quiet zone above
                    if (qr.Count >= 21)  // the smallest QR code has 21 rows
                    {
                        QrCode?.Invoke(ParseQr(qr));
                        log.Write($"  steam: QR code {++qrShown} shown ({qr.Count} rows)");
                        Set(line, LineState.Working, "scan the QR code with the Steam app on your phone (it changes about every 20 seconds; scan the one showing now)");
                    }
                    qr = null;
                    if (text.Trim().Length == 0) continue;
                }
                OnDepotLine(text.Trim(), line);
            }
        }
        if (current.Length > 0) OnDepotLine(current.ToString().Trim(), line);
    }

    private DateTime lastProgress;

    private void OnDepotLine(string text, SetupLine line)
    {
        if (text.Length == 0) return;
        lock (lastDepotLines)
        {
            lastDepotLines.Add(text);
            if (lastDepotLines.Count > 40) lastDepotLines.RemoveAt(0);
        }
        // Progress lines look like " 12.34% path\to\file".
        if (DepotPercent().Match(text) is { Success: true } m)
        {
            if (DateTime.Now - lastProgress > TimeSpan.FromSeconds(1))
            {
                lastProgress = DateTime.Now;
                Set(line, LineState.Working, $"downloading Skyrim 1.6.1170's files: {m.Groups[1].Value}%");
            }
            return;
        }
        log.Write($"  steam: {text}");
        if (text.Contains("Mobile App", StringComparison.OrdinalIgnoreCase) && !text.Contains("QR", StringComparison.OrdinalIgnoreCase))
            Set(line, LineState.Working, "confirm the sign-in in the Steam app on your phone");
        else if (text.StartsWith("Success!", StringComparison.OrdinalIgnoreCase) || text.StartsWith("Got session token", StringComparison.OrdinalIgnoreCase)
                 || text.StartsWith("Got ", StringComparison.Ordinal) && text.Contains("licenses", StringComparison.Ordinal))
            Set(line, LineState.Working, "signed in to Steam; getting Skyrim 1.6.1170's file list");
        else if (text.StartsWith("Failed to authenticate", StringComparison.OrdinalIgnoreCase) || text.StartsWith("Unable to login", StringComparison.OrdinalIgnoreCase)
                 || text.StartsWith("Access token was rejected", StringComparison.OrdinalIgnoreCase))
            Set(line, LineState.Working, $"Steam said: {text}");
    }

    [GeneratedRegex(@"^\s*(\d{1,3}(?:\.\d+)?)%\s")]
    private static partial Regex DepotPercent();

    /// <summary>Sends the player's Steam Guard code to DepotDownloader.</summary>
    public void Answer(string text)
    {
        if (depot is { HasExited: false } p) { p.StandardInput.WriteLine(text.Trim()); p.StandardInput.Flush(); }
    }

    /// <summary>Stops a running download (the window closes, or the player cancels).</summary>
    public void Stop()
    {
        try { if (depot is { HasExited: false } p) p.Kill(entireProcessTree: true); }
        catch (InvalidOperationException) { }
    }

    /// <summary>DepotDownloader's QR rows, two characters per square: any non-space is dark.</summary>
    public static bool[,] ParseQr(List<string> rows)
    {
        var width = rows.Max(r => r.Length) / 2;
        var grid = new bool[rows.Count, width];
        for (var y = 0; y < rows.Count; y++)
            for (var x = 0; x < width; x++)
                grid[y, x] = 2 * x < rows[y].Length && rows[y][2 * x] != ' ';
        return grid;
    }

    private static readonly HttpClient http = new() { Timeout = TimeSpan.FromMinutes(2) };

    private async Task InstallSkse(SetupLine line)
    {
        var copy = CopyFolder()!;
        var downloads = Directory.CreateDirectory(Path.Combine(Install.UserFolder, "downloads")).FullName;
        var archive = Path.Combine(downloads, "skse64_2_02_06.7z");
        if (!File.Exists(archive) || Sha256(archive) != SkseSha256)
        {
            Set(line, LineState.Working, "downloading SKSE from skse.silverlock.org");
            var bytes = await http.GetByteArrayAsync(SkseUrl);
            if (Convert.ToHexStringLower(SHA256.HashData(bytes)) != SkseSha256)
                throw new InvalidOperationException($"SKSE's file has changed on its site; get SKSE 2.2.6 for Skyrim 1.6.1170 from {SksePage} and put skse64_loader.exe and skse64_1_6_1170.dll into {copy}");
            await File.WriteAllBytesAsync(archive, bytes);
        }
        Set(line, LineState.Working, "unpacking SKSE");
        await Task.Run(() =>
        {
            using var a = ArchiveFactory.OpenArchive(archive);
            foreach (var name in SkseFiles)
            {
                var entry = a.Entries.FirstOrDefault(e => !e.IsDirectory && Path.GetFileName(e.Key ?? "").Equals(name, StringComparison.OrdinalIgnoreCase))
                    ?? throw new InvalidOperationException($"{name} is not in SKSE's archive");
                using var from = entry.OpenEntryStream();
                using var to = File.Create(Path.Combine(copy, name));
                from.CopyTo(to);
            }
        });
        log.Write($"Setup: SKSE 2.2.6 put into {copy}.");
    }

    /// <summary>Package files whose copy in the Skyrim copy is missing or different (size or time).</summary>
    private static List<string> StaleFiles(string package, string data) =>
        Directory.GetFiles(package, "*", SearchOption.AllDirectories)
            .Where(f =>
            {
                var to = new FileInfo(Path.Combine(data, Path.GetRelativePath(package, f)));
                var from = new FileInfo(f);
                return !to.Exists || to.Length != from.Length || to.LastWriteTimeUtc != from.LastWriteTimeUtc;
            }).ToList();

    private void PutFiles(SetupLine line)
    {
        var package = Install.SkyrimDataPackage ?? throw new InvalidOperationException("development setup: put the files in by hand (docs/setup.md)");
        var data = Path.Combine(CopyFolder()!, "Data");
        var stale = StaleFiles(package, data);
        for (var i = 0; i < stale.Count; i++)
        {
            var to = Path.Combine(data, Path.GetRelativePath(package, stale[i]));
            Directory.CreateDirectory(Path.GetDirectoryName(to)!);
            File.Copy(stale[i], to, overwrite: true);
            if (i % 25 == 0) Set(line, LineState.Working, $"copying files: {i + 1} of {stale.Count}");
        }
        log.Write($"Setup: {stale.Count} Ready Player-2 files put into {data}.");
    }

    private static bool AlwaysActive(string[] lines)
    {
        var inGeneral = false;
        foreach (var raw in lines)
        {
            var l = raw.Trim();
            if (l.StartsWith('[')) inGeneral = l.Equals("[General]", StringComparison.OrdinalIgnoreCase);
            else if (inGeneral && l.Replace(" ", "").Equals("bAlwaysActive=1", StringComparison.OrdinalIgnoreCase)) return true;
        }
        return false;
    }

    private void FixSettings(SetupLine line)
    {
        // A modlist's profile keeps its own ini files (Modlist.Inis); bAlwaysActive goes into the first (skyrim.ini).
        var prefs = Modlist.Folder is { } m ? Modlist.Inis(m)[0] : SkyrimPrefs;
        var lines = File.ReadAllLines(prefs).ToList();
        var backup = $"{prefs}.rp2-backup-{DateTime.Now:yyyyMMdd-HHmmss}";
        File.Copy(prefs, backup);
        lines.RemoveAll(l => l.Trim().StartsWith("bAlwaysActive", StringComparison.OrdinalIgnoreCase));
        var general = lines.FindIndex(l => l.Trim().Equals("[General]", StringComparison.OrdinalIgnoreCase));
        if (general < 0) { lines.Insert(0, "[General]"); general = 0; }
        lines.Insert(general + 1, "bAlwaysActive=1");
        File.WriteAllLines(prefs, lines);
        log.Write($"Setup: bAlwaysActive=1 added to {prefs} (backup {Path.GetFileName(backup)}).");
    }

    private async Task SignInPrism(SetupLine line)
    {
        if (Prism.Exe == null && Install.Installed) await Prism.Download(log, s => Set(line, LineState.Working, s));
        // Updated from a version that shipped Prism: the sign-in in %LOCALAPPDATA%\ReadyPlayer2\prism is still there.
        if (Prism.SignedIn) return;
        Prism.Open();
        Set(line, LineState.Working, "in Prism Launcher's window: finish its setup and sign in to your Microsoft account (Accounts, top right)");
        var until = DateTime.Now.AddMinutes(15);
        while (!Prism.SignedIn)
        {
            if (DateTime.Now > until) throw new InvalidOperationException("no sign-in after 15 minutes; press FIX to try again");
            await Task.Delay(2000);
        }
    }

    // ---------------------------------------------------------------- small helpers

    private static bool SameSize(string a, string b) => File.Exists(b) && new FileInfo(a).Length == new FileInfo(b).Length;
    private static long FolderSize(string folder) => Directory.GetFiles(folder, "*", SearchOption.AllDirectories).Sum(f => new FileInfo(f).Length);
    private static string Gb(long bytes) => bytes >= 1L << 30 ? $"{bytes / (double)(1L << 30):0.0} GB" : $"{bytes / (double)(1L << 20):0} MB";
    private static string Sha256(string path) { using var s = File.OpenRead(path); return Convert.ToHexStringLower(SHA256.HashData(s)); }
}
