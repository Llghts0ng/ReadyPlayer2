// The launcher's settings, a small JSON file in %LOCALAPPDATA%\ReadyPlayer2\settings.json (launcher plan, "How it is
// built"). It remembers the character picked on the character screen (step L2a), so the next Play offers it first.

using System.Text.Json;

namespace ReadyPlayer2.Launcher;

sealed class Settings
{
    /// <summary>The picked character's game, "skyrim" or "minecraft" (empty: none picked yet).</summary>
    public string CharacterGame { get; set; } = "";

    /// <summary>The picked character's id within its game (Characters.cs).</summary>
    public string CharacterId { get; set; } = "";

    /// <summary>The Dragonborn last picked, so the Skyrim circle opens on them (empty: the newest).</summary>
    public string SkyrimCharacter { get; set; } = "";

    /// <summary>The Dragonborn's save picked on the character screen (empty: their newest).</summary>
    public string SkyrimSave { get; set; } = "";

    /// <summary>The world folder Steve plays in, picked on his card (empty: his newest world).</summary>
    public string MinecraftWorld { get; set; } = "";

    /// <summary>Start Skyrim through Skyrim Together, with its local server (prototype 3).</summary>
    public bool SkyrimTogether { get; set; } = true;

    public static string Folder { get; } =
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "ReadyPlayer2");
    private static string FilePath => Path.Combine(Folder, "settings.json");
    private static readonly JsonSerializerOptions Json = new() { WriteIndented = true };

    public static Settings Load()
    {
        try
        {
            if (File.Exists(FilePath))
                return JsonSerializer.Deserialize<Settings>(File.ReadAllText(FilePath)) ?? new Settings();
        }
        catch (Exception e) when (e is IOException or JsonException) { }
        return new Settings();
    }

    public void Save()
    {
        Directory.CreateDirectory(Folder);
        File.WriteAllText(FilePath, JsonSerializer.Serialize(this, Json));
    }
}
