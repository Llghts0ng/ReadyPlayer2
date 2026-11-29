// Starting the Ready Player-2 Skyrim copy (launcher step L6a; this was scripts\start-skyrim-test.cmd's work, which the
// "RP2 3" and "RP2 3T" developer shortcuts still use). Works the same in the development setup and when installed; only
// where the plugin comes from and which Skyrim copy is started differ (Install.cs).
//
// Order (each found the hard way, see the script's notes and docs/dev-notes.md):
// 1. Copy our newest plugin into the copy (Skyrim is not running, so the file is free), with its symbols for Crash Logger.
// 2. Skyrim Together's two plugins on or off in Skyrim's plugin list: on only when started through Skyrim Together, or a
//    Skyrim started any other way shows "Skyrim Together is not running!".
// 3. Steam running and signed in BEFORE Skyrim starts: otherwise Skyrim starts Steam, Steam restarts Skyrim, and the
//    restarted Skyrim runs without SKSE or our plugin (owner's test, November 16, 2026).
// 4. Skyrim Together: its local server (unless joining someone else's session), then SkyrimTogether.exe, which starts
//    Skyrim and loads SKSE; or, without Skyrim Together, skse64_loader.exe.

using System.Diagnostics;
using Microsoft.Win32;

namespace ReadyPlayer2.Launcher;

static class SkyrimStart
{
    private static readonly string[] TogetherPlugins = ["SkyrimTogether.esp", "SkyrimTogetherQuestPatches.esp"];

    /// <summary>Runs the whole start; <paramref name="status"/> gets each step in a few words. Throws
    /// InvalidOperationException with words for the player when a step fails.</summary>
    public static async Task Run(string copy, bool together, string? connect, bool startServer, Action<string> status, bool goToLeader = false)
    {
        if (!File.Exists(Path.Combine(copy, "SkyrimSE.exe")))
            throw new InvalidOperationException($"the Ready Player-2 Skyrim copy was not found ({copy})");
        CopyPlugin(copy, status);
        status(SetTogetherPlugins(together));
        MoveContentCatalog(status);
        await WaitForSteam(status);

        if (!together)
        {
            Start(Path.Combine(copy, "skse64_loader.exe"), copy, []);
            status("Skyrim is starting through SKSE");
            return;
        }
        var str = Path.Combine(copy, "Data", "SkyrimTogetherReborn");
        if (startServer && Process.GetProcessesByName("SkyrimTogetherServer").Length == 0)
        {
            Start(Path.Combine(str, "SkyrimTogetherServer.exe"), str, []);  // its own console window, as before
            status("Skyrim Together's server started");
            await Task.Delay(3000);
        }
        var args = new List<string> { "--exePath", Path.Combine(copy, "SkyrimSE.exe") };
        if (connect is { Length: > 0 }) args.AddRange(["--connect", connect]);
        // L4b-4: Steve's visitor character goes to the party leader (the host) once connected (our build's option).
        if (goToLeader && connect is { Length: > 0 }) args.Add("--go-to-leader");
        Start(Path.Combine(str, "SkyrimTogether.exe"), str, args);
        status(connect is { Length: > 0 } ? $"Skyrim Together connects to {connect} once the save is loaded" : "Skyrim is starting through Skyrim Together");
    }

    /// <summary>Step 3: Steam running and signed in before Skyrim starts (started here if needed).</summary>
    private static async Task WaitForSteam(Action<string> status)
    {
        if (!SteamSignedIn())
        {
            var steam = Registry.GetValue(@"HKEY_CURRENT_USER\Software\Valve\Steam", "SteamExe", null) as string;
            if (steam is not { Length: > 0 } || !File.Exists(steam))
                throw new InvalidOperationException("Steam was not found. Start Steam yourself, then press Play again.");
            status("Starting Steam first, then Skyrim. Sign in to Steam if it asks.");
            Process.Start(new ProcessStartInfo(steam, "-silent") { UseShellExecute = false });
            var until = DateTime.Now.AddMinutes(3);
            while (!SteamSignedIn())
            {
                if (DateTime.Now > until)
                    throw new InvalidOperationException("Steam did not finish signing in within 3 minutes. Start Steam yourself, then press Play again.");
                await Task.Delay(2000);
            }
        }
        // A few more seconds so Steam is fully up before Skyrim asks it.
        status("Steam is ready");
        await Task.Delay(5000);
    }

