// Minecraft's own files for the importer (launcher step L6b-2): the game file, its libraries and Mojang's Java, downloaded
// from Mojang's servers on the player's PC, each checked against the SHA-1 Mojang publishes, the way every Minecraft
// launcher (Prism too) gets them. Nothing is shipped. Why not Prism's copies: Prism downloads them only when Minecraft
// first starts, and setup runs before that.
// Layout: %LOCALAPPDATA%\ReadyPlayer2\minecraft-files, like Mojang's .minecraft (versions\<v>\<v>.jar and .json,
// libraries\...), which the importer reads (MinecraftFiles.cs there), and runtime\<component>\bin\java.exe (the same Java
// 25 Prism uses; it has the compiler module the importer's model tool needs). Addresses checked November 26, 2026.

using System.Security.Cryptography;
using System.Text.Json.Nodes;

namespace ReadyPlayer2.Launcher;

static class MojangFiles
{
    private const string VersionManifest = "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json";
    private const string JavaRuntimes = "https://launchermeta.mojang.com/v1/products/java-runtime/2ec0cc96c44e5a76b9c8b7c39df7210883d12871/all.json";
    private static readonly HttpClient http = new() { Timeout = TimeSpan.FromMinutes(5) };

    public static string Folder => Path.Combine(Install.UserFolder, "minecraft-files");
    public static string GameFile(string version) => Path.Combine(Folder, "versions", version, version + ".jar");

    /// <summary>java.exe of the downloaded runtime, or null.</summary>
    public static string? Java => Directory.Exists(Path.Combine(Folder, "runtime"))
        ? Directory.GetFiles(Path.Combine(Folder, "runtime"), "java.exe", SearchOption.AllDirectories).FirstOrDefault()
        : null;

    public static bool Ready(string version) => File.Exists(GameFile(version)) && Java != null
        && File.Exists(Path.Combine(Folder, "versions", version, ".complete"));

    /// <summary>Downloads what is missing; <paramref name="status"/> gets progress in a few words.</summary>
    public static async Task Get(string version, Action<string> status)
    {
        status("asking Mojang for Minecraft " + version);
        var manifest = JsonNode.Parse(await http.GetStringAsync(VersionManifest))!;
        var entry = manifest["versions"]!.AsArray().FirstOrDefault(v => v?["id"]?.GetValue<string>() == version)
            ?? throw new InvalidOperationException($"Mojang does not list Minecraft {version}");
        var versionDir = Directory.CreateDirectory(Path.Combine(Folder, "versions", version)).FullName;
        var jsonBytes = await Fetch(entry["url"]!.GetValue<string>(), entry["sha1"]!.GetValue<string>());
        await File.WriteAllBytesAsync(Path.Combine(versionDir, version + ".json"), jsonBytes);
        var json = JsonNode.Parse(jsonBytes)!;

        // The game file, then the libraries Windows uses.
        var jobs = new List<(string Url, string Sha1, long Size, string Path)>();
        var client = json["downloads"]!["client"]!;
        jobs.Add((client["url"]!.GetValue<string>(), client["sha1"]!.GetValue<string>(), client["size"]!.GetValue<long>(), GameFile(version)));
        foreach (var lib in json["libraries"]!.AsArray())
        {
            if (lib?["rules"] is JsonArray rules && !Allowed(rules)) continue;
            if (lib?["downloads"]?["artifact"] is not { } a || a["path"] is null) continue;
            jobs.Add((a["url"]!.GetValue<string>(), a["sha1"]!.GetValue<string>(), a["size"]!.GetValue<long>(),
                Path.Combine(Folder, "libraries", a["path"]!.GetValue<string>().Replace('/', Path.DirectorySeparatorChar))));
        }

        // Mojang's Java for this version.
        var component = json["javaVersion"]?["component"]?.GetValue<string>() ?? "java-runtime-epsilon";
        var runtimes = JsonNode.Parse(await http.GetStringAsync(JavaRuntimes))!;
        var runtime = runtimes["windows-x64"]?[component]?.AsArray().FirstOrDefault()
            ?? throw new InvalidOperationException($"Mojang has no {component} Java for Windows");
        var runtimeManifest = runtime["manifest"]!;
        var files = JsonNode.Parse(await Fetch(runtimeManifest["url"]!.GetValue<string>(), runtimeManifest["sha1"]!.GetValue<string>()))!["files"]!.AsObject();
        var runtimeDir = Path.Combine(Folder, "runtime", component);
        foreach (var (name, file) in files)
        {
            if (file?["type"]?.GetValue<string>() != "file" || file["downloads"]?["raw"] is not { } raw) continue;
            jobs.Add((raw["url"]!.GetValue<string>(), raw["sha1"]!.GetValue<string>(), raw["size"]!.GetValue<long>(),
                Path.Combine(runtimeDir, name.Replace('/', Path.DirectorySeparatorChar))));
        }

        var todo = jobs.Where(j => !(File.Exists(j.Path) && new FileInfo(j.Path).Length == j.Size)).ToList();
        long total = todo.Sum(j => j.Size), done = 0;
        var shown = DateTime.MinValue;
        using var gate = new SemaphoreSlim(8);
        await Task.WhenAll(todo.Select(async j =>
        {
            await gate.WaitAsync();
            try
            {
                var bytes = await Fetch(j.Url, j.Sha1);
                Directory.CreateDirectory(Path.GetDirectoryName(j.Path)!);
                await File.WriteAllBytesAsync(j.Path, bytes);
                var now = Interlocked.Add(ref done, j.Size);
                lock (gate)
                    if (DateTime.Now - shown > TimeSpan.FromSeconds(1))
                    {
                        shown = DateTime.Now;
                        status($"downloading Minecraft {version} and its Java from Mojang: {now >> 20} of {total >> 20} MB");
                    }
            }
            finally { gate.Release(); }
        }));
        await File.WriteAllTextAsync(Path.Combine(versionDir, ".complete"), DateTime.Now.ToString("O"));
    }

    private static async Task<byte[]> Fetch(string url, string sha1)
    {
        var bytes = await http.GetByteArrayAsync(url);
        if (!Convert.ToHexStringLower(SHA1.HashData(bytes)).Equals(sha1, StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException($"a download from Mojang did not match its checksum ({Path.GetFileName(new Uri(url).LocalPath)}); try again");
        return bytes;
    }

    /// <summary>Mojang's library rules: the last rule that applies to Windows decides.</summary>
    private static bool Allowed(JsonArray rules)
    {
        var allowed = false;
        foreach (var rule in rules)
        {
            var os = rule?["os"]?["name"]?.GetValue<string>();
            if (os == null || os == "windows") allowed = rule?["action"]?.GetValue<string>() == "allow";
        }
        return allowed;
    }
}
