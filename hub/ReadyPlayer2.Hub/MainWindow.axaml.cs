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
        bridge.Hub.GameReady += name => { if (games.TryGetValue(name, out var g)) g.OnReady(); };

        PlayButton.Click += (_, _) => ShowCharacters();
        SettingsButton.Click += (_, _) => ShowScreen(SettingsScreen);
        QuitButton.Click += (_, _) => Close();
        SettingsBack.Click += (_, _) => ShowScreen(MainScreen);
        PlayBack.Click += (_, _) => ShowScreen(MainScreen);
        CharacterBack.Click += (_, _) => ShowScreen(MainScreen);
        PlayAsButton.Click += (_, _) => PlayAsPicked();
        TogetherOn.Click += (_, _) => ChangeSettings(() => settings.SkyrimTogether = true);
        TogetherOff.Click += (_, _) => ChangeSettings(() => settings.SkyrimTogether = false);
        StartSkyrim.Click += (_, _) => StartFromCard("skyrim");
        StartMinecraft.Click += (_, _) => StartFromCard("minecraft");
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

    // ---- Character screen (launcher plan, "Character screen layout") ----

    /// <summary>The games on the character screen, in order: the first on the left, the second on the right, and so on.</summary>
    private static readonly (string Id, string Title, string People, string NewOne)[] GameList =
    [
        ("skyrim", "SKYRIM", "DRAGONBORNS", "NEW DRAGONBORN"),
        ("minecraft", "MINECRAFT", "STEVE", "NEW WORLD"),
    ];
    private string viewGame = "";

    private void ShowCharacters()
    {
        characters = Characters.FindAll(log);
        Choose(GameList.Any(g => g.Id == settings.CharacterGame) ? settings.CharacterGame : GameList[0].Id);
        ShowScreen(CharacterScreen);
    }

    /// <summary>The picked character, if they belong to the game whose circle is chosen.</summary>
    private Character? Picked() =>
        characters.FirstOrDefault(c => c.Game == viewGame && c.Game == settings.CharacterGame && c.Id == settings.CharacterId);

    /// <summary>The save or world Play continues: the one picked on the screen if it still exists, else the newest.</summary>
    private CharacterSave? SaveOf(Character character)
    {
        var picked = character.Game == "skyrim" ? settings.SkyrimSave : settings.MinecraftWorld;
        return character.Saves.FirstOrDefault(s => s.Start == picked) ?? character.Saves.FirstOrDefault();
    }

    /// <summary>A click on a game's circle: show its characters and pick the one last picked there, or the newest.</summary>
    private void Choose(string game)
    {
        viewGame = game;
        var inGame = characters.Where(c => c.Game == game).ToList();
        var remembered = game == "skyrim" ? settings.SkyrimCharacter : settings.CharacterGame == game ? settings.CharacterId : "";
        if ((inGame.FirstOrDefault(c => c.Id == remembered) ?? inGame.FirstOrDefault()) is { } character) Pick(character);
        else BuildCharacterScreen();
    }

    private void Pick(Character character, CharacterSave? save = null)
    {
        settings.CharacterGame = character.Game;
        settings.CharacterId = character.Id;
        if (character.Game == "skyrim")
        {
            if (settings.SkyrimCharacter != character.Id) settings.SkyrimSave = "";  // another Dragonborn: their newest save
            settings.SkyrimCharacter = character.Id;
            if (save != null) settings.SkyrimSave = save.Start;
        }
        else if (save != null) settings.MinecraftWorld = save.Start;
        settings.Save();
        BuildCharacterScreen();
        RefreshSettings();
    }

    private void BuildCharacterScreen()
    {
        var game = GameList.First(g => g.Id == viewGame);
        var picked = Picked();
        var save = picked != null ? SaveOf(picked) : null;

        GamesLeft.Children.Clear();
        GamesRight.Children.Clear();
        for (var i = 0; i < GameList.Length; i++)
            (i % 2 == 0 ? GamesLeft : GamesRight).Children.Add(GameButton(GameList[i].Id, GameList[i].Title, GameList[i].Id == viewGame));

        CharactersHeading.Text = game.People;
        CharacterList.Children.Clear();
        foreach (var c in characters.Where(c => c.Game == viewGame))
        {
            var line = c.Game == "skyrim" ? $"PLAYED {Characters.Day(c.LastPlayed)}" : "TEST CLIENT";
            CharacterList.Children.Add(PictureCard(c.Name.ToUpperInvariant(), line, c.Picture, c == picked, () => Pick(c)));
        }
        CharacterList.Children.Add(PictureCard(game.NewOne, null, null, false, () => StartNew(viewGame), bigText: "+"));

        CharacterFacts.Text = picked switch
        {
            null => "NO CHARACTER YET. PRESS + TO MAKE ONE.",
            { Game: "skyrim" } => $"{picked.Name.ToUpperInvariant()}: {picked.Detail}. {picked.Saves.Count} SAVES",
            _ => picked.Saves.Count == 0 ? "STEVE HAS NO WORLDS YET. PRESS + TO MAKE ONE." : $"STEVE'S WORLDS: {picked.Saves.Count}",
        };
        SaveList.Children.Clear();
        if (picked != null)
            foreach (var s in picked.Saves)
                SaveList.Children.Add(PictureCard(s.Name, s.Detail, s.Picture, s == save, () => Pick(picked, s)));

        PlayAsButton.IsEnabled = save != null;
        PlayAsButton.Content = picked == null ? "PLAY >" : $"PLAY AS {picked.Name.ToUpperInvariant()} >";
        CharacterHint.Text = picked == null || save == null ? "CLICK A GAME'S CIRCLE, THEN PICK A CHARACTER AND A SAVE OR WORLD."
            : picked.Game == "skyrim" ? $"SKYRIM LOADS THE SAVE IN {save.Name} BY ITSELF."
            : $"MINECRAFT OPENS THE WORLD {save.Name} STRAIGHT AWAY.";
    }

    private IBrush Brush(string key) => (IBrush)this.FindResource(key)!;

    /// <summary>A game's circle with its name on a dark plate underneath.</summary>
    private Button GameButton(string game, string title, bool picked)
    {
        var stack = new StackPanel { Spacing = 12 };
        stack.Children.Add(new GameCircle { Game = game, Picked = picked, PixelSize = 4, HorizontalAlignment = HorizontalAlignment.Center });
        stack.Children.Add(new Border
        {
            Background = new SolidColorBrush(Color.Parse("#E60B0B1E")),
            Padding = new Avalonia.Thickness(12, 8),
            HorizontalAlignment = HorizontalAlignment.Center,
            Child = new TextBlock { Text = title, Classes = { "pixel" }, Foreground = Brush(picked ? "Yellow" : "Ink") },
        });
        var button = new Button { Content = stack, Classes = { "plain" } };
        button.Click += (_, _) => Choose(game);
        return button;
    }

    /// <summary>A picture card: a character, a save or world, or the + card (bigText instead of a picture).</summary>
    private Button PictureCard(string title, string? line, Avalonia.Media.Imaging.Bitmap? picture, bool picked, Action onClick, string? bigText = null)
    {
        var stack = new StackPanel { Spacing = 8, Width = 136 };
        Control inside = picture != null
            ? new Image { Source = picture, Stretch = Stretch.UniformToFill }
            : new TextBlock
            {
                Text = bigText ?? "?", Classes = { "pixel" }, FontSize = 48, LineHeight = 56, Foreground = Brush("Dim"),
                HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center,
            };
        stack.Children.Add(new Border { Child = inside, Width = 136, Height = 80, ClipToBounds = true, Background = Brush("Night") });
        stack.Children.Add(new TextBlock
        {
            Text = title, Classes = { "pixel", "small" }, Foreground = Brush("Ink"), TextWrapping = TextWrapping.Wrap, MaxLines = 2,
            TextTrimming = TextTrimming.CharacterEllipsis,
        });
        if (line != null) stack.Children.Add(new TextBlock { Text = line, Classes = { "pixel", "small" }, TextWrapping = TextWrapping.Wrap });
        var card = new Button { Content = stack, Classes = { "card" }, Padding = new Avalonia.Thickness(8) };
        card.Classes.Set("picked", picked);
        card.Click += (_, _) => onClick();
        return card;
    }

    private void PlayAsPicked()
    {
        if (Picked() is not { } character || SaveOf(character) is not { } save) return;
        ShowScreen(PlayScreen);
        SetTraveller(character.Game);
        if (character.Game == "skyrim")
        {
            log.Write($"Playing as the Dragonborn {character.Name}; picked save: {save.Start} ({save.Name}, {save.Detail}).");
            log.Write("Skyrim's plugin loads that save itself once Skyrim's main menu is up (launcher L2b).");
            // Sent when Skyrim connects (at "data loaded"), or now if it is already running at its menu.
            _ = bridge.Hub.SetStart("skyrim", new System.Text.Json.Nodes.JsonObject { ["type"] = "start", ["save"] = save.Start });
            games["skyrim"].Start(settings);
        }
        else
        {
            log.Write($"Playing as Steve in the world {save.Start}.");
            games["minecraft"].Start(settings, save.Start);
        }
    }

    /// <summary>Who travels on trips (launcher L2c): the character played, by their home game.</summary>
    private void SetTraveller(string homeGame)
    {
        _ = bridge.Hub.SetCharacter(homeGame == "skyrim" ? "dragonborn" : "steve");
        log.Write($"Trips take {(homeGame == "skyrim" ? "the Dragonborn into Minecraft" : "Steve into Skyrim")} (no J or Y needed).");
    }

    /// <summary>
    /// START on a game's card, a test tool while a trip still needs both games running (launcher plan, L1): the game opens
    /// a world straight away, so a trip can follow. Skyrim opens the last picked Dragonborn's picked save as the world to
    /// visit, Minecraft Steve's picked world. (Find World, step L3, replaces this choice.)
    /// </summary>
    private void StartFromCard(string game)
    {
        if (characters.Count == 0) characters = Characters.FindAll(log);
        var inGame = characters.Where(c => c.Game == game).ToList();
        var character = (game == "skyrim" ? inGame.FirstOrDefault(c => c.Id == settings.SkyrimCharacter) : null) ?? inGame.FirstOrDefault();
        var save = character != null ? SaveOf(character) : null;
        if (game == "skyrim")
        {
            _ = bridge.Hub.SetStart("skyrim", save == null ? null
                : new System.Text.Json.Nodes.JsonObject { ["type"] = "start", ["save"] = save.Start });
            log.Write(save == null ? "No Skyrim save found; Skyrim opens at its menu."
                : $"Skyrim opens {character!.Name}'s save {save.Start} ({save.Name}) as the world to visit.");
            games["skyrim"].Start(settings);
        }
        else games["minecraft"].Start(settings, save?.Start);
    }

    /// <summary>The + card: the game starts at its own menu, where a new character or world is made (for now).</summary>
    private void StartNew(string game)
    {
        ShowScreen(PlayScreen);
        SetTraveller(game);
        _ = bridge.Hub.SetStart(game, null);  // no save to load: the game stays at its menu
        log.Write(game == "skyrim"
            ? "New Dragonborn: Skyrim starts at its menu; pick New there. Back on the character screen they show up after their first save."
            : "New world: Minecraft starts at its title screen; make the world under Singleplayer. It shows up under Steve afterwards.");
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
                word = $"LOADING WORLD{(tick % 2 == 0 ? "..." : "   ")}";
                colour = "Cyan";
                break;
            case GameState.Ready:
                word = game.ReadyTime is { } ready ? $"READY ({ready.TotalSeconds:0.0}S)" : "READY";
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
        detail.Text = game.State switch
        {
            GameState.Connected when game.LoadTime is { } load =>
                $"Loaded and connected to the hub after {load.TotalSeconds:0.0} s ({game.Detail}); waiting until you are in the world and can move.",
            GameState.Connected => $"Connected to the hub ({game.Detail}). At its menu, or loading a world.",
            GameState.Ready when game.ReadyTime != null =>
                $"In the world and able to move ({game.Detail}). Time from START to here, recorded in docs/measurements/launch-times.csv.",
            GameState.Ready => $"In the world and able to move ({game.Detail}).",
            _ => game.Detail,
        };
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
