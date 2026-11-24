// Starting the games and following their state (launcher step L1, development setup; docs/research/launcher-plan.md).
//
// Development only: Skyrim starts as the "RP2 3" and "RP2 3T" shortcuts do (scripts/start-skyrim-test.cmd, which
// handles Steam, copies the newest plugin, and starts Skyrim Together's local server), and Minecraft as "RP2 2" does
// (Fabric's test client through Gradle). Both games connect to the hub as soon as their mod or plugin has loaded, which
// is at the main menu, so the time measured here is "Play pressed -> game loaded and connected". The real "ready" (in
// the world and able to move) comes with the launcher adapter interface in step L2.

using System.Diagnostics;
using System.Globalization;

namespace ReadyPlayer2.Launcher;

enum GameState { NotRunning, Starting, Connected, Failed }

sealed class Game(string id, string title, Log log)
{
    public string Id { get; } = id;
    public string Title { get; } = title;
    public GameState State { get; private set; } = GameState.NotRunning;
    /// <summary>Short words for the status line, for example why a start failed.</summary>
    public string Detail { get; private set; } = "";
    public DateTime? StartedAt { get; private set; }
    public TimeSpan? LoadTime { get; private set; }
    private string how = "";
    private Process? starter;

    /// <summary>Raised on any thread when the state or detail changes.</summary>
    public event Action? Changed;

    public static string? RepoRoot { get; } = FindRepoRoot();

    private static string? FindRepoRoot()
    {
        for (var dir = new DirectoryInfo(AppContext.BaseDirectory); dir != null; dir = dir.Parent)
            if (File.Exists(Path.Combine(dir.FullName, "MASTER_DESIGN.md"))) return dir.FullName;
        return null;
    }

    public bool ProcessRunning => Id switch
    {
        "skyrim" => Process.GetProcessesByName("SkyrimSE").Length > 0,
        "minecraft" => starter is { HasExited: false },
        _ => false,
    };

    /// <summary>Starts the game unless it is already running or starting.</summary>
    public void Start(Settings settings, string? world = null)
    {
        if (State is GameState.Starting or GameState.Connected)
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
        if (RepoRoot == null)
        {
            Set(GameState.Failed, "the project folder was not found (development setup only)");
            return;
        }
        try
        {
            if (Id == "skyrim") StartSkyrim(settings.SkyrimTogether);
            else StartMinecraft(world);
            StartedAt = DateTime.Now;
            LoadTime = null;
            Set(GameState.Starting, "");
        }
        catch (Exception e) when (e is System.ComponentModel.Win32Exception or IOException or InvalidOperationException)
        {
            Set(GameState.Failed, e.Message);
            log.Write($"Could not start {Title}: {e.Message}");
        }
    }

    private void StartSkyrim(bool together)
    {
        var script = Path.Combine(RepoRoot!, "scripts", "start-skyrim-test.cmd");
        how = together ? "skyrim together" : "skyrim (skse)";
        log.Write($"Starting Skyrim{(together ? " through Skyrim Together, with its local server" : "")} ...");
        var info = new ProcessStartInfo("cmd.exe", $"/s /c \"\"{script}\"{(together ? " together" : "")}\"")
        {
            WorkingDirectory = Path.GetDirectoryName(script)!,
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
        };
        info.Environment["RP2_NOPAUSE"] = "1";  // the script must not wait for a key in a hidden window
        var p = new Process { StartInfo = info, EnableRaisingEvents = true };
        string lastLine = "";
        DataReceivedEventHandler pass = (_, e) =>
        {
            if (string.IsNullOrWhiteSpace(e.Data)) return;
            lastLine = e.Data.Trim();
            log.Write($"  skyrim start: {lastLine}");
            if (State == GameState.Starting) Set(GameState.Starting, lastLine);
        };
        p.OutputDataReceived += pass;
        p.ErrorDataReceived += pass;
        p.Exited += (_, _) =>
        {
            if (p.ExitCode != 0 && State == GameState.Starting)
                Set(GameState.Failed, lastLine.Length > 0 ? lastLine : $"the start script ended with code {p.ExitCode}");
            else if (State == GameState.Starting) Set(GameState.Starting, "Skyrim is loading");
        };
        p.Start();
        p.BeginOutputReadLine();
        p.BeginErrorReadLine();
        starter = null;  // Skyrim itself is a separate process; the script ends once it has started it
    }

    /// <param name="world">A world folder to open straight away (Minecraft's own quick-play option), or null for the title screen.</param>
    private void StartMinecraft(string? world)
    {
        var folder = Path.Combine(RepoRoot!, "adapters", "minecraft");
        var jdk = Directory.Exists(Path.Combine(RepoRoot!, "Tools"))
            ? Directory.GetDirectories(Path.Combine(RepoRoot!, "Tools"), "jdk-*").OrderDescending().FirstOrDefault()
            : null;
        if (jdk == null) throw new IOException(@"no portable JDK in Tools\ (docs\setup.md)");
        var outPath = Path.Combine(Settings.Folder, "minecraft-start.log");
        how = "minecraft test client (gradle)";
        // Gradle's --args splits on spaces but keeps single-quoted text together; cmd.exe needs the whole option in double
        // quotes. A name with either quote mark cannot be passed this way, so that world opens at the title screen instead.
        var quickPlay = "";
        if (world is { Length: > 0 } && world.IndexOfAny(['\'', '"']) < 0)
        {
            quickPlay = $" \"--args=--quickPlaySingleplayer '{world}'\"";
            how += ", straight into a world";
        }
        else if (world is { Length: > 0 })
            log.Write($"The world name \"{world}\" has a quote mark, which cannot be passed on; Minecraft opens at its title screen.");
        log.Write($"Starting Minecraft's test client{(quickPlay.Length > 0 ? $" in the world \"{world}\"" : "")} (Gradle builds the mod first if it changed). Its output: {outPath}");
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
            else if (State != GameState.Connected) Set(GameState.NotRunning, "");
        };
        p.Start();
        p.BeginOutputReadLine();
        p.BeginErrorReadLine();
        starter = p;
    }

    /// <summary>The game said hello to the hub.</summary>
    public void OnConnected(string adapterVersion)
    {
        if (State == GameState.Starting && StartedAt is { } t)
        {
            LoadTime = DateTime.Now - t;
            log.Write($"{Title} loaded and connected {LoadTime.Value.TotalSeconds:0.0} s after Play.");
            RecordLoadTime(adapterVersion);
        }
        Set(GameState.Connected, $"adapter {adapterVersion}");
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

    /// <summary>Appends one line to docs/measurements/launch-times.csv (launcher plan: measure real trip times early).</summary>
    private void RecordLoadTime(string adapterVersion)
    {
        if (RepoRoot == null || LoadTime == null) return;
        try
        {
            var path = Path.Combine(RepoRoot, "docs", "measurements", "launch-times.csv");
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            if (!File.Exists(path))
                File.WriteAllText(path, "date,game,how,adapter,seconds_play_to_connected\n");
            File.AppendAllText(path, string.Join(',', DateTime.Now.ToString("yyyy-MM-dd HH:mm", CultureInfo.InvariantCulture),
                Id, how, adapterVersion, LoadTime.Value.TotalSeconds.ToString("0.0", CultureInfo.InvariantCulture)) + "\n");
        }
        catch (IOException e) { log.Write($"Could not record the load time: {e.Message}"); }
    }
}
