using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Media;
using Avalonia.Threading;

namespace ReadyPlayer2.Launcher;

public partial class MainWindow : Window
{
    private const int MaxLogLines = 500;

    private readonly Settings settings = Settings.Load();
    private readonly Log log;
    private readonly BridgeServer bridge;
    private readonly Dictionary<string, Game> games;
    private readonly Queue<string> logLines = new();
    private readonly DispatcherTimer clock;
    private bool logDirty;
    private int tick;

    /// <param name="args">"--show settings" or "--show play" opens that screen (for screenshot checks; play starts no game).</param>
    public MainWindow(string[] args)
    {
        InitializeComponent();
        log = new Log(Path.Combine(Settings.Folder, "hub.log"));
        log.Line += line =>
        {
            lock (logLines)
            {
                logLines.Enqueue(line);
                while (logLines.Count > MaxLogLines) logLines.Dequeue();
                logDirty = true;
            }
        };
        bridge = new BridgeServer(log);
        games = new()
        {
            ["skyrim"] = new Game("skyrim", "Skyrim", log),
            ["minecraft"] = new Game("minecraft", "Minecraft", log),
        };
        foreach (var game in games.Values) game.Changed += () => Dispatcher.UIThread.Post(RefreshGames);
        bridge.Hub.GameConnected += (name, version) => { if (games.TryGetValue(name, out var g)) g.OnConnected(version); };
        bridge.Hub.GameDisconnected += name => { if (games.TryGetValue(name, out var g)) g.OnDisconnected(); };

        PlayButton.Click += (_, _) => Play();
        SettingsButton.Click += (_, _) => ShowScreen(SettingsScreen);
        QuitButton.Click += (_, _) => Close();
        SettingsBack.Click += (_, _) => ShowScreen(MainScreen);
        PlayBack.Click += (_, _) => ShowScreen(MainScreen);
        HomeSkyrim.Click += (_, _) => ChangeSettings(() => settings.HomeGame = "skyrim");
        HomeMinecraft.Click += (_, _) => ChangeSettings(() => settings.HomeGame = "minecraft");
        TogetherOn.Click += (_, _) => ChangeSettings(() => settings.SkyrimTogether = true);
        TogetherOff.Click += (_, _) => ChangeSettings(() => settings.SkyrimTogether = false);
        StartSkyrim.Click += (_, _) => games["skyrim"].Start(settings);
        StartMinecraft.Click += (_, _) => games["minecraft"].Start(settings);
        CommandBox.KeyDown += OnCommandKey;

        // Twice a second: new log lines, and the starting games' clocks.
        clock = new DispatcherTimer(TimeSpan.FromMilliseconds(500), DispatcherPriority.Background, (_, _) =>
        {
            tick++;
            FlushLog();
            RefreshGames();
        });

        Opened += async (_, _) =>
        {
            clock.Start();
            RefreshSettings();
            RefreshGames();
            var show = Array.IndexOf(args, "--show") is var i and >= 0 && i + 1 < args.Length ? args[i + 1] : "";
            if (show == "settings") ShowScreen(SettingsScreen);
            else if (show == "play") ShowScreen(PlayScreen);
            var ok = await bridge.Start();
            HubStatus.Text = ok ? $"HUB {BridgeServer.HubVersion}: GAMES CAN CONNECT" : "HUB NOT RUNNING: ANOTHER HUB HAS THE PORT. CLOSE IT AND RESTART.";
            HubStatus.Foreground = ok ? (IBrush)this.FindResource("Dim")! : (IBrush)this.FindResource("Red")!;
            if (Game.RepoRoot == null) log.Write("The project folder was not found above this program, so the games cannot be started from here.");
        };
        Closing += (_, _) =>
        {
            clock.Stop();
            try { Task.Run(bridge.Stop).Wait(TimeSpan.FromSeconds(3)); }
            catch (AggregateException) { }
        };
    }

    private void Play()
    {
        ShowScreen(PlayScreen);
        games[settings.HomeGame].Start(settings);
    }

    private void ShowScreen(Control screen)
    {
        MainScreen.IsVisible = screen == MainScreen;
        SettingsScreen.IsVisible = screen == SettingsScreen;
        PlayScreen.IsVisible = screen == PlayScreen;
        if (screen == PlayScreen) FlushLog(force: true);
    }

    private void ChangeSettings(Action change)
    {
        change();
        settings.Save();
        RefreshSettings();
    }

    private void RefreshSettings()
    {
        Mark(HomeSkyrim, settings.HomeGame == "skyrim");
        Mark(HomeMinecraft, settings.HomeGame == "minecraft");
        Mark(TogetherOn, settings.SkyrimTogether);
        Mark(TogetherOff, !settings.SkyrimTogether);
        var home = settings.HomeGame == "skyrim"
            ? settings.SkyrimTogether ? "SKYRIM (WITH SKYRIM TOGETHER)" : "SKYRIM"
            : "MINECRAFT";
        PlayHint.Text = $"PLAY STARTS {home}. CHANGE IT IN SETTINGS.";
    }

    private static void Mark(Button button, bool picked)
    {
        button.Classes.Set("off", !picked);
        button.Content = picked ? $"> {((string)button.Content!).TrimStart('>', ' ')}" : ((string)button.Content!).TrimStart('>', ' ');
    }

    private void RefreshGames()
    {
        ShowGame(games["skyrim"], SkyrimState, SkyrimDetail, StartSkyrim);
        ShowGame(games["minecraft"], MinecraftState, MinecraftDetail, StartMinecraft);
    }

    private void ShowGame(Game game, TextBlock state, TextBlock detail, Button start)
    {
        string word;
        string colour;
        switch (game.State)
        {
            case GameState.Starting:
                var seconds = game.StartedAt is { } t ? (DateTime.Now - t).TotalSeconds : 0;
                word = $"STARTING{(tick % 2 == 0 ? "..." : "   ")} {seconds:0}S";
                colour = "Yellow";
                break;
            case GameState.Connected:
                word = game.LoadTime is { } load ? $"READY ({load.TotalSeconds:0.0}S)" : "CONNECTED";
                colour = "Green";
                break;
            case GameState.Failed:
                word = "DID NOT START";
                colour = "Red";
                break;
            default:
                word = "OFFLINE";
                colour = "Dim";
                break;
        }
        state.Text = word;
        state.Foreground = (IBrush)this.FindResource(colour)!;
        detail.Text = game.State == GameState.Connected && game.LoadTime != null
            ? $"Loaded and connected to the hub ({game.Detail}). Time from START to here, recorded in docs/measurements/launch-times.csv."
            : game.Detail;
        start.IsEnabled = game.State is GameState.NotRunning or GameState.Failed;
    }

    private void FlushLog(bool force = false)
    {
        string text;
        lock (logLines)
        {
            if (!logDirty && !force) return;
            logDirty = false;
            text = string.Join(Environment.NewLine, logLines);
        }
        LogBox.Text = text;
        LogBox.CaretIndex = text.Length;
    }

    private async void OnCommandKey(object? sender, KeyEventArgs e)
    {
        if (e.Key != Key.Enter) return;
        e.Handled = true;
        var line = CommandBox.Text?.Trim() ?? "";
        CommandBox.Text = "";
        if (line.Length == 0) return;
        log.Write($"> {line}");
        if (!await bridge.Hub.RunCommand(line)) Close();
    }
}
