// Minecraft for real players through Prism Launcher (launcher step L4a; launcher plan, "L4 plan"; DECIDED by the owner,
// November 23, 2026: Prism has Microsoft's approval for Minecraft sign-in, and is driven in the background).
//
// The launcher keeps one Prism instance, "ReadyPlayer2": Minecraft, Fabric Loader, Fabric API, Sodium, Iris and our mod,
// at the versions the mod is built against (adapters/minecraft/gradle.properties and build.gradle). It writes the
// instance's two description files itself (Prism's own format: instance.cfg and mmc-pack.json; Prism fills in the rest
// from its version catalogue, meta.prismlauncher.org, on first start) and downloads the other mods from their official
// servers, checking each file against the server's SHA-1. Nothing from Minecraft or the mods is committed or shipped.
// Starting: prismlauncher -l ReadyPlayer2 [-w <world folder> | -s <address>] (options read from Prism's source,
// launcher/Application.cpp, November 25, 2026).

using System.Diagnostics;
using System.Security.Cryptography;
using System.Text.Json.Nodes;

namespace ReadyPlayer2.Launcher;

static class Prism
{
    public const string InstanceId = "ReadyPlayer2";
    public const string MinecraftVersion = "26.3";
    private const string LoaderVersion = "0.20.1";

    /// <summary>Mods downloaded into the instance: (file name, address). Versions as in build.gradle.</summary>
    private static readonly (string File, string Url)[] Downloads =
    [
        ("fabric-api-0.166.2+26.3.jar", "https://maven.fabricmc.net/net/fabricmc/fabric-api/fabric-api/0.166.2+26.3/fabric-api-0.166.2+26.3.jar"),
        ("sodium-mc26.3-0.9.2-fabric.jar", "https://api.modrinth.com/maven/maven/modrinth/sodium/mc26.3-0.9.2-fabric/sodium-mc26.3-0.9.2-fabric.jar"),
        ("iris-1.11.7+26.3-fabric.jar", "https://api.modrinth.com/maven/maven/modrinth/iris/1.11.7+26.3-fabric/iris-1.11.7+26.3-fabric.jar"),
    ];

    private static readonly HttpClient http = new() { Timeout = TimeSpan.FromMinutes(2) };

