// Starting the games and following their state (launcher step L1; docs/research/launcher-plan.md).
//
// Skyrim starts the Ready Player-2 Skyrim copy (SkyrimStart.cs: Steam first, the newest plugin, Skyrim Together and its
// local server; since L6a, in the development setup and when installed alike). Minecraft starts through Prism Launcher
// (L4a) or, development only, as "RP2 2" does (Fabric's test client through Gradle). Both games connect to the hub as soon as their mod or plugin has loaded, which
// is at the main menu (time "Play pressed -> loaded and connected"); since L2b each game also says "ready" when the player is
// in the world and can move (time "Play pressed -> ready"), which is what a player waits for.

using System.Diagnostics;
using System.Globalization;

namespace ReadyPlayer2.Launcher;

enum GameState { NotRunning, Starting, Connected, Ready, Failed }

sealed class Game(string id, string title, Log log)
{
    public string Id { get; } = id;
    public string Title { get; } = title;
    public GameState State { get; private set; } = GameState.NotRunning;
    /// <summary>The session world this game was started into (Minecraft: the host's world "ip:port"; Skyrim: the Skyrim
    /// Together server), or null for the player's own world. Launcher L4b: a joiner follows only into the host's world.</summary>
    public string? Joined { get; private set; }
    /// <summary>L4b-4: the next Skyrim start goes to the party leader once connected (Steve's visits). Cleared after use.</summary>
    public bool GoToLeader { get; set; }
    /// <summary>Short words for the status line, for example why a start failed.</summary>
    public string Detail { get; private set; } = "";
    public DateTime? StartedAt { get; private set; }
    public TimeSpan? LoadTime { get; private set; }
    public TimeSpan? ReadyTime { get; private set; }
    private string adapterVersion = "?";
    private string how = "";
    private Process? starter;

    /// <summary>Raised on any thread when the state or detail changes.</summary>
    public event Action? Changed;

    public bool ProcessRunning => Id switch
    {
        "skyrim" => Process.GetProcessesByName("SkyrimSE").Length > 0,
        "minecraft" => starter is { HasExited: false } || (State is GameState.Connected or GameState.Ready),
        _ => false,
    };

    /// <summary>Starts the game unless it is already running or starting. <paramref name="connect"/>: the session server
    /// to connect to (Skyrim Together, L3b) or the session's Minecraft world to join (L3c), or null.</summary>
    public void Start(Settings settings, string? world = null, string? connect = null, bool startServer = true)
    {
        if (State is GameState.Starting or GameState.Connected or GameState.Ready)
        {
            log.Write($"{Title} is already {(State == GameState.Starting ? "starting" : "running")}.");
            return;
        }
        if (Id == "skyrim" && ProcessRunning)
        {
            Set(GameState.Starting, "already running; waiting for it to connect");
            log.Write("Skyrim is already running; not starting it again.");
            return;
        }
        string? copy = null;
        if (Id == "skyrim" && Modlist.Folder == null && (copy = Install.SkyrimCopy(settings)) == null)
        {
            Set(GameState.Failed, "the Ready Player-2 Skyrim copy is not finished: press MENU, then PLAY, and finish SETUP");
            return;
        }
        if (Id == "minecraft" && !settings.MinecraftPrism && Install.RepoRoot == null)
        {
            Set(GameState.Failed, "the test client needs the project folder (development setup only); choose PRISM in Settings");
            return;
        }
        try
        {
            Joined = connect;
            StartedAt = DateTime.Now;
            LoadTime = null;
            ReadyTime = null;
            Set(GameState.Starting, "");
            if (Id == "skyrim") StartSkyrim(copy, settings.SkyrimTogether, connect, startServer);
            else if (settings.MinecraftPrism) StartPrism(world, connect, settings.MinecraftShaders);
            else StartMinecraft(world, connect, settings.PlayerName);
        }
        catch (Exception e) when (e is System.ComponentModel.Win32Exception or IOException or InvalidOperationException)
        {
            Set(GameState.Failed, e.Message);
            log.Write($"Could not start {Title}: {e.Message}");
        }
    }

