// The characters the launcher offers (launcher step L2a; launcher plan, "What the player sees", item 2; master design
// 4.4 item 1e). Each game stores its characters its own way (protocol/launcher-adapter.md, "Characters"):
//
// - Skyrim: a Dragonborn is every save with the same character id. Skyrim writes the id into each save's file name
//   ("Save12_5D955263_1_<name in hex>_<place>_..."); the newest save is the one Play continues. Name, level and place come
//   from the save's header and its picture from the screenshot Skyrim keeps in the save (the player's own files, read at
//   runtime only; nothing is copied). Header layout: UESP, "Skyrim Mod:Save File Format" (UNVERIFIED for every version;
//   checked against this PC's saves).
// - Minecraft: one Steve per Minecraft account; his "saves" are worlds. Development: the test client's account and its
//   worlds in adapters/minecraft/run/saves (each world folder holds level.dat and, once played, icon.png).

using System.Globalization;
using System.Text;
using Avalonia;
using Avalonia.Media.Imaging;
using Avalonia.Platform;

namespace ReadyPlayer2.Launcher;

/// <summary>Where a character's game starts: a Skyrim save file, or a Minecraft world folder name.</summary>
sealed record CharacterSave(string Name, string Detail, DateTime LastPlayed, string Start, Bitmap? Picture);

sealed record Character(string Game, string Id, string Name, string Detail, DateTime LastPlayed,
    IReadOnlyList<CharacterSave> Saves, Bitmap? Picture);

static class Characters
{
    /// <summary>Launcher L4b-4: Steve's hidden visitor character, made by our Skyrim plugin for his visits to Skyrim
    /// (LauncherStart.cpp names him and saves him as VisitorSave). Never shown on the character screen.</summary>
    public const string VisitorName = "RP2 Visitor";
    public const string VisitorSave = "RP2_Visitor";

