// Ready Player-2 importer: samples Skyrim shouts (data and sounds) from the player's own install
// into the private local cache (master design 4.10). Read-only toward the game folder.
//
// Usage: ReadyPlayer2.Importer [--skyrim <Skyrim folder>] [--cache <cache folder>] [--ffmpeg <ffmpeg.exe>] [--save <save.ess>]
//        [--java <java.exe>] [--minecraft <.minecraft or Prism data folder>] [--play-copy <Skyrim copy>] [--only body|steve|blocks]
// Without --save, the newest save in Documents/My Games/Skyrim Special Edition/Saves picks the character.
// Defaults come from importer/game-paths.local.json and the repository's cache/ folder; in the player package from
// %LOCALAPPDATA%\ReadyPlayer2 (game-paths.json and cache\) and the packaged FFmpeg (launcher L6a).

using System.Diagnostics;
using System.Text.Json;
using System.Text.Json.Nodes;
using Mutagen.Bethesda;
using Mutagen.Bethesda.Archives;
using Mutagen.Bethesda.Environments;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Plugins.Cache;
using Mutagen.Bethesda.Plugins.Records;
using Mutagen.Bethesda.Skyrim;

namespace ReadyPlayer2.Importer;

public static class Program
{
    const string SoundNamespace = "rp2skyrim";
    const int ResourcePackFormat = 97; // Minecraft 26.3 resource pack format