    /// <summary>Skyrim from an MO2 modlist (Modlist.cs): our newest plugin into the list's "Ready Player-2" mod, Steam,
    /// Skyrim Together's server from that mod (it needs no mods, so not through MO2), then MO2 runs its "Skyrim Together"
    /// program with this start's arguments. Always through Skyrim Together: its plugins stay on in the profile.</summary>
    public static async Task RunModlist(string modlist, string? connect, bool startServer, Action<string> status, bool goToLeader = false)
    {
        if (Modlist.Problems(modlist) is { Count: > 0 } problems)
            throw new InvalidOperationException($"the modlist in {modlist} is not ready: {string.Join("; ", problems)}");
        var root = Modlist.GameRoot(modlist)!;
        CopyPluginTo(Path.Combine(Modlist.Mod(modlist), "SKSE", "Plugins"), status);
        MoveContentCatalog(status);
        await WaitForSteam(status);

        var str = Modlist.Together(modlist);
        if (startServer && Process.GetProcessesByName("SkyrimTogetherServer").Length == 0)
        {
            Start(Path.Combine(str, "SkyrimTogetherServer.exe"), str, []);
            status("Skyrim Together's server started");
            await Task.Delay(3000);
        }
        // -a replaces the program's own arguments, so --exePath is given again. One string, MO2 splits it like Windows does.
        var together = $"--exePath \"{Path.Combine(root, "SkyrimSE.exe")}\"";
        if (connect is { Length: > 0 }) together += $" --connect {connect}";
        if (goToLeader && connect is { Length: > 0 }) together += " --go-to-leader";
        var args = new List<string>();
        if (Modlist.Profile(modlist) is { } profile) args.AddRange(["-p", profile]);
        args.AddRange(["run", "-e", "-a", together, Modlist.Program]);
        Start(Modlist.Exe(modlist), modlist, args);
        status(connect is { Length: > 0 } ? $"Skyrim starts through the modlist (Mod Organizer 2) and connects to {connect} once the save is loaded" : "Skyrim is starting through the modlist (Mod Organizer 2) and Skyrim Together");
    }

    private static void CopyPlugin(string copy, Action<string> status) => CopyPluginTo(Path.Combine(copy, "Data", "SKSE", "Plugins"), status);

    private static void CopyPluginTo(string plugins, Action<string> status)
    {
        if (Install.SkyrimPlugin is not { } built) return;
        var target = Path.Combine(plugins, "ReadyPlayer2.dll");
        if (File.Exists(target) && File.GetLastWriteTimeUtc(target) == File.GetLastWriteTimeUtc(built)
            && new FileInfo(target).Length == new FileInfo(built).Length) return;
        try
        {
            Directory.CreateDirectory(plugins);
            File.Copy(built, target, overwrite: true);
            // Its symbols too, so Crash Logger's reports name our own functions (third_party/crashlogger.md).
            var pdb = Path.ChangeExtension(built, ".pdb");
            if (File.Exists(pdb)) File.Copy(pdb, Path.ChangeExtension(target, ".pdb"), overwrite: true);
            status("our Skyrim plugin updated");
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
            throw new InvalidOperationException("Could not update the plugin. Is Skyrim already running? Close it and try again.");
        }
    }

    /// <summary>Skyrim's plugin list (%LOCALAPPDATA%\Skyrim Special Edition\Plugins.txt) with Skyrim Together's plugins
    /// on or off. The list is shared with the player's Steam install, where these files do not exist; Skyrim ignores
    /// lines for missing files there.</summary>
    private static string SetTogetherPlugins(bool on)
    {
        var list = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Skyrim Special Edition", "Plugins.txt");
        var old = File.Exists(list) ? File.ReadAllLines(list) : [];
        var lines = old.Where(l => !TogetherPlugins.Contains(l.TrimStart('*').Trim(), StringComparer.OrdinalIgnoreCase)).ToList();
        if (on) lines.AddRange(TogetherPlugins.Select(p => "*" + p));
        if (!lines.SequenceEqual(old))
        {
            Directory.CreateDirectory(Path.GetDirectoryName(list)!);
            File.WriteAllLines(list, lines);
        }
        return $"Skyrim Together plugins {(on ? "on" : "off")}";
    }

    /// <summary>Skyrim 1.6.1170 can quit silently at start when ContentCatalog.txt (written by newer Skyrim, so by the
    /// player's Steam install whenever it runs) is there (docs/setup.md, step 7). It is moved aside, never deleted:
    /// ContentCatalog.txt.rp2-moved holds the newest one.</summary>
    private static void MoveContentCatalog(Action<string> status)
    {
        var catalog = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Skyrim Special Edition", "ContentCatalog.txt");
        if (!File.Exists(catalog)) return;
        File.Move(catalog, catalog + ".rp2-moved", overwrite: true);
        status("ContentCatalog.txt moved aside (newer Skyrim's file)");
    }

    /// <summary>steam.exe runs and a user is signed in (Steam's ActiveUser is not 0).</summary>
    private static bool SteamSignedIn() =>
        Process.GetProcessesByName("steam").Length > 0
        && Registry.GetValue(@"HKEY_CURRENT_USER\Software\Valve\Steam\ActiveProcess", "ActiveUser", 0) is int user && user != 0;

    private static void Start(string exe, string folder, IEnumerable<string> args)
    {
        if (!File.Exists(exe)) throw new InvalidOperationException($"{Path.GetFileName(exe)} was not found in {folder}");
        var info = new ProcessStartInfo(exe) { WorkingDirectory = folder, UseShellExecute = false };
        foreach (var a in args) info.ArgumentList.Add(a);
        Process.Start(info);
    }
}
