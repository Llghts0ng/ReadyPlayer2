// Finds the player's Minecraft game file and its libraries (launcher L6b-2). Two layouts:
// - Mojang's launcher (.minecraft): versions\<v>\<v>.jar and <v>.json, libraries\<path from the json>.
// - Prism Launcher's data folder (what players use, launcher L4a): libraries\com\mojang\minecraft\<v>\minecraft-<v>-client.jar,
//   its description in meta\net.minecraft\<v>.json (libraries named by Maven coordinates, no "path"), and LWJGL in its own
//   description, meta\org.lwjgl3\<v>.json (seen in Prism 11.1.1, November 26, 2026).
// The class path is what ModelDump.java needs to load Minecraft's own model code; the jar alone is enough for textures.

using System.Text.Json.Nodes;

namespace ReadyPlayer2.Importer;

static class MinecraftFiles
{
	/// <summary>The newest Minecraft with a game file: its version, the game file and the class path (game file first).</summary>
	public static (string? Version, string? Jar, string? ClassPath) Find(string folder)
	{
		if (Directory.Exists(Path.Combine(folder, "meta", "net.minecraft"))) return FindPrism(folder);
		var versions = Path.Combine(folder, "versions");
		var jar = Directory.Exists(versions)
			? Directory.GetFiles(versions, "*.jar", SearchOption.AllDirectories).OrderByDescending(File.GetLastWriteTimeUtc).FirstOrDefault()
			: null;
		if (jar == null) return (null, null, null);
		var parts = new List<string> { jar };
		var json = JsonNode.Parse(File.ReadAllText(Path.ChangeExtension(jar, ".json")))!;
		foreach (var lib in json["libraries"]!.AsArray())
		{
			if (lib?["rules"] is JsonArray rules && !Allowed(rules)) continue;
			var path = lib?["downloads"]?["artifact"]?["path"]?.GetValue<string>();
			if (path != null) AddLibrary(parts, Path.Combine(folder, "libraries", path.Replace('/', Path.DirectorySeparatorChar)), path);
		}
		return (Path.GetFileNameWithoutExtension(jar), jar, string.Join(Path.PathSeparator, parts));
	}

	static (string?, string?, string?) FindPrism(string folder)
	{
		var meta = Path.Combine(folder, "meta", "net.minecraft");
		foreach (var description in Directory.GetFiles(meta, "*.json").Where(f => Path.GetFileName(f) != "index.json").OrderByDescending(File.GetLastWriteTimeUtc))
		{
			var json = JsonNode.Parse(File.ReadAllText(description))!;
			var version = json["version"]?.GetValue<string>() ?? Path.GetFileNameWithoutExtension(description);
			var main = json["mainJar"]?["name"]?.GetValue<string>();
			var jar = main != null ? Path.Combine(folder, "libraries", MavenPath(main)) : null;
			if (jar == null || !File.Exists(jar)) continue;
			var parts = new List<string> { jar };
			AddPrismLibraries(folder, json, parts);
			// LWJGL is its own component: the version Minecraft asks for, else the newest one there.
			var lwjgl = json["requires"]?.AsArray().FirstOrDefault(r => r?["uid"]?.GetValue<string>() == "org.lwjgl3");
			var wanted = lwjgl?["equals"]?.GetValue<string>() ?? lwjgl?["suggests"]?.GetValue<string>();
			var lwjglFolder = Path.Combine(folder, "meta", "org.lwjgl3");
			var lwjglFile = wanted != null && File.Exists(Path.Combine(lwjglFolder, wanted + ".json")) ? Path.Combine(lwjglFolder, wanted + ".json")
				: Directory.Exists(lwjglFolder) ? Directory.GetFiles(lwjglFolder, "*.json").Where(f => Path.GetFileName(f) != "index.json").OrderByDescending(File.GetLastWriteTimeUtc).FirstOrDefault()
				: null;
			if (lwjglFile != null) AddPrismLibraries(folder, JsonNode.Parse(File.ReadAllText(lwjglFile))!, parts);
			return (version, jar, string.Join(Path.PathSeparator, parts));
		}
		return (null, null, null);
	}

	static void AddPrismLibraries(string folder, JsonNode json, List<string> parts)
	{
		foreach (var lib in json["libraries"]?.AsArray() ?? [])
		{
			if (lib?["rules"] is JsonArray rules && !Allowed(rules)) continue;
			if (lib?["natives"] != null) continue;  // native code for the game window; not needed to read models
			if (lib?["name"]?.GetValue<string>() is not { } name || name.Contains(":natives-")) continue;
			var path = MavenPath(name);
			AddLibrary(parts, Path.Combine(folder, "libraries", path), path.Replace(Path.DirectorySeparatorChar, '/'));
		}
	}

	/// <summary>"group:artifact:version[:classifier]" to group\as\folders\artifact\version\artifact-version[-classifier].jar.</summary>
	static string MavenPath(string name)
	{
		var p = name.Split(':');
		var file = $"{p[1]}-{p[2]}{(p.Length > 3 ? "-" + p[3] : "")}.jar";
		return Path.Combine([.. p[0].Split('.'), p[1], p[2], file]);
	}

	static void AddLibrary(List<string> parts, string file, string shown)
	{
		if (File.Exists(file)) { if (!parts.Contains(file)) parts.Add(file); }
		else Console.WriteLine($"  library missing: {shown}");
	}

	static bool Allowed(JsonArray rules)
	{
		bool allowed = false;
		foreach (var rule in rules)
		{
			var os = rule?["os"]?["name"]?.GetValue<string>();
			if (os == null || os == "windows" || os == "windows-x86_64") allowed = rule?["action"]?.GetValue<string>() == "allow";
		}
		return allowed;
	}
}