    public static int Main(string[] args)
    {
        var options = Options.Parse(args);
        Console.WriteLine($"Skyrim: {options.SkyrimFolder}");
        Console.WriteLine($"Cache:  {options.CacheFolder}");

        // Step 5d-4: only Steve, from the Minecraft install (--only steve); Skyrim is not needed.
        if (options.Only == "steve") return MinecraftModelSampler.Build(options);

        var dataFolder = Path.Combine(options.SkyrimFolder, "Data");
        using var env = GameEnvironment.Typical.Builder<ISkyrimMod, ISkyrimModGetter>(GameRelease.SkyrimSE)
            .WithTargetDataFolder(dataFolder)
            .Build();
        var links = env.LinkCache;
        Console.WriteLine($"Load order: {env.LoadOrder.Count} plugins");

        // Step 5d: only the Dragonborn's body (--only body [--weight 0..100]).
        if (options.Only == "body")
        {
            var who = PlayerCharacter.Read(options.SavePath, links);
            if (who == null) { Console.WriteLine("Body: no Skyrim save found to read the character from."); return 1; }
            return BodySampler.Build(env, links, dataFolder, who, options.CacheFolder, options.Weight);
        }

        if (options.Only == "blocks") return BuildBlocks(options, links) ? 0 : 1;

        var sounds = new SoundSampler(dataFolder, options, SoundNamespace);
        var voiceLines = VoiceLines.Find(env, links);
        var shoutsOut = Path.Combine(options.CacheFolder, "skyrim", "shouts");
        Directory.CreateDirectory(shoutsOut);

        int count = 0;
        foreach (var shout in env.LoadOrder.PriorityOrder.Shout().WinningOverrides())
        {
            if (string.IsNullOrEmpty(shout.EditorID)) continue;
            var json = DescribeShout(shout, links, sounds);
            json["voice"] = voiceLines.Sample(shout, sounds);
            File.WriteAllText(Path.Combine(shoutsOut, shout.EditorID.ToLowerInvariant() + ".json"),
                json.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
            count++;
        }
        // Game settings that control shouts (for example how long each word takes to charge).
        var settings = new JsonObject();
        foreach (var gmst in env.LoadOrder.PriorityOrder.GameSetting().WinningOverrides())
        {
            if (gmst.EditorID == null || !gmst.EditorID.Contains("Shout", StringComparison.OrdinalIgnoreCase)) continue;
            settings[gmst.EditorID] = gmst switch
            {
                IGameSettingFloatGetter f => f.Data,
                IGameSettingIntGetter i => i.Data,
                IGameSettingBoolGetter b => b.Data,
                _ => null,
            };
        }
        File.WriteAllText(Path.Combine(options.CacheFolder, "skyrim", "shout_settings.json"),
            settings.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));

        // The player's own character (from their newest save, or --save), so the avatar uses its voice.
        var character = PlayerCharacter.Read(options.SavePath, links);
        if (character != null)
        {
            File.WriteAllText(Path.Combine(options.CacheFolder, "skyrim", "character.json"),
                character.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
            Console.WriteLine($"Character: {character["name"]}, {character["sex"]} {character["race"]}, voice {character["voice_type"]} ({character["save_file"]}).");
        }

        sounds.WriteResourcePack(ResourcePackFormat);

        BuildBlocks(options, links);
        Console.WriteLine($"Sampled {count} shouts and {sounds.EventCount} sound events ({sounds.FileCount} files).");
        return 0;
    }

    // Steve-block test, the holding cell and the Minecraft space with its terrain boxes (step 5d-7a): our own plugin
    // ReadyPlayer2.esl, written into the Skyrim test copy. Alone: --only blocks.
    static bool BuildBlocks(Options options, ILinkCache links)
    {
        if (options.MinecraftFolder == null || options.SkyrimPlayCopy == null)
        {
            Console.WriteLine("No Minecraft folder or Skyrim test copy configured; blocks skipped.");
            return false;
        }
        var jar = MinecraftFiles.Find(options.MinecraftFolder).Jar;  // .minecraft or Prism Launcher's data folder
        if (jar == null)
        {
            Console.WriteLine("No Minecraft game file found; blocks skipped.");
            return false;
        }
        HoldingCell.CheckMarker(links);
        MobStandIn.FindRaces(links);
        Console.WriteLine($"Blocks from {Path.GetFileName(jar)} into {options.SkyrimPlayCopy}");
        var written = BlockSampler.Build(jar, options.SkyrimPlayCopy);
        Console.WriteLine($"  wrote {written.Count} files, for example {written[0]} and {written[^1]}");
        LoadOrder.EnsureListed(BlockSampler.PluginName);
        return true;
    }

    /// One shout as game-neutral facts: words, spells, effects, sounds. No Minecraft numbers here;
    /// the Minecraft adapter translates them (master design 4.2).
    static JsonObject DescribeShout(IShoutGetter shout, ILinkCache links, SoundSampler sounds)
    {
        var words = new JsonArray();
        foreach (var entry in shout.WordsOfPower)
        {
            var word = entry.Word.TryResolve(links);
            var spell = entry.Spell.TryResolve(links);
            var effects = new JsonArray();
            if (spell != null)
            {
                foreach (var effect in spell.Effects)
                {
                    var mgef = effect.BaseEffect.TryResolve(links);
                    if (mgef == null) continue;
                    var soundEvents = new JsonObject();
                    foreach (var s in mgef.Sounds)
                    {
                        var id = sounds.Sample(s.Sound.TryResolve(links));
                        if (id != null) soundEvents[s.Type.ToString()] = id;
                    }
                    var projectile = mgef.Projectile.TryResolve(links);
                    effects.Add(new JsonObject
                    {
                        ["editor_id"] = mgef.EditorID,
                        ["archetype"] = mgef.Archetype.Type.ToString(),
                        ["actor_value"] = mgef.Archetype.ActorValue.ToString(),
                        ["magnitude"] = effect.Data?.Magnitude ?? 0,
                        ["area"] = effect.Data?.Area ?? 0,
                        ["duration"] = effect.Data?.Duration ?? 0,
                        // Skyrim applies an effect only when its conditions pass: both the spell's
                        // conditions for this effect and the magic effect's own. Adapters evaluate the
                        // functions they understand and skip the effect otherwise.
                        ["conditions"] = Conditions.Describe(effect.Conditions, links),
                        ["effect_conditions"] = Conditions.Describe(mgef.Conditions, links),
                        ["sounds"] = soundEvents,
                        ["projectile"] = projectile == null ? null : new JsonObject
                        {
                            ["editor_id"] = projectile.EditorID,
                            ["type"] = projectile.Type.ToString(),
                            ["speed"] = projectile.Speed,
                            ["range"] = projectile.Range,
                            ["cone_spread"] = projectile.ConeSpread,
                            ["sound"] = sounds.Sample(projectile.Sound.TryResolve(links)),
                        },
                    });
                }
            }
            words.Add(new JsonObject
            {
                ["editor_id"] = word?.EditorID,
                ["name"] = word?.Name?.String,
                ["translation"] = word?.Translation?.String,
                ["recovery_seconds"] = entry.RecoveryTime,
                ["spell"] = spell?.EditorID,
                ["charge_seconds"] = spell?.ChargeTime ?? 0,
                ["effects"] = effects,
            });
        }
        return new JsonObject
        {
            ["source"] = "skyrim_special_edition",
            ["editor_id"] = shout.EditorID,
            ["form_key"] = shout.FormKey.ToString(),
            ["name"] = shout.Name?.String,
            ["words"] = words,
        };
    }
}

/// Extracts the sound files a sound descriptor uses, converts them to mono Ogg Vorbis with FFmpeg,
/// and records a Minecraft sound event for each descriptor. Generic: works for any descriptor.
sealed class SoundSampler
{
    readonly Options options;
    readonly string ns;
    readonly string packRoot;
    readonly Dictionary<string, IArchiveFile> archiveFiles = new(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string, string?> sampledDescriptors = new();
    readonly JsonObject soundsJson = new();
    public int EventCount => soundsJson.Count;
    public int FileCount { get; private set; }

    public SoundSampler(string dataFolder, Options options, string ns)
    {
        this.options = options;
        this.ns = ns;
        packRoot = Path.Combine(options.CacheFolder, "minecraft", "resourcepack");
        // Index every file in the game's archives once. Later archives override earlier ones,
        // matching how the game resolves loose files.
        foreach (var archivePath in Archive.GetApplicableArchivePaths(GameRelease.SkyrimSE, dataFolder))
        {
            var reader = Archive.CreateReader(GameRelease.SkyrimSE, archivePath);
            foreach (var file in reader.Files) archiveFiles[Normalize(file.Path)] = file;
        }
        Console.WriteLine($"Indexed {archiveFiles.Count} files in the game archives.");
    }

    static string Normalize(string path) => path.Replace('/', '\\').TrimStart('\\').ToLowerInvariant();

    /// Returns the Minecraft sound event id for a sound descriptor, sampling its files on first use.
    public string? Sample(ISoundDescriptorGetter? descriptor)
    {
        if (descriptor?.EditorID == null) return null;
        if (sampledDescriptors.TryGetValue(descriptor.EditorID, out var existing)) return existing;

        string? id = SampleFiles(descriptor.EditorID.ToLowerInvariant(),
            descriptor.SoundFiles.Select(f => Normalize(f.DataRelativePath.Path)), descriptor.EditorID);
        sampledDescriptors[descriptor.EditorID] = id;
        return id;
    }

    /// Samples a set of game sound files as one Minecraft sound event (Minecraft picks one of them at
    /// random each time, like Skyrim does). Returns the event id, or null if no file was found.
    public string? SampleFiles(string eventName, IEnumerable<string> gamePaths, string owner)
    {
        var entries = new JsonArray();
        int index = 0;
        foreach (var key in gamePaths)
        {
            if (!archiveFiles.TryGetValue(key, out var file))
            {
                Console.WriteLine($"  missing sound file {key} for {owner}");
                continue;
            }
            string relative = $"skyrim/{eventName.Replace('.', '/')}/{index++}";
            string target = Path.Combine(packRoot, "assets", ns, "sounds", relative.Replace('/', Path.DirectorySeparatorChar) + ".ogg");
            if (!File.Exists(target)) ConvertToOgg(file, key, target);
            entries.Add(new JsonObject { ["name"] = $"{ns}:{relative}" });
            FileCount++;
        }
        if (entries.Count == 0) return null;
        soundsJson[eventName] = new JsonObject { ["sounds"] = entries };
        return $"{ns}:{eventName}";
    }

    /// Voice files for one dialogue line and voice type, found by Skyrim's file naming rule:
    /// sound\voice\<plugin>\<voice type>\<quest>_<topic>_<line form ID>_<response number>.fuz
    public IEnumerable<string> VoiceFiles(string plugin, string voiceType, uint formId)
    {
        string folder = $"sound\\voice\\{plugin.ToLowerInvariant()}\\{voiceType.ToLowerInvariant()}\\";
        string marker = $"_{formId:x8}_";
        voiceIndex ??= archiveFiles.Keys.Where(k => k.StartsWith("sound\\voice\\")).ToLookup(k => k[..(k.LastIndexOf('\\') + 1)]);
        return voiceIndex[folder].Where(k => k.Contains(marker)).OrderBy(k => k);
    }

    ILookup<string, string>? voiceIndex;

    void ConvertToOgg(IArchiveFile file, string gamePath, string target)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(target)!);
        string temp = Path.Combine(options.CacheFolder, "tmp");
        Directory.CreateDirectory(temp);
        string input = Path.Combine(temp, "input" + Path.GetExtension(gamePath));
        byte[] bytes = file.GetBytes();
        if (gamePath.EndsWith(".fuz")) bytes = Fuz.ExtractAudio(bytes);
        File.WriteAllBytes(input, bytes);

