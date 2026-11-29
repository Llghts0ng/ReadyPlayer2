// Skyrim from a Mod Organizer 2 modlist instead of the Ready Player-2 copy (launcher plan, "CSVO option", step 3;
// PROPOSED, Claude Code, November 29, 2026). Made for CSVO, but nothing here is CSVO's own: any portable MO2 instance
// (a Wabbajack list) for Skyrim 1.6.1170 works once it holds a "Ready Player-2" mod and a "Skyrim Together" program.
//
// What the modlist must have (made by hand on this PC on November 28; launcher plan, "Switched on"):
//   mods\Ready Player-2         our plugin (SKSE\Plugins), our Skyrim Together build (SkyrimTogetherReborn), its two
//                               plugins and ReadyPlayer2.esl with Steve's blocks; switched on in the profile
//   ModOrganizer.ini            a program titled "Skyrim Together" (our build, --exePath to the list's SkyrimSE.exe)
//   the profile's plugins.txt   SkyrimTogether.esp, SkyrimTogetherQuestPatches.esp and ReadyPlayer2.esl switched on
// Skyrim Together's plugins stay on in the profile, so this way Skyrim always starts through Skyrim Together.
//
// MO2's command line (MO2 2.5, src/commandline.cpp): ModOrganizer.exe -p <profile> run -e -a "<arguments>" <program>.
// -e: <program> is the title of a configured program; -a replaces that program's arguments (so the session's --connect
// is added here, with the --exePath again). MO2 waits for the program and stays open while it runs.

namespace ReadyPlayer2.Launcher;

static class Modlist
{
    public const string ModName = "Ready Player-2";
    public const string Program = "Skyrim Together";
    private static readonly string[] OurPlugins = ["SkyrimTogether.esp", "SkyrimTogetherQuestPatches.esp", "ReadyPlayer2.esl"];

    /// <summary>The modlist chosen in Settings (its MO2 folder), or null: Skyrim runs from the Ready Player-2 copy.
    /// Set from Settings.SkyrimModlist whenever the settings change (MainWindow.RefreshSettings).</summary>
    public static string? Folder { get; set; }

    public static string Exe(string folder) => Path.Combine(folder, "ModOrganizer.exe");
    public static string Mod(string folder) => Path.Combine(folder, "mods", ModName);

    /// <summary>A modlist folder: ModOrganizer.exe and its ModOrganizer.ini (a portable instance).</summary>
    public static bool Looks(string folder) => File.Exists(Exe(folder)) && File.Exists(Path.Combine(folder, "ModOrganizer.ini"));

    /// <summary>The profile MO2 last used (ModOrganizer.ini, selected_profile=@ByteArray(BottleRim)).</summary>
    public static string? Profile(string folder) => IniValue(Path.Combine(folder, "ModOrganizer.ini"), "selected_profile") is { } p
        ? Unwrap(p) : null;

    public static string? ProfileFolder(string folder) => Profile(folder) is { } p ? Path.Combine(folder, "profiles", p) : null;

    /// <summary>The list's own Skyrim (gamePath=@ByteArray(C:\\Modlists\\CSVO\\Game Root)).</summary>
    public static string? GameRoot(string folder) => IniValue(Path.Combine(folder, "ModOrganizer.ini"), "gamePath") is { } g
        ? Unwrap(g).Replace(@"\\", @"\") : null;

    /// <summary>The profile keeps its own saves (LocalSaves=true) or uses Documents\My Games like plain Skyrim.</summary>
    public static string Saves(string folder) =>
        ProfileFolder(folder) is { } p && IniValue(Path.Combine(p, "settings.ini"), "LocalSaves") == "true"
            ? Path.Combine(p, "saves") : Characters.DocumentsSaves;

    /// <summary>The ini files Skyrim reads for bAlwaysActive: the profile's own (LocalSettings=true) or Documents'.</summary>
    public static string[] Inis(string folder) =>
        ProfileFolder(folder) is { } p && IniValue(Path.Combine(p, "settings.ini"), "LocalSettings") == "true"
            ? [Path.Combine(p, "skyrim.ini"), Path.Combine(p, "skyrimprefs.ini")]
            : [Setup.DocumentsPrefs];

    /// <summary>What the modlist still lacks for Ready Player-2, in words for the player; empty when it is ready.</summary>
    public static List<string> Problems(string folder)
    {
        var problems = new List<string>();
        if (!Looks(folder)) { problems.Add($"no Mod Organizer 2 in {folder}"); return problems; }
        var profile = ProfileFolder(folder);
        if (profile == null || !Directory.Exists(profile)) problems.Add("its MO2 profile was not found (start the list once through ModOrganizer.exe)");
        if (GameRoot(folder) is not { } root || !File.Exists(Path.Combine(root, "SkyrimSE.exe"))) problems.Add("its Skyrim (gamePath in ModOrganizer.ini) was not found");
        var mod = Mod(folder);
        foreach (var f in new[] { @"SKSE\Plugins\ReadyPlayer2.dll", @"SkyrimTogetherReborn\SkyrimTogether.exe", "ReadyPlayer2.esl" })
            if (!File.Exists(Path.Combine(mod, f))) problems.Add($@"mods\{ModName}\{f} is missing");
        if (!ProgramConfigured(folder)) problems.Add($"MO2 has no program titled \"{Program}\"");
        if (profile != null)
        {
            if (!ReadLines(Path.Combine(profile, "modlist.txt")).Contains("+" + ModName)) problems.Add($"the mod \"{ModName}\" is not switched on in the profile");
            var on = ReadLines(Path.Combine(profile, "plugins.txt")).Where(l => l.StartsWith('*')).Select(l => l[1..]).ToHashSet(StringComparer.OrdinalIgnoreCase);
            foreach (var p in OurPlugins) if (!on.Contains(p)) problems.Add($"{p} is not switched on in the profile");
        }
        return problems;
    }

    private static bool ProgramConfigured(string folder) =>
        ReadLines(Path.Combine(folder, "ModOrganizer.ini")).Any(l => l.Contains(@"\title=", StringComparison.Ordinal) && l.EndsWith("=" + Program, StringComparison.Ordinal));

    /// <summary>Our Skyrim Together build inside the mod (its server runs from there, without MO2: it needs no mods).</summary>
    public static string Together(string folder) => Path.Combine(Mod(folder), "SkyrimTogetherReborn");

    private static string Unwrap(string v) => v.StartsWith("@ByteArray(") && v.EndsWith(')') ? v[11..^1] : v;

    private static string? IniValue(string file, string key)
    {
        foreach (var l in ReadLines(file))
        {
            var eq = l.IndexOf('=');
            if (eq > 0 && l[..eq].Trim().Equals(key, StringComparison.OrdinalIgnoreCase)) return l[(eq + 1)..].Trim();
        }
        return null;
    }

    private static string[] ReadLines(string file)
    {
        try { return File.Exists(file) ? File.ReadAllLines(file) : []; }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException) { return []; }
    }
}