    /// <param name="connect">Launcher L3b: the Skyrim Together server to connect to by itself once the save is loaded
    /// (our build's --connect), or null. <paramref name="startServer"/> false: joining someone else's session.</param>
    /// <param name="copy">The Ready Player-2 copy, or null when Skyrim runs from the modlist chosen in Settings (Modlist.cs),
    /// which is always through Skyrim Together.</param>
    private void StartSkyrim(string? copy, bool together, string? connect, bool startServer)
    {
        var leader = GoToLeader;  // this start only (L4b-4)
        GoToLeader = false;
        var modlist = copy == null ? Modlist.Folder : null;
        if (modlist != null) together = true;
        how = modlist != null ? "skyrim together (modlist)" : together ? "skyrim together" : "skyrim (skse)";
        log.Write($"Starting Skyrim ({modlist ?? copy}{(modlist != null ? ", a Mod Organizer 2 modlist" : "")}){(together ? $" through Skyrim Together{(startServer ? ", with its local server" : "")}{(connect != null ? $", connecting to {connect}" : "")}" : "")} ...");
        starter = null;  // Skyrim itself is a separate process, started by Skyrim Together or SKSE's loader
        _ = Task.Run(async () =>
        {
            try
            {
                void Status(string step)
                {
                    log.Write($"  skyrim start: {step}");
                    if (State == GameState.Starting) Set(GameState.Starting, step);
                }
                if (modlist != null) await SkyrimStart.RunModlist(modlist, connect, startServer, Status, goToLeader: leader);
                else await SkyrimStart.Run(copy!, together, connect, startServer, Status, goToLeader: leader);
                if (State == GameState.Starting) Set(GameState.Starting, "Skyrim is loading");
            }
            catch (Exception e) when (e is InvalidOperationException or IOException or UnauthorizedAccessException or System.ComponentModel.Win32Exception)
            {
                log.Write($"Could not start Skyrim: {e.Message}");
                if (State == GameState.Starting) Set(GameState.Failed, e.Message);
            }
        });
    }

    /// <summary>
    /// Minecraft's rules for a player name: 3 to 16 letters, digits or underscores. Other characters become underscores;
    /// a name too short to fix gives null (the test client then picks its own "PlayerNNN").
    /// </summary>
    public static string? MinecraftName(string? name)
    {
        if (name == null) return null;
        var clean = new string(name.Trim().Select(c => char.IsAsciiLetterOrDigit(c) || c == '_' ? c : '_').ToArray());
        if (clean.Length > 16) clean = clean[..16];
        return clean.Trim('_').Length >= 3 ? clean : null;
    }

