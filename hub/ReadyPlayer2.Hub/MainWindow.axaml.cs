using Avalonia.Controls;
using Avalonia.Layout;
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
    private List<Character> characters = [];
    private bool logDirty;
    private int tick;

    /// <param name="args">"--show settings", "--show characters" or "--show play" opens that screen (for screenshot checks; no game starts).</param>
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

        PlayButton.Click += (_, _) => ShowCharacters();
        SettingsButton.Click += (_, _) => ShowScreen(SettingsScreen);
        QuitButton.Click += (_, _) => Close();
        SettingsBack.Click += (_, _) => ShowScreen(MainScreen);
        PlayBack.Click += (_, _) => ShowScreen(MainScreen);
        CharacterBack.Click += (_, _) => ShowScreen(MainScreen);
        PlayAsButton.Click += (_, _) => PlayAsPicked();
        NewDragonborn.Click += (_, _) => StartNew("skyrim");
        NewWorld.Click += (_, _) => StartNew("minecraft");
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
            else if (show == "characters") ShowCharacters();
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

    // ---- Character screen (step L2a) ----

    private void ShowCharacters()
    {
        characters = Characters.FindAll(log);
        BuildCharacterCards();
        ShowScreen(CharacterScreen);
    }

    private Character? Picked() =>
        characters.FirstOrDefault(c => c.Game == settings.CharacterGame && c.Id == settings.CharacterId);

    /// <summary>The world Steve plays in: the one picked on his card if it still exists, else his newest.</summary>
    private static CharacterSave? WorldOf(Character steve, string picked) =>
        steve.Saves.FirstOrDefault(w => w.Start == picked) ?? steve.Saves.FirstOrDefault();

    private void Pick(Character character, string? world = null)
    {
        settings.CharacterGame = character.Game;
        settings.CharacterId = character.Id;
        if (world != null) settings.MinecraftWorld = world;
        settings.Save();
        BuildCharacterCards();
        RefreshSettings();
    }

    private void BuildCharacterCards()
    {
        var picked = Picked();
        DragonbornList.Children.Clear();
        SteveList.Children.Clear();
        foreach (var dragonborn in characters.Where(c => c.Game == "skyrim"))
        {
            var last = dragonborn.Saves.Count == 1 ? "1 SAVE" : $"{dragonborn.Saves.Count} SAVES";
            DragonbornList.Children.Add(Card(dragonborn.Name.ToUpperInvariant(), dragonborn.Detail,
                $"{last}, LAST PLAYED {Day(dragonborn.LastPlayed)}", dragonborn.Picture, dragonborn == picked,
                () => Pick(dragonborn)));
        }
        if (DragonbornList.Children.Count == 0)
            DragonbornList.Children.Add(Note($"No Skyrim saves found in {Characters.SkyrimSaves}. NEW DRAGONBORN starts a new game."));

        if (characters.FirstOrDefault(c => c.Game == "minecraft") is { } steve)
        {
            var world = WorldOf(steve, settings.MinecraftWorld);
            SteveList.Children.Add(Card(steve.Name, "TEST CLIENT ACCOUNT", steve.Detail, steve.Picture, steve == picked,
                () => Pick(steve)));
            foreach (var w in steve.Saves)
            {
                var card = Card(w.Name, w.Detail, null, null, steve == picked && w == world, () => Pick(steve, w.Start));
                card.Margin = new Avalonia.Thickness(32, 0, 0, 0);
                SteveList.Children.Add(card);
            }
            if (steve.Saves.Count == 0)
                SteveList.Children.Add(Note("Steve has no worlds yet. NEW WORLD opens Minecraft's title screen to make one."));
        }

        PlayAsButton.IsEnabled = picked != null && (picked.Game == "skyrim" || picked.Saves.Count > 0);
        PlayAsButton.Content = picked == null ? "PLAY" : $"PLAY AS {picked.Name.ToUpperInvariant()}";
        CharacterHint.Text = picked switch
        {
            null => "PICK A CHARACTER. YOU KEEP THEM UNTIL YOU COME BACK HERE.",
            { Game: "skyrim" } => "SKYRIM STARTS AT ITS MENU: LOAD THIS DRAGONBORN'S NEWEST SAVE THERE (AUTOMATIC IN L2B).",
            _ when WorldOf(picked, settings.MinecraftWorld) is { } w => $"MINECRAFT OPENS THE WORLD {w.Name} STRAIGHT AWAY.",
            _ => "",
        };
    }

    private static string Day(DateTime when) =>
        when.ToString("MMM d", System.Globalization.CultureInfo.InvariantCulture).ToUpperInvariant();

    private Button Card(string title, string line1, string? line2, Avalonia.Media.Imaging.Bitmap? picture, bool picked, Action onClick)
    {
        var text = new StackPanel { Spacing = 8, VerticalAlignment = VerticalAlignment.Center };
        text.Children.Add(new TextBlock { Text = title, Classes = { "pixel" }, TextTrimming = TextTrimming.CharacterEllipsis });
        text.Children.Add(new TextBlock { Text = line1, Classes = { "pixel", "small" }, TextWrapping = TextWrapping.Wrap });
        if (line2 != null) text.Children.Add(new TextBlock { Text = line2, Classes = { "pixel", "small" }, TextWrapping = TextWrapping.Wrap });
        var row = new Grid { ColumnDefinitions = new ColumnDefinitions("Auto,*") };
        if (picture != null)
        {
            var image = new Image { Source = picture, Width = 128, Height = 80, Stretch = Stretch.UniformToFill, Margin = new Avalonia.Thickness(0, 0, 12, 0) };
            row.Children.Add(new Border { Child = image, ClipToBounds = true, Width = 140 });
        }
        Grid.SetColumn(text, 1);
        row.Children.Add(text);
        var card = new Button { Content = row, Classes = { "card" } };
        card.Classes.Set("picked", picked);
        card.Click += (_, _) => onClick();
        return card;
    }

    private static TextBlock Note(string text) =>
        new() { Text = text, Classes = { "pixel", "small" }, TextWrapping = TextWrapping.Wrap };

    private void PlayAsPicked()
    {
        if (Picked() is not { } character) return;
        ShowScreen(PlayScreen);
        if (character.Game == "skyrim")
        {
            log.Write($"Playing as the Dragonborn {character.Name} ({character.Detail}). Their newest save: {character.Saves[0].Start}.");
            log.Write("Until step L2b, load that save yourself from Skyrim's menu (Load, not Continue, if another character saved more recently).");
            games["skyrim"].Start(settings);
        }
        else
        {
            var world = WorldOf(character, settings.MinecraftWorld);
            log.Write($"Playing as Steve in the world {world?.Start}.");
            games["minecraft"].Start(settings, world?.Start);
        }
    }

    /// <summary>NEW DRAGONBORN or NEW WORLD: the game starts at its own menu, where a new game or world is made (for now).</summary>
    private void StartNew(string game)
    {
        ShowScreen(PlayScreen);
        log.Write(game == "skyrim"
            ? "New Dragonborn: Skyrim starts at its menu; pick New there. Back on the character screen they show up after their first save."
            : "New world: Minecraft starts at its title screen; make the world under Singleplayer. It shows up on Steve's card afterwards.");
        games[game].Start(settings);
    }

    private void ShowScreen(Control screen)
    {
        MainScreen.IsVisible = screen == MainScreen;
        SettingsScreen.IsVisible = screen == SettingsScreen;
        CharacterScreen.IsVisible = screen == CharacterScreen;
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
        Mark(TogetherOn, settings.SkyrimTogether);
        Mark(TogetherOff, !settings.SkyrimTogether);
        PlayHint.Text = settings.CharacterGame switch
        {
            "skyrim" => $"LAST CHARACTER: A DRAGONBORN{(settings.SkyrimTogether ? " (WITH SKYRIM TOGETHER)" : "")}",
            "minecraft" => "LAST CHARACTER: STEVE",
            _ => "PLAY: CHOOSE YOUR CHARACTER",
        };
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
