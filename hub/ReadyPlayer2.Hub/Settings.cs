// The launcher's settings, a small JSON file in %LOCALAPPDATA%\ReadyPlayer2\settings.json (launcher plan, "How it is
// built"). Until the character screen (step L2) the home game is picked here; it is a development stand-in.

using System.Text.Json;

namespace ReadyPlayer2.Launcher;

sealed class Settings
{
    /// <summary>"skyrim" or "minecraft": the game Play starts (development stand-in for the character screen).</summary>
    public string HomeGame { get; set; } = "skyrim";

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