        // Mono so Minecraft can position the sound in 3D; Vorbis quality 6 keeps the original character.
        var psi = new ProcessStartInfo(options.FfmpegPath, ["-v", "error", "-y", "-i", input, "-ac", "1", "-c:a", "libvorbis", "-q:a", "6", target])
        {
            RedirectStandardError = true,
            UseShellExecute = false,
        };
        using var process = Process.Start(psi)!;
        string errors = process.StandardError.ReadToEnd();
        process.WaitForExit();
        if (process.ExitCode != 0) throw new InvalidOperationException($"FFmpeg failed on {gamePath}: {errors}");
    }

    public void WriteResourcePack(int packFormat)
    {
        Directory.CreateDirectory(Path.Combine(packRoot, "assets", ns));
        File.WriteAllText(Path.Combine(packRoot, "assets", ns, "sounds.json"),
            soundsJson.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
        var meta = new JsonObject
        {
            ["pack"] = new JsonObject
            {
                ["description"] = "Ready Player-2: sounds sampled from your own Skyrim install",
                ["min_format"] = packFormat,
                ["max_format"] = packFormat,
            },
        };
        File.WriteAllText(Path.Combine(packRoot, "pack.mcmeta"), meta.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
        var temp = Path.Combine(options.CacheFolder, "tmp");
        if (Directory.Exists(temp)) Directory.Delete(temp, true);
    }
}

/// Turns Skyrim conditions into plain JSON. Generic: every condition function is exported the same
/// way, by reading the function's parameters from Mutagen's typed condition data.
static class Conditions
{
    public static JsonArray Describe(IEnumerable<IConditionGetter> conditions, ILinkCache links)
    {
        var list = new JsonArray();
        foreach (var c in conditions)
        {
            var parameters = new JsonObject();
            foreach (var prop in c.Data.GetType().GetProperties())
            {
                if (prop.Name is "RunOnType" or "Reference" or "Unknown3" or "UseAliases" or "UsePackageData" or "Function" or "StaticRegistration") continue;
                object? value = prop.GetValue(c.Data);
                parameters[prop.Name] = value switch
                {
                    null => null,
                    IFormLinkGetter link when link.IsNull => null,
                    IFormLinkGetter link => links.TryResolveIdentifier(link.FormKey, link.Type, out var editorId) ? editorId : link.FormKey.ToString(),
                    _ when prop.PropertyType.GetProperty("Link")?.GetValue(value) is IFormLinkGetter inner =>
                        inner.IsNull ? null : links.TryResolveIdentifier(inner.FormKey, inner.Type, out var innerId) ? innerId : inner.FormKey.ToString(),
                    Enum e => e.ToString(),
                    bool or int or uint or float or double or short or ushort or byte => JsonValue.Create(Convert.ToDouble(value)),
                    _ => value.ToString(),
                };
                // Globals are game variables; record their starting value so adapters can evaluate them.
                if (prop.PropertyType.GetProperty("Link")?.GetValue(value) is IFormLinkGetter g && !g.IsNull
                    && links.TryResolve<IGlobalGetter>(g.FormKey, out var global))
                {
                    parameters[prop.Name + "Value"] = global switch
                    {
                        IGlobalFloatGetter gf => gf.Data,
                        IGlobalIntGetter gi => gi.Data,
                        IGlobalShortGetter gs => gs.Data,
                        _ => null,
                    };
                }
            }
            list.Add(new JsonObject
            {
                ["function"] = c.Data.GetType().Name.Replace("ConditionData", ""),
                ["run_on"] = c.Data.RunOnType.ToString(),
                ["operator"] = c.CompareOperator.ToString(),
                ["value"] = c is IConditionFloatGetter f ? f.ComparisonValue : null,
                ["or"] = c.Flags.HasFlag(Condition.Flag.OR),
                ["parameters"] = parameters,
            });
        }
        return list;
    }
}

/// Finds the spoken lines Skyrim plays when a player shouts. They are dialogue lines in the
/// VoicePowers quest, one topic per phase (start short, start long, end short, end long), and each
/// line names its shout with a GetEquippedShout condition. Generic: works for every shout.
sealed class VoiceLines
{
    readonly Dictionary<FormKey, Dictionary<string, IDialogResponsesGetter>> byShout = new();
    readonly List<string> playerVoiceTypes;

    VoiceLines(List<string> playerVoiceTypes) => this.playerVoiceTypes = playerVoiceTypes;

    public static VoiceLines Find(IGameEnvironment<ISkyrimMod, ISkyrimModGetter> env, ILinkCache links)
    {
        // The player's possible voices are listed in the VoicesPlayer form list.
        var voiceTypes = new List<string>();
        if (links.TryResolve<IFormListGetter>("VoicesPlayer", out var list))
        {
            foreach (var item in list.Items)
                if (links.TryResolveIdentifier(item.FormKey, out var id) && id != null) voiceTypes.Add(id);
        }
        var result = new VoiceLines(voiceTypes);
        foreach (var ctx in env.LoadOrder.PriorityOrder.DialogResponses().WinningContextOverrides(links))
        {
            if (ctx.Parent?.Record is not IDialogTopicGetter topic) continue;
            if (topic.Quest.TryResolve(links)?.EditorID != "VoicePowers") continue;
            string phase = topic.Subtype.ToString();
            if (!phase.StartsWith("VoicePower")) continue;
            foreach (var c in ctx.Record.Conditions)
            {
                if (c.Data is not IGetEquippedShoutConditionDataGetter equipped) continue;
                var shout = equipped.Shout.Link.FormKey;
                if (!result.byShout.TryGetValue(shout, out var phases)) result.byShout[shout] = phases = new();
                phases[phase] = ctx.Record;
            }
        }
        Console.WriteLine($"Found shout voice lines for {result.byShout.Count} shouts and {voiceTypes.Count} player voices.");
        return result;
    }

    /// { phase: { voice type: sound event id } } for one shout, sampling the voice files on the way.
    public JsonObject Sample(IShoutGetter shout, SoundSampler sounds)
    {
        var voice = new JsonObject();
        if (!byShout.TryGetValue(shout.FormKey, out var phases)) return voice;
        foreach (var (phase, line) in phases)
        {
            var perVoice = new JsonObject();
            foreach (var voiceType in playerVoiceTypes)
            {
                string eventName = $"voice.{shout.EditorID!.ToLowerInvariant()}.{phase.ToLowerInvariant()}.{voiceType.ToLowerInvariant()}";
                var files = sounds.VoiceFiles(line.FormKey.ModKey.FileName, voiceType, line.FormKey.ID);
                var id = sounds.SampleFiles(eventName, files, $"{shout.EditorID} {phase} {voiceType}");
                if (id != null) perVoice[voiceType] = id;
            }
            voice[phase] = perVoice;
        }
        return voice;
    }
}

/// Reads the player's character from a Skyrim save: only the save's header (name, level, race, sex),
/// never the rest, and never changes the file. No maintained library reads Special Edition saves, so
/// this follows the header layout documented on UESP (Skyrim Mod:Save File Format). The voice comes
/// from the race's default voice types in the game data, read with Mutagen.
static class PlayerCharacter
{
    public static JsonObject? Read(string? savePath, ILinkCache links)
    {
        string? path = savePath ?? NewestSave();
        if (path == null)
        {
            Console.WriteLine("No Skyrim save found; the avatar file's voice_type is used.");
            return null;
        }
        using var reader = new BinaryReader(File.OpenRead(path));
        if (new string(reader.ReadChars(13)) != "TESV_SAVEGAME") throw new InvalidDataException($"{path} is not a Skyrim save");
        reader.ReadUInt32(); // header size
        uint version = reader.ReadUInt32();
        reader.ReadUInt32(); // save number
        string name = WString(reader);
        uint level = reader.ReadUInt32();
        WString(reader); // location
        WString(reader); // in-game date
        string raceId = WString(reader);
        bool female = reader.ReadUInt16() == 1;

        string? voice = null;
        if (links.TryResolve<IRaceGetter>(raceId, out var race) && race.Voices != null)
        {
            var link = female ? race.Voices.Female : race.Voices.Male;
            if (links.TryResolveIdentifier(link.FormKey, link.Type, out var id)) voice = id;
        }
        return new JsonObject
        {
            ["source"] = "skyrim_special_edition",
            ["save_file"] = Path.GetFileName(path),
            ["save_format_version"] = version,
            ["name"] = name,
            ["level"] = level,
            ["race"] = raceId,
            ["sex"] = female ? "female" : "male",
            ["voice_type"] = voice,
        };
    }

    static string? NewestSave()
    {
        var folder = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
            "My Games", "Skyrim Special Edition", "Saves");
        if (!Directory.Exists(folder)) return null;
        return new DirectoryInfo(folder).GetFiles("*.ess").OrderByDescending(f => f.LastWriteTimeUtc).FirstOrDefault()?.FullName;
    }

    static string WString(BinaryReader reader)
    {
        int length = reader.ReadUInt16();
        return System.Text.Encoding.Latin1.GetString(reader.ReadBytes(length));
    }
}

/// Adds our plugin to Skyrim's load order list (shared by both Skyrim installs), after a backup.
/// Skyrim ignores listed plugins that a given install does not have.
static class LoadOrder
{
    public static void EnsureListed(string plugin)
    {
        var path = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Skyrim Special Edition", "Plugins.txt");
        var lines = File.Exists(path) ? File.ReadAllLines(path).ToList() : new List<string>();
        if (lines.Any(l => l.TrimStart('*').Equals(plugin, StringComparison.OrdinalIgnoreCase))) return;
        var backup = path + ".rp2-backup";
        if (File.Exists(path) && !File.Exists(backup)) File.Copy(path, backup);
        lines.Add("*" + plugin);
        File.WriteAllLines(path, lines);
        Console.WriteLine($"Added {plugin} to {path} (backup: {Path.GetFileName(backup)})");
    }
}

/// A .fuz voice file is a small header, lip-sync data, then xWMA audio.
static class Fuz
{
    public static byte[] ExtractAudio(byte[] fuz)
    {
        if (fuz.Length < 12 || fuz[0] != 'F' || fuz[1] != 'U' || fuz[2] != 'Z' || fuz[3] != 'E') return fuz;
        int lipSize = BitConverter.ToInt32(fuz, 8);
        return fuz[(12 + lipSize)..];
    }
}

sealed record Options(string SkyrimFolder, string CacheFolder, string FfmpegPath, string? SavePath, string? MinecraftFolder, string? SkyrimPlayCopy, string? Only = null, float Weight = 50, string? JavaPath = null)
{
    public static Options Parse(string[] args)
    {
        string? java = null;
        string? skyrim = null, cache = null, ffmpeg = null, save = null, only = null, minecraftArg = null, playCopyArg = null;
        float weight = 50;
        for (int i = 0; i + 1 < args.Length; i += 2)
        {
            switch (args[i])
            {
                case "--skyrim": skyrim = args[i + 1]; break;
                case "--cache": cache = args[i + 1]; break;
                case "--ffmpeg": ffmpeg = args[i + 1]; break;
                case "--save": save = args[i + 1]; break;
                case "--only": only = args[i + 1]; break;
                case "--java": java = args[i + 1]; break;
                case "--minecraft": minecraftArg = args[i + 1]; break;
                case "--play-copy": playCopyArg = args[i + 1]; break;
                case "--weight": weight = float.Parse(args[i + 1], System.Globalization.CultureInfo.InvariantCulture); break;
                default: throw new ArgumentException($"Unknown option {args[i]}");
            }
        }
        // Launcher L6a: in the player package (no project folder) the game paths, the cache and FFmpeg come from the
        // install: %LOCALAPPDATA%\ReadyPlayer2\game-paths.json (written by the launcher's setup, L6b), its cache folder,
        // and the packaged FFmpeg (app\tools\ffmpeg\bin, the importer being in app\importer).
        var user = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "ReadyPlayer2");
        var local = RepoRoot is { } repo ? Path.Combine(repo, "importer", "game-paths.local.json") : Path.Combine(user, "game-paths.json");
        var paths = File.Exists(local) ? JsonNode.Parse(File.ReadAllText(local)) : null;
        skyrim ??= paths?["skyrim_special_edition"]?.GetValue<string>();
        string? minecraft = minecraftArg ?? paths?["minecraft_java"]?.GetValue<string>();
        string? playCopy = playCopyArg ?? paths?["skyrim_play_copy"]?.GetValue<string>();
        if (skyrim == null) throw new ArgumentException($"Pass --skyrim or create {local}");
        var packagedFfmpeg = Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "..", "tools", "ffmpeg", "bin", "ffmpeg.exe"));
        ffmpeg ??= RepoRoot == null && File.Exists(packagedFfmpeg) ? packagedFfmpeg : "ffmpeg";
        return new Options(skyrim, cache ?? Path.Combine(RepoRoot ?? user, "cache"), ffmpeg, save, minecraft, playCopy, only, weight, java);
    }

    /// <summary>The project folder (development setup), or null in the player package.</summary>
    public static readonly string? RepoRoot = FindRepoRoot();

    static string? FindRepoRoot()
    {
        var dir = new DirectoryInfo(AppContext.BaseDirectory);
        while (dir != null && !File.Exists(Path.Combine(dir.FullName, "MASTER_DESIGN.md"))) dir = dir.Parent;
        return dir?.FullName;
    }
}