    /// <summary>
    /// Launcher L4a: Minecraft through Prism Launcher with the player's own account. Prism hands the game to its own
    /// process and may end at once (or pass the start to a Prism already open), so the state follows the bridge: the
    /// game is "connected" when our mod says hello.
    /// </summary>
    private void StartPrism(string? world, string? join, bool shaders)
    {
        how = "prism launcher" + (join is { Length: > 0 } ? " joining a session" : world is { Length: > 0 } ? " straight into a world" : "");
        starter = null;
        _ = Task.Run(async () =>
        {
            Set(GameState.Starting, "preparing the Prism instance");
            if (await Prism.Prepare(log, shaders) is { } problem)
            {
                log.Write($"Minecraft through Prism Launcher: {problem}");
                Set(GameState.Failed, problem);
                return;
            }
            log.Write($"Starting Minecraft through Prism Launcher{(join is { Length: > 0 } ? $", joining the session's world at {join}" : world is { Length: > 0 } ? $" in the world \"{world}\"" : "")}.");
            try { Prism.Launch(world, join); }
            catch (Exception e) when (e is System.ComponentModel.Win32Exception or InvalidOperationException)
            {
                Set(GameState.Failed, e.Message);
                return;
            }
            Set(GameState.Starting, "Prism is starting Minecraft");
        });
    }

    /// <param name="world">A world folder to open straight away (Minecraft's own quick-play option), or null for the title screen.</param>
    /// <param name="join">Launcher L3c: a session's Minecraft world to join instead ("ip:port", quick-play multiplayer), or null.</param>
    /// <param name="playerName">The player's name in a session (the test client's offline name), or null for the client's own.</param>
    private void StartMinecraft(string? world, string? join, string? playerName)
    {
        var folder = Path.Combine(Install.RepoRoot!, "adapters", "minecraft");
        var jdk = Directory.Exists(Path.Combine(Install.RepoRoot!, "Tools"))
            ? Directory.GetDirectories(Path.Combine(Install.RepoRoot!, "Tools"), "jdk-*").OrderDescending().FirstOrDefault()
            : null;
        if (jdk == null) throw new IOException(@"no portable JDK in Tools\ (docs\setup.md)");
        var outPath = Path.Combine(Settings.Folder, "minecraft-start.log");
        how = "minecraft test client (gradle)";
        // Gradle's --args splits on spaces but keeps single-quoted text together; cmd.exe needs the whole option in double
        // quotes. A name with either quote mark cannot be passed this way, so that world opens at the title screen instead.
        var gameArgs = new List<string>();
        if (MinecraftName(playerName) is { } name) gameArgs.Add($"--username {name}");
        if (join is { Length: > 0 })
        {
            gameArgs.Add($"--quickPlayMultiplayer '{join}'");
            how += " joining a session";
        }
        else if (world is { Length: > 0 } && world.IndexOfAny(['\'', '"']) < 0)
        {
            gameArgs.Add($"--quickPlaySingleplayer '{world}'");
            how += " straight into a world";
        }
        else if (world is { Length: > 0 })
            log.Write($"The world name \"{world}\" has a quote mark, which cannot be passed on; Minecraft opens at its title screen.");
        var quickPlay = gameArgs.Count > 0 ? $" \"--args={string.Join(' ', gameArgs)}\"" : "";
        var where = join is { Length: > 0 } ? $", joining the session's world at {join}" : world is { Length: > 0 } && quickPlay.Contains("Singleplayer") ? $" in the world \"{world}\"" : "";
        log.Write($"Starting Minecraft's test client{where} (Gradle builds the mod first if it changed). Its output: {outPath}");
        var info = new ProcessStartInfo("cmd.exe", $"/s /c \"\"{Path.Combine(folder, "gradlew.bat")}\" runClient{quickPlay}\"")
        {
            WorkingDirectory = folder,
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
        };
        info.Environment["JAVA_HOME"] = jdk;
        var output = new StreamWriter(outPath, append: false) { AutoFlush = true };
        var p = new Process { StartInfo = info, EnableRaisingEvents = true };
        DataReceivedEventHandler write = (_, e) =>
        {
            if (e.Data == null) return;
            lock (output) output.WriteLine(e.Data);
            if (State == GameState.Starting && e.Data.Contains("BUILD FAILED")) Set(GameState.Starting, "Gradle: BUILD FAILED");
        };
        p.OutputDataReceived += write;
        p.ErrorDataReceived += write;
        p.Exited += (_, _) =>
        {
            log.Write($"Minecraft's test client ended (code {p.ExitCode}).");
            if (State == GameState.Starting) Set(GameState.Failed, $"stopped before it loaded; see {outPath}");
            else if (State is not (GameState.Connected or GameState.Ready)) Set(GameState.NotRunning, "");
        };
        p.Start();
        p.BeginOutputReadLine();
        p.BeginErrorReadLine();
        starter = p;
    }

    /// <summary>Launcher L4b-3: the running game was told to go into another world (Minecraft's "join"): it counts as
    /// not ready until it says ready there.</summary>
    public void Rejoined(string address)
    {
        Joined = address;
        if (State == GameState.Ready) Set(GameState.Connected, $"joining {address}");
    }

    /// <summary>The game said hello to the hub (it has loaded, at its main menu or title screen).</summary>
    public void OnConnected(string adapterVersion)
    {
        this.adapterVersion = adapterVersion;
        if (State == GameState.Starting && StartedAt is { } t)
        {
            LoadTime = DateTime.Now - t;
            log.Write($"{Title} loaded and connected {LoadTime.Value.TotalSeconds:0.0} s after Play; waiting for it to be ready.");
        }
        Set(GameState.Connected, $"adapter {adapterVersion}");
    }

    /// <summary>The game said ready: the player is in the world and can move (launcher L2b).</summary>
    public void OnReady()
    {
        if (StartedAt is { } t && ReadyTime == null)
        {
            ReadyTime = DateTime.Now - t;
            log.Write($"{Title} is READY (in the world, able to move) {ReadyTime.Value.TotalSeconds:0.0} s after Play.");
            RecordTimes();
        }
        else log.Write($"{Title} is ready (in the world, able to move).");
        Set(GameState.Ready, $"adapter {adapterVersion}");
    }

    public void OnDisconnected()
    {
        Set(GameState.NotRunning, "closed");
        StartedAt = null;
    }

    private void Set(GameState state, string detail)
    {
        State = state;
        Detail = detail;
        Changed?.Invoke();
    }

    /// <summary>
    /// Appends one line to docs/measurements/launch-times.csv (launcher plan: measure real trip times early): Play to
    /// connected (L1) and Play to ready (L2b). Older lines, from before L2b, have no ready time.
    /// </summary>
    private void RecordTimes()
    {
        if (ReadyTime == null) return;
        try
        {
            var path = Install.LaunchTimesFile;
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            const string header = "date,game,how,adapter,seconds_play_to_connected,seconds_play_to_ready";
            if (!File.Exists(path)) File.WriteAllText(path, header + "\n");
            else
            {
                var lines = File.ReadAllLines(path);
                if (lines.Length > 0 && lines[0] != header)
                {
                    lines[0] = header;
                    for (var i = 1; i < lines.Length; i++) if (lines[i].Length > 0 && lines[i].Count(c => c == ',') == 4) lines[i] += ",";
                    File.WriteAllLines(path, lines);
                }
            }
            string Seconds(TimeSpan? s) => s?.TotalSeconds.ToString("0.0", CultureInfo.InvariantCulture) ?? "";
            File.AppendAllText(path, string.Join(',', DateTime.Now.ToString("yyyy-MM-dd HH:mm", CultureInfo.InvariantCulture),
                Id, how, adapterVersion, Seconds(LoadTime), Seconds(ReadyTime)) + "\n");
        }
        catch (IOException e) { log.Write($"Could not record the start times: {e.Message}"); }
    }
}