    public static string DocumentsSaves { get; } = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), "My Games", "Skyrim Special Edition", "Saves");

    /// <summary>Skyrim's saves: Documents', or a modlist profile's own (Modlist.cs; CSVO keeps them in its profile).</summary>
    public static string SkyrimSaves => Modlist.Folder is { } m ? Modlist.Saves(m) : DocumentsSaves;

    /// <summary>Launcher L4a: Steve's worlds are the Prism instance's (true) or the developer test client's.</summary>
    public static bool UsePrism { get; set; }

    public static string? MinecraftWorlds => UsePrism ? (Prism.GameFolder is { } g ? Path.Combine(g, "saves") : null) :
        Install.RepoRoot is { } root ? Path.Combine(root, "adapters", "minecraft", "run", "saves") : null;

    /// <summary>Every character on this PC, newest first within each game.</summary>
    public static List<Character> FindAll(Log log)
    {
        var all = new List<Character>();
        try { all.AddRange(FindDragonborns(log)); }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException) { log.Write($"Could not read Skyrim's saves: {e.Message}"); }
        try { if (FindSteve() is { } steve) all.Add(steve); }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException) { log.Write($"Could not read Minecraft's worlds: {e.Message}"); }
        return all;
    }

    // ---- Skyrim ----

    private static IEnumerable<Character> FindDragonborns(Log log)
    {
        if (!Directory.Exists(SkyrimSaves)) return [];
        var byCharacter = new Dictionary<string, List<FileInfo>>();
        foreach (var file in new DirectoryInfo(SkyrimSaves).GetFiles("*.ess"))
        {
            var parts = file.Name.Split('_');
            if (parts.Length < 4 || parts[1].Length != 8) continue;  // not a save named by Skyrim
            // The id alone is not unique on every PC (saves from some setups carry 00000000), so the name goes with it.
            var key = $"{parts[1]}_{parts[3]}";
            if (!byCharacter.TryGetValue(key, out var list)) byCharacter[key] = list = [];
            list.Add(file);
        }
        var found = new List<Character>();
        foreach (var (key, files) in byCharacter)
        {
            files.Sort((a, b) => b.LastWriteTime.CompareTo(a.LastWriteTime));
            var saves = new List<CharacterSave>();
            SaveHeader? newest = null;
            foreach (var file in files)
            {
                var header = SaveHeader.Read(file.FullName, withPicture: true);
                if (header == null) continue;
                newest ??= header;
                saves.Add(new CharacterSave(header.Location.ToUpperInvariant(), $"LEVEL {header.Level}, {Day(file.LastWriteTime)}",
                    file.LastWriteTime, Path.GetFileNameWithoutExtension(file.Name), header.Picture));
            }
            if (newest == null) { log.Write($"No readable save for the Skyrim character {key}."); continue; }
            // Launcher L4b-4: Steve's hidden visitor character (our plugin names him) is never offered as a Dragonborn.
            if (newest.Name == VisitorName) continue;
            found.Add(new Character("skyrim", key, newest.Name, $"LEVEL {newest.Level}, {newest.Location.ToUpperInvariant()}",
                saves[0].LastPlayed, saves, newest.Picture));
        }
        return found.OrderByDescending(c => c.LastPlayed);
    }

    private sealed record SaveHeader(string Name, uint Level, string Location, Bitmap? Picture)
    {
        public static SaveHeader? Read(string path, bool withPicture)
        {
            try
            {
                using var stream = File.OpenRead(path);
                using var r = new BinaryReader(stream, Encoding.Latin1);
                if (Encoding.ASCII.GetString(r.ReadBytes(13)) != "TESV_SAVEGAME") return null;
                r.ReadUInt32();                      // header size
                var version = r.ReadUInt32();
                r.ReadUInt32();                      // save number
                var name = Text(r);
                var level = r.ReadUInt32();
                var location = Text(r);
                Text(r);                             // time played
                Text(r);                             // race (editor id)
                r.ReadUInt16();                      // sex
                r.ReadSingle(); r.ReadSingle();      // experience, experience for the next level
                r.ReadInt64();                       // when saved (FILETIME)
                var width = r.ReadUInt32();
                var height = r.ReadUInt32();
                if (version >= 12) r.ReadUInt16();   // compression of the rest of the file
                Bitmap? picture = null;
                // Special Edition saves (version 12) keep the screenshot as RGBA; older ones as RGB.
                if (withPicture && version >= 12 && width is > 0 and <= 2048 && height is > 0 and <= 2048)
                    picture = ToBitmap(r.ReadBytes((int)(width * height * 4)), (int)width, (int)height);
                return new SaveHeader(name, level, location, picture);
            }
            catch (Exception e) when (e is IOException or EndOfStreamException or UnauthorizedAccessException) { return null; }
        }

        private static string Text(BinaryReader r) => Encoding.Latin1.GetString(r.ReadBytes(r.ReadUInt16()));

        private static Bitmap? ToBitmap(byte[] rgba, int width, int height)
        {
            if (rgba.Length != width * height * 4) return null;
            for (var i = 3; i < rgba.Length; i += 4) rgba[i] = 255;  // Skyrim leaves alpha at 0
            var bitmap = new WriteableBitmap(new PixelSize(width, height), new Vector(96, 96), PixelFormat.Rgba8888, AlphaFormat.Opaque);
            using (var buffer = bitmap.Lock())
                for (var y = 0; y < height; y++)
                    System.Runtime.InteropServices.Marshal.Copy(rgba, y * width * 4, buffer.Address + y * buffer.RowBytes, width * 4);
            return bitmap;
        }
    }

    // ---- Minecraft ----

    private static Character? FindSteve()
    {
        var folder = MinecraftWorlds;
        var worlds = new List<CharacterSave>();
        Bitmap? picture = null;
        if (folder != null && Directory.Exists(folder))
        {
            foreach (var dir in new DirectoryInfo(folder).GetDirectories())
            {
                var level = new FileInfo(Path.Combine(dir.FullName, "level.dat"));
                if (!level.Exists) continue;
                worlds.Add(new CharacterSave(dir.Name.ToUpperInvariant(),
                    $"LAST PLAYED {Day(level.LastWriteTime)}",
                    level.LastWriteTime, dir.Name, WorldIcon(Path.Combine(dir.FullName, "icon.png"))));
            }
            worlds.Sort((a, b) => b.LastPlayed.CompareTo(a.LastPlayed));
            if (worlds.Count > 0) picture = worlds[0].Picture;
        }
        // The test client's offline account, or (L4a) Prism's signed-in account: one Steve per Minecraft account (O24).
        return new Character("minecraft", "test-client", "STEVE",
            worlds.Count == 1 ? "1 WORLD" : $"{worlds.Count} WORLDS",
            worlds.Count > 0 ? worlds[0].LastPlayed : DateTime.MinValue, worlds, picture);
    }

    public static string Day(DateTime when) => when.ToString("MMM d", CultureInfo.InvariantCulture).ToUpperInvariant();

    private static Bitmap? WorldIcon(string path)
    {
        try { return File.Exists(path) ? new Bitmap(path) : null; }
        catch (Exception e) when (e is IOException or ArgumentException) { return null; }
    }
}