    /// <summary>prismlauncher.exe: the packaged copy when installed (L6a), else one installed the normal way (winget or
    /// its installer), or null.</summary>
    public static string? Exe
    {
        get
        {
            if (Install.Installed) return Install.PackagedPrism;  // ours only (setup downloads it), never another copy
            foreach (var root in new[]
            {
                Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Programs", "PrismLauncher"),
                Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "PrismLauncher"),
            })
            {
                var exe = Path.Combine(root, "prismlauncher.exe");
                if (File.Exists(exe)) return exe;
            }
            return null;
        }
    }

    /// <summary>Prism's data folder: for the packaged copy %LOCALAPPDATA%\ReadyPlayer2\prism (passed with --dir, so
    /// updating the program never touches the sign-in or worlds); next to the program for a portable copy; otherwise
    /// %APPDATA%\PrismLauncher.</summary>
    public static string? DataFolder => Exe is not { } exe ? null
        : Install.PackagedPrism != null ? Install.PackagedPrismData
        : File.Exists(Path.Combine(Path.GetDirectoryName(exe)!, "portable.txt")) ? Path.GetDirectoryName(exe)!
        : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "PrismLauncher");

    public static string? InstanceFolder => DataFolder is { } d ? Path.Combine(d, "instances", InstanceId) : null;

    /// <summary>The instance's game folder (worlds in saves\, mods in mods\).</summary>
    public static string? GameFolder => InstanceFolder is { } i ? Path.Combine(i, "minecraft") : null;

    /// <summary>Signed in to a Microsoft account in Prism (its accounts file lists one). This is also the sign that its
    /// first-start setup is done: prismlauncher.cfg cannot tell, Prism writes it the moment it opens (seen November 26,
    /// 2026, with a fresh --dir).</summary>
    public static bool SignedIn
    {
        get
        {
            try
            {
                return DataFolder is { } d && File.Exists(Path.Combine(d, "accounts.json"))
                    && JsonNode.Parse(File.ReadAllText(Path.Combine(d, "accounts.json")))?["accounts"] is JsonArray { Count: > 0 };
            }
            catch (Exception e) when (e is IOException or System.Text.Json.JsonException) { return false; }
        }
    }

    /// <summary>
    /// Makes or updates the instance. Returns null when it is ready, or what is wrong (for the player).
    /// </summary>
    public static async Task<string?> Prepare(Log log, bool shaders = false)
    {
        if (Exe == null) return Install.Installed ? "Prism Launcher is not downloaded yet: press MENU, then PLAY, and finish SETUP." : "Prism Launcher is not installed (winget install PrismLauncher.PrismLauncher).";
        if (!SignedIn)
        {
            // The packaged copy cannot be opened from the Start menu, so open it for the player (L6b will guide this).
            if (Install.PackagedPrism != null) Open();
            return "In Prism Launcher's window: finish its first-start setup if it shows one, sign in to your Microsoft "
                + "account (Accounts, top right), then press Play again.";
        }
        var modJar = Install.MinecraftMod;
        if (modJar == null) return Install.RepoRoot != null
            ? @"Our mod is not built yet (cd adapters\minecraft; .\gradlew build)."
            : "Our Minecraft mod is missing from the install; install Ready Player-2 again.";

        var instance = InstanceFolder!;
        var mods = Path.Combine(GameFolder!, "mods");
        Directory.CreateDirectory(mods);

        // instance.cfg: Prism's INI file. Our lines are rewritten each time; Prism adds its own (play time and so on).
        var cfgPath = Path.Combine(instance, "instance.cfg");
        var cfg = File.Exists(cfgPath) ? File.ReadAllLines(cfgPath).ToList() : ["[General]"];
        var ours = new Dictionary<string, string>
        {
            ["ConfigVersion"] = "1.2",
            ["InstanceType"] = "OneSix",
            ["name"] = "Ready Player-2",
            ["OverrideJavaArgs"] = "true",
            // The test client's setting (build.gradle): sampled files from the repository's cache folder.
            // Forward slashes: Prism's INI file reads a backslash as an escape (C:\ReadyPlayer2\cache became "C:eadyPlayer2ache").
            ["JvmArgs"] = $"-Dreadyplayer2.cache={Install.CacheFolder.Replace(Path.DirectorySeparatorChar, '/')}",
        };
        foreach (var (key, value) in ours)
        {
            var i = cfg.FindIndex(l => l.StartsWith(key + "=", StringComparison.Ordinal));
            if (i >= 0) cfg[i] = $"{key}={value}";
            else cfg.Add($"{key}={value}");
        }
        File.WriteAllLines(cfgPath, cfg);

        // mmc-pack.json: which components; Prism resolves their libraries (and LWJGL, Java 25) from its catalogue.
        var pack = new JsonObject
        {
            ["formatVersion"] = 1,
            ["components"] = new JsonArray(
                new JsonObject { ["uid"] = "net.minecraft", ["version"] = MinecraftVersion, ["important"] = true },
                new JsonObject { ["uid"] = "net.fabricmc.intermediary", ["version"] = MinecraftVersion, ["dependencyOnly"] = true },
                new JsonObject { ["uid"] = "net.fabricmc.fabric-loader", ["version"] = LoaderVersion }),
        };
        var packPath = Path.Combine(instance, "mmc-pack.json");
        if (!File.Exists(packPath) || !SameComponents(packPath, pack))
            File.WriteAllText(packPath, pack.ToJsonString(new System.Text.Json.JsonSerializerOptions { WriteIndented = true }));

        // Our mod: the newest build; older copies go.
        foreach (var old in Directory.GetFiles(mods, "readyplayer2-minecraft-*.jar"))
            if (!Path.GetFileName(old).Equals(Path.GetFileName(modJar), StringComparison.OrdinalIgnoreCase)) File.Delete(old);
        var target = Path.Combine(mods, Path.GetFileName(modJar));
        if (!File.Exists(target) || File.GetLastWriteTimeUtc(target) != File.GetLastWriteTimeUtc(modJar))
        {
            File.Copy(modJar, target, overwrite: true);
            log.Write($"Prism instance: our mod {Path.GetFileName(modJar)} copied in.");
        }

        foreach (var (file, url) in Downloads)
        {
            var path = Path.Combine(mods, file);
            if (File.Exists(path)) continue;
            log.Write($"Prism instance: downloading {file} ...");
            try
            {
                var expected = (await http.GetStringAsync(url + ".sha1")).Trim().Split(' ')[0].ToLowerInvariant();
                var bytes = await http.GetByteArrayAsync(url);
                var actual = Convert.ToHexStringLower(SHA1.HashData(bytes));
                if (actual != expected) return $"The download of {file} did not match its checksum; try again.";
                await File.WriteAllBytesAsync(path, bytes);
            }
            catch (Exception e) when (e is HttpRequestException or TaskCanceledException or IOException)
            {
                return $"Could not download {file}: {e.Message}";
            }
        }
        return await SetShaders(log, shaders);
    }

    // Prism itself (launcher 0.8.0): downloaded from Prism's own GitHub release on the player's PC by setup, never
    // shipped in our installer, so Ready Player-2 never hands out Prism's Microsoft sign-in key (owner, November 28,
    // 2026, before making the repository public). The official portable build, checked against its SHA-256.
    private const string PrismZipUrl = "https://github.com/PrismLauncher/PrismLauncher/releases/download/11.1.1/PrismLauncher-Windows-MSVC-Portable-11.1.1.zip";
    private const string PrismZipSha256 = "ab35a770fb06d89d2ccc098079db5db329fb4e68f42b72babd8b095efde3d2d7";

    /// <summary>Downloads and unpacks Prism Launcher into Install.PrismToolFolder (installed setup only).</summary>
    public static async Task Download(Log log, Action<string> status)
    {
        var downloads = Directory.CreateDirectory(Path.Combine(Install.UserFolder, "downloads")).FullName;
        var zip = Path.Combine(downloads, Path.GetFileName(new Uri(PrismZipUrl).LocalPath));
        if (!File.Exists(zip) || Sha256(zip) != PrismZipSha256)
        {
            status("downloading Prism Launcher 11.1.1 from its GitHub page (about 20 MB)");
            var bytes = await http.GetByteArrayAsync(PrismZipUrl);
            if (Convert.ToHexStringLower(SHA256.HashData(bytes)) != PrismZipSha256)
                throw new InvalidOperationException("Prism Launcher's download did not match its checksum; try again.");
            await File.WriteAllBytesAsync(zip, bytes);
        }
        status("unpacking Prism Launcher");
        var target = Install.PrismToolFolder;
        await Task.Run(() =>
        {
            if (Directory.Exists(target)) Directory.Delete(target, recursive: true);
            System.IO.Compression.ZipFile.ExtractToDirectory(zip, target);
            // A zip holding one folder: move its contents up.
            if (Directory.GetFiles(target).Length == 0 && Directory.GetDirectories(target) is [var only])
            {
                foreach (var entry in Directory.GetFileSystemEntries(only))
                    Directory.Move(entry, Path.Combine(target, Path.GetFileName(entry)));
                Directory.Delete(only);
            }
            // Not portable: we pass --dir %LOCALAPPDATA%\ReadyPlayer2\prism, so its data never sits next to the program.
            File.Delete(Path.Combine(target, "portable.txt"));
        });
        if (!File.Exists(Path.Combine(target, "prismlauncher.exe"))) throw new InvalidOperationException("prismlauncher.exe was not in Prism's download");
        log.Write($"Setup: Prism Launcher 11.1.1 downloaded into {target}.");
    }

    private static string Sha256(string path) { using var s = File.OpenRead(path); return Convert.ToHexStringLower(SHA256.HashData(s)); }

    // Shaders (DECIDED, owner, November 28, 2026): off by default; the launcher's Settings switch turns them on, and then
    // they are on at every start. Complementary Reimagined allows personal use only, so it is never shipped: it is
    // downloaded from Modrinth onto the player's PC when first switched on, checked against Modrinth's SHA-1.
    private const string ShaderPack = "ComplementaryReimagined_r5.10.zip";
    private const string ShaderPackUrl = "https://cdn.modrinth.com/data/HVnmMxH1/versions/RKfUB9VC/ComplementaryReimagined_r5.10.zip";
    private const string ShaderPackSha1 = "ce5f303920c12f858c6b4c27a521fe7a1ba70aea";

    /// <summary>Writes Iris's switch (config\iris.properties) from the launcher's setting, downloading the pack first
    /// when shaders are on and it is missing. Null, or what went wrong.</summary>
    private static async Task<string?> SetShaders(Log log, bool on)
    {
        var game = GameFolder!;
        if (on)
        {
            var pack = Path.Combine(game, "shaderpacks", ShaderPack);
            if (!File.Exists(pack))
            {
                log.Write($"Prism instance: downloading the shader pack {ShaderPack} from Modrinth ...");
                try
                {
                    var bytes = await http.GetByteArrayAsync(ShaderPackUrl);
                    if (Convert.ToHexStringLower(SHA1.HashData(bytes)) != ShaderPackSha1)
                        return "The shader pack's download did not match its checksum; try again, or switch shaders off in Settings.";
                    Directory.CreateDirectory(Path.GetDirectoryName(pack)!);
                    await File.WriteAllBytesAsync(pack, bytes);
                }
                catch (Exception e) when (e is HttpRequestException or TaskCanceledException or IOException)
                {
                    return $"Could not download the shader pack: {e.Message}. Switch shaders off in Settings to play without them.";
                }
            }
        }
        var cfg = Path.Combine(game, "config", "iris.properties");
        var lines = File.Exists(cfg) ? File.ReadAllLines(cfg).ToList() : ["#This file stores configuration options for Iris, such as the currently active shaderpack"];
        void Put(string key, string value)
        {
            var i = lines.FindIndex(l => l.StartsWith(key + "=", StringComparison.Ordinal));
            if (i >= 0) lines[i] = $"{key}={value}";
            else lines.Add($"{key}={value}");
        }
        Put("enableShaders", on ? "true" : "false");
        if (on) Put("shaderPack", ShaderPack);
        Directory.CreateDirectory(Path.GetDirectoryName(cfg)!);
        File.WriteAllLines(cfg, lines);
        log.Write($"Prism instance: shaders {(on ? $"on ({ShaderPack})" : "off")} (launcher Settings).");
        return null;
    }

    /// <summary>Starts the instance: into a world folder, a session's world ("ip:port"), or the title screen.</summary>
    public static Process Launch(string? world, string? join)
    {
        var args = new List<string> { "--launch", InstanceId };
        if (join is { Length: > 0 }) args.AddRange(["--server", join]);
        else if (world is { Length: > 0 }) args.AddRange(["--world", world]);
        return Start(args);
    }

    /// <summary>Opens Prism's own window (the packaged copy's first-start setup and Microsoft sign-in).</summary>
    public static void Open() => Start(["--show-window"]);

    private static Process Start(List<string> args)
    {
        var info = new ProcessStartInfo(Exe!) { UseShellExecute = false };
        if (Install.PackagedPrism != null) { info.ArgumentList.Add("--dir"); info.ArgumentList.Add(Install.PackagedPrismData); }
        foreach (var a in args) info.ArgumentList.Add(a);
        return Process.Start(info)!;
    }

    private static bool SameComponents(string path, JsonObject pack)
    {
        try
        {
            var have = (JsonNode.Parse(File.ReadAllText(path))?["components"] as JsonArray ?? [])
                .Select(c => $"{c?["uid"]}={c?["version"]}").ToHashSet();
            return (pack["components"] as JsonArray)!.All(c => have.Contains($"{c?["uid"]}={c?["version"]}"));
        }
        catch (Exception e) when (e is IOException or System.Text.Json.JsonException) { return false; }
    }
}
