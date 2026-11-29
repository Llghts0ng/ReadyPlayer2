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

    /// <summary>The name other players see in a session (launcher L3a). Default: the Windows user name.</summary>
    public string PlayerName { get; set; } = Environment.UserName;

    /// <summary>Launcher L4a: start Minecraft through Prism Launcher with your own account (off: the developer test client).</summary>
    public bool MinecraftPrism { get; set; } = true;

    /// <summary>Minecraft shaders (Iris with Complementary Reimagined, downloaded from Modrinth when switched on). Off by
    /// default; when on, they are on at every start (DECIDED, owner, November 28, 2026).</summary>
    public bool MinecraftShaders { get; set; }

    /// <summary>The address last typed under JOIN on the Find World screen.</summary>
    public string JoinAddress { get; set; } = "";

    /// <summary>Launcher L6: the Ready Player-2 Skyrim copy (Skyrim 1.6.1170 with SKSE), made by the setup screen (L6b).
    /// Empty: the development setup's test copy (Install.SkyrimCopy); when installed, not made yet.</summary>
    public string SkyrimCopy { get; set; } = "";

    /// <summary>Skyrim from a Mod Organizer 2 modlist such as CSVO (Modlist.cs) instead of the Ready Player-2 copy.</summary>
    public bool SkyrimFromModlist { get; set; }

    /// <summary>The modlist's folder (where ModOrganizer.exe is), kept when switched back to the copy.</summary>
    public string SkyrimModlist { get; set; } = "";

    /// <summary>Settings and logs; a second test launcher (--instance 2) keeps its own in a subfolder.</summary>
    public static string Folder { get; } = Instance.Number == 1
        ? Install.UserFolder
        : Path.Combine(Install.UserFolder, $"instance-{Instance.Number}");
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
