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
    private readonly SessionHost sessionHost;
    private readonly SessionClient sessionClient;
    private readonly Dictionary<string, Game> games;
    private readonly Queue<string> logLines = new();
    private readonly DispatcherTimer clock;
    private readonly Setup setup;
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
        sessionHost = new SessionHost(log);
        sessionClient = new SessionClient(log);
        sessionHost.Changed += () => Dispatcher.UIThread.Post(RefreshSession);
        sessionClient.Changed += () => Dispatcher.UIThread.Post(RefreshSession);
        if (Instance.Number > 1) Title = $"Ready Player-2 (test instance {Instance.Number})";
        games = new()
        {
            ["skyrim"] = new Game("skyrim", "Skyrim", log),
            ["minecraft"] = new Game("minecraft", "Minecraft", log),
        };
        foreach (var game in games.Values) game.Changed += () => Dispatcher.UIThread.Post(RefreshGames);
        bridge.Hub.GameConnected += (name, version) => { if (games.TryGetValue(name, out var g)) g.OnConnected(version); };
        bridge.Hub.GameDisconnected += name => { if (games.TryGetValue(name, out var g)) g.OnDisconnected(); };
        bridge.Hub.GameReady += name => { if (games.TryGetValue(name, out var g)) g.OnReady(); };
        // Launcher L3c: while hosting, Minecraft opens the player's world to the session; the session tells joiners.
        sessionHost.Changed += () => _ = bridge.Hub.SetShare(sessionHost.Running ? SessionProtocol.MinecraftLanPort : 0);
        bridge.Hub.WorldShared += (name, open) => { if (name == "minecraft") _ = sessionHost.SetMinecraftOpen(open); };
        bridge.Hub.GameDisconnected += name => { if (name == "minecraft") _ = sessionHost.SetMinecraftOpen(false); };
        // Launcher L4b, group travel: the host's trips move the session; a joiner's launcher follows the host.
        bridge.Hub.Travelled += (from, to) => _ = sessionHost.SetHostWorld(to);
        // L4b-5: a joiner who travels by themselves (not following the host) leaves the group and hosts where they go;
        // the others stay with their host, and anyone may join this player there (DECIDED, owner, November 25, 2026).
        bridge.Hub.Travelled += (from, to) => Dispatcher.UIThread.Post(() => _ = LeftAlone(to));
        bridge.Hub.StartForTrip = StartForTrip;
        sessionClient.HostTravelled += game => Dispatcher.UIThread.Post(() => _ = FollowHost(game));

        // Launcher L6b: Play checks the setup first; anything missing opens the setup screen instead.
        // Test option: "--setup-source <folder>" uses that folder as Steam's Skyrim (use it with --instance 2).
        setup = new Setup(settings, log)
        {
            TestSource = Array.IndexOf(args, "--setup-source") is var ss and >= 0 && ss + 1 < args.Length ? Path.GetFullPath(args[ss + 1]) : null,
        };
        setup.Changed += () => Dispatcher.UIThread.Post(RefreshSetup);
        setup.QrCode += grid => Dispatcher.UIThread.Post(() =>
        {
            SteamQrView.Show(grid);
            SteamQrView.IsVisible = true;
            SteamStatus.Text = "In the Steam app on your phone: the shield icon (Steam Guard), then scan this code.";
        });
        setup.Question += question => Dispatcher.UIThread.Post(() =>
        {
            SteamQuestion.Text = question.ToUpperInvariant();
            SteamQuestionRow.IsVisible = true;
            SteamCode.Text = "";
            SteamCode.Focus();
        });
        PlayButton.Click += async (_, _) =>
        {
            PlayButton.IsEnabled = false;
            await Task.Run(setup.CheckAll);
            PlayButton.IsEnabled = true;
            if (setup.AllDone) ShowCharacters();
            else ShowScreen(SetupScreen);
        };
        SetupButton.Click += async (_, _) => { ShowScreen(SetupScreen); await Task.Run(setup.CheckAll); };
        SetupBack.Click += (_, _) => ShowScreen(MainScreen);
        SetupCheck.Click += async (_, _) => await Task.Run(setup.CheckAll);
        SetupAll.Click += async (_, _) => await SetUpAll();
        SetupPlay.Click += (_, _) => ShowCharacters();
        SteamQr.Click += async (_, _) => await FixVersion(new SteamSignIn(Qr: true));
        SteamSignIn.Click += async (_, _) => await SignInWithPassword();
        SteamPassword.KeyDown += async (_, e) => { if (e.Key == Key.Enter) { e.Handled = true; await SignInWithPassword(); } };
        SteamSend.Click += (_, _) => SendSteamCode();
        SteamCode.KeyDown += (_, e) => { if (e.Key == Key.Enter) { e.Handled = true; SendSteamCode(); } };
        SettingsButton.Click += (_, _) => ShowScreen(SettingsScreen);
        QuitButton.Click += (_, _) => Close();
        SettingsBack.Click += (_, _) => ShowScreen(MainScreen);
        PlayBack.Click += (_, _) => ShowScreen(MainScreen);
        CharacterBack.Click += (_, _) => ShowScreen(MainScreen);
        PlayAsButton.Click += (_, _) => ShowFindWorld();
        FindWorldBack.Click += (_, _) => ShowScreen(CharacterScreen);
        HostButton.Click += async (_, _) => await HostAndPlay();
        JoinButton.Click += async (_, _) => await JoinAndPlay();
        JoinAddress.KeyDown += async (_, e) => { if (e.Key == Key.Enter) { e.Handled = true; await JoinAndPlay(); } };
        SkyrimCopyOn.Click += (_, _) => ChangeSettings(() => settings.SkyrimFromModlist = false);
        SkyrimModlistOn.Click += async (_, _) =>
        {
            if (settings.SkyrimModlist.Length == 0 && !await PickModlist()) return;
            ChangeSettings(() => settings.SkyrimFromModlist = true);
        };
        SkyrimModlistPick.Click += async (_, _) => { if (await PickModlist()) ChangeSettings(() => settings.SkyrimFromModlist = true); };
        TogetherOn.Click += (_, _) => ChangeSettings(() => settings.SkyrimTogether = true);
        TogetherOff.Click += (_, _) => ChangeSettings(() => settings.SkyrimTogether = false);
        PrismOn.Click += (_, _) => ChangeSettings(() => settings.MinecraftPrism = true);
        PrismOff.Click += (_, _) => ChangeSettings(() => settings.MinecraftPrism = false);
        UpdateButton.Click += async (_, _) => await CheckOrUpdate();
        ShadersOn.Click += (_, _) => ChangeSettings(() => settings.MinecraftShaders = true);
        ShadersOff.Click += (_, _) => ChangeSettings(() => settings.MinecraftShaders = false);
        // The name friends see in a session (launcher L3a): kept on Enter or when the box loses focus; blank goes back to it.
        void KeepName()
        {
            var name = PlayerNameBox.Text?.Trim() ?? "";
            if (name.Length > 0 && name != settings.PlayerName) ChangeSettings(() => settings.PlayerName = name);
            PlayerNameBox.Text = settings.PlayerName;
        }
        PlayerNameBox.KeyDown += (_, e) => { if (e.Key == Key.Enter) { e.Handled = true; KeepName(); } };
        PlayerNameBox.LostFocus += (_, _) => KeepName();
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
            RefreshSession();
            // Test option (launcher L3a): "--host local" hosts at start on this PC only (joinable at 127.0.0.1), no game.
            if (Array.IndexOf(args, "--host") is var h and >= 0 && h + 1 < args.Length && args[h + 1] == "local")
                await sessionHost.Start(settings.PlayerName, TravellerOf(settings.CharacterGame), localOnly: true);
            var show = Array.IndexOf(args, "--show") is var i and >= 0 && i + 1 < args.Length ? args[i + 1] : "";
            if (show == "settings") ShowScreen(SettingsScreen);
            else if (show == "play") ShowScreen(PlayScreen);
            else if (show == "characters") ShowCharacters();
            else if (show == "findworld") { characters = Characters.FindAll(log); ShowFindWorld(); }
            else if (show == "setup") { ShowScreen(SetupScreen); await Task.Run(setup.CheckAll); }
            // Test option (launcher L6b): "--setup-all" presses SET UP ALL at start (with --setup-source and --instance 2).
            if (args.Contains("--setup-all")) { ShowScreen(SetupScreen); await SetUpAll(); }
            // Test option (launcher L4b): "--run <hub command>" types that hub command 8 seconds after start (for example
            // "where minecraft" on a hosting launcher, so its joiners follow without games).
            if (Array.IndexOf(args, "--run") is var rn and >= 0 && rn + 1 < args.Length)
            {
                var command = args[rn + 1];
                var delay = Array.IndexOf(args, "--run-delay") is var rd and >= 0 && rd + 1 < args.Length && int.TryParse(args[rd + 1], out var s) ? s : 8;
                _ = Task.Run(async () => { await Task.Delay(delay * 1000); log.Write($"HUB > {command} (--run)"); await bridge.Hub.RunCommand(command); });
            }
            // Test option: "--setup-fix <line id>" presses that line's FIX (for example sample).
            if (Array.IndexOf(args, "--setup-fix") is var sf and >= 0 && sf + 1 < args.Length)
            {
                ShowScreen(SetupScreen);
                await Task.Run(setup.CheckAll);
                // "version" only with the DepotDownloader stand-in (RP2_DEPOTDOWNLOADER): a made-up sign-in, and the stand-in's
                // question is answered by itself after 3 seconds, as if typed.
                SteamSignIn? fake = null;
                if (args[sf + 1] == "version" && Environment.GetEnvironmentVariable("RP2_DEPOTDOWNLOADER") is { Length: > 0 })
                {
                    fake = new SteamSignIn(Qr: false, "tester", "not-a-password");
                    SteamPanel.IsVisible = true;
                    setup.Question += _ => Dispatcher.UIThread.Post(async () => { await Task.Delay(3000); SteamCode.Text = "TEST1"; SendSteamCode(); });
                }
                if (args[sf + 1] != "version" || fake != null) await setup.Fix(args[sf + 1], fake);
            }
            // Test option: "--setup-qr" presses QR CODE (the QR picture shows; nothing happens unless it is scanned).
            if (args.Contains("--setup-qr")) { ShowScreen(SetupScreen); await Task.Run(setup.CheckAll); SteamPanel.IsVisible = true; _ = FixVersion(new SteamSignIn(Qr: true)); }
            // Test option (launcher L3a): "--join <address>" joins a session at start, as JOIN does, without starting a game.
            if (Array.IndexOf(args, "--join") is var j and >= 0 && j + 1 < args.Length)
            {
                var error = await sessionClient.Join(args[j + 1], settings.PlayerName, TravellerOf(settings.CharacterGame));
                if (error != null) log.Write(error);
                ShowScreen(PlayScreen);
            }
            var ok = await bridge.Start();
            // Test option (launcher L4b-2): "--make-world <folder>" tells Minecraft to open that world, making it first if
            // missing (as a Dragonborn's first trip does); use with "--start minecraft" and no world.
            if (Array.IndexOf(args, "--make-world") is var mw and >= 0 && mw + 1 < args.Length)
                await bridge.Hub.SetStart("minecraft", new System.Text.Json.Nodes.JsonObject { ["type"] = "start", ["world"] = args[mw + 1], ["name"] = args[mw + 1] });
            // Test option (launcher L4a): "--start minecraft [world folder]" starts Minecraft as Play As Steve would.
            if (Array.IndexOf(args, "--start") is var st and >= 0 && st + 1 < args.Length && args[st + 1] == "minecraft")
            {
                ShowScreen(PlayScreen);
                games["minecraft"].Start(settings, st + 2 < args.Length && !args[st + 2].StartsWith("--", StringComparison.Ordinal) ? args[st + 2] : null, MinecraftTarget());
            }
            HubStatus.Text = ok ? $"HUB {BridgeServer.HubVersion}: GAMES CAN CONNECT" : "HUB NOT RUNNING: ANOTHER HUB HAS THE PORT. CLOSE IT AND RESTART.";
            HubStatus.Foreground = ok ? (IBrush)this.FindResource("Dim")! : (IBrush)this.FindResource("Red")!;
            log.Write($"Ready Player-2 launcher {BridgeServer.HubVersion}: {Install.Describe()}.");
            // Launcher 0.8.0: the installed launcher looks for a newer release once at start (Settings, CHECK FOR UPDATES).
            if (Install.Installed && Instance.Number == 1) await FindUpdate();
        };
        Closing += (_, _) =>
        {
            clock.Stop();
            setup.Stop();
            try { Task.Run(async () => { await sessionClient.Leave(); await sessionHost.Stop(); }).Wait(TimeSpan.FromSeconds(3)); }
            catch (AggregateException) { }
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
        // Launcher L4b: the player starts in their home game; a host's session says so, and joiners follow there.
        playing = character;
        bridge.Hub.SetLocation(character.Game);
        _ = sessionHost.SetHostWorld(character.Game);
        if (character.Game == "skyrim")
        {
            log.Write($"Playing as the Dragonborn {character.Name}; picked save: {save.Start} ({save.Name}, {save.Detail}).");
            log.Write("Skyrim's plugin loads that save itself once Skyrim's main menu is up (launcher L2b).");
            // Sent when Skyrim connects (at "data loaded"), or now if it is already running at its menu.
            _ = bridge.Hub.SetStart("skyrim", new System.Text.Json.Nodes.JsonObject { ["type"] = "start", ["save"] = save.Start });
            var (connect, ownServer) = SkyrimTarget();
            games["skyrim"].Start(settings, null, connect, ownServer);
        }
        else
        {
            log.Write($"Playing as Steve in the world {save.Start}.");
            games["minecraft"].Start(settings, save.Start, MinecraftTarget());
        }
    }

    /// <summary>
    /// Where Skyrim Together connects by itself (launcher L3b): the session's Skyrim server when joined (no local server
    /// then), this PC's own server when hosting, nothing outside a session.
    /// </summary>
    private (string? Connect, bool OwnServer) SkyrimTarget()
    {
        if (sessionClient.Current?.Worlds.FirstOrDefault(w => w.Game == "skyrim") is { } world) return (world.Address, false);
        if (sessionHost.Running) return ($"127.0.0.1:{SessionProtocol.SkyrimTogetherPort}", true);
        return (null, true);
    }

    /// <summary>
    /// Launcher L3c: the session's Minecraft world to join (its address) when this launcher has joined a session whose
    /// host has a Minecraft world open; otherwise null, and Minecraft opens the player's own world (hosting shares it).
    /// </summary>
    private string? MinecraftTarget()
    {
        if (sessionClient.Current is not { } s) return null;
        if (s.Worlds.FirstOrDefault(w => w.Game == "minecraft") is { Open: true } world) return world.Address;
        log.Write($"{s.Host}'s session has no Minecraft world open yet (the host is not in one), so Minecraft opens your own world, unshared.");
        return null;
    }

    // ---- Find World screen (launcher L3a; protocol/session.md) ----

    private static string TravellerOf(string homeGame) => homeGame == "skyrim" ? "dragonborn" : "steve";

    /// <summary>After PLAY AS: host your own session, or join a friend's.</summary>
    private void ShowFindWorld()
    {
        var addresses = SessionProtocol.LocalAddresses();
        HostAddresses.Text = addresses.Count == 0 ? "NO NETWORK ADDRESS FOUND" : string.Join("\n", addresses);
        HostStatus.Text = sessionHost.Running ? $"YOU ARE HOSTING ({sessionHost.Players.Count} PLAYER{(sessionHost.Players.Count == 1 ? "" : "S")})." : "";
        JoinAddress.Text = settings.JoinAddress;
        JoinStatus.Text = sessionClient.Joined ? $"IN {sessionClient.Current?.Host.ToUpperInvariant()}'S SESSION." : "";
        JoinStatus.Foreground = Brush("Dim");
        FindWorldHint.Text = Picked() is { } c ? $"PLAYING AS {c.Name.ToUpperInvariant()}. YOUR NAME IN A SESSION: {settings.PlayerName.ToUpperInvariant()}." : "";
        ShowScreen(FindWorldScreen);
    }

    private async Task HostAndPlay()
    {
        if (Picked() is not { } character) return;
        await sessionClient.Leave();
        if (!await sessionHost.Start(settings.PlayerName, TravellerOf(character.Game)))
        {
            HostStatus.Text = "COULD NOT HOST: ANOTHER LAUNCHER ON THIS PC IS HOSTING.";
            HostStatus.Foreground = Brush("Red");
            return;
        }
        PlayAsPicked();
    }

    private async Task JoinAndPlay()
    {
        if (Picked() is not { } character) return;
        var address = JoinAddress.Text?.Trim() ?? "";
        settings.JoinAddress = address;
        settings.Save();
        JoinStatus.Text = "LOOKING FOR THE SESSION...";
        JoinStatus.Foreground = Brush("Dim");
        JoinButton.IsEnabled = false;
        await sessionHost.Stop();
        var error = await sessionClient.Join(address, settings.PlayerName, TravellerOf(character.Game));
        JoinButton.IsEnabled = true;
        if (error != null)
        {
            JoinStatus.Text = error.ToUpperInvariant();
            JoinStatus.Foreground = Brush("Red");
            return;
        }
        log.Write("Skyrim Together connects to the session's Skyrim server by itself once your save is loaded (L3b); Minecraft joins the host's world when it is open (L3c).");
        PlayAsPicked();
        // A joiner joins the world the host is in now (DECIDED, owner, November 25, 2026).
        if (sessionClient.Current is { HostWorld.Length: > 0 } s && s.HostWorld != character.Game) _ = FollowHost(s.HostWorld);
    }

    // ---- Group travel (launcher L4b): a joiner follows the host ----

    /// <summary>The character being played (set by PLAY AS); trips and following use it.</summary>
    private Character? playing;

    /// <summary>
    /// Launcher L4b-2, start on travel: a trip leads to a game that is not running. A Dragonborn going to Minecraft gets
    /// his own world, made on his first trip and kept (DECIDED, owner, November 25 and 28, 2026). True once the player
    /// can move there (the game says ready).
    /// </summary>
    private async Task<bool> StartForTrip(string destination)
    {
        var game = games[destination];
        if (destination == "minecraft" && playing is { Game: "skyrim" } dragonborn)
        {
            var (folder, name) = DragonbornWorld(dragonborn);
            log.Write($"Starting Minecraft for {dragonborn.Name}'s trip: his own world \"{name}\" (folder {folder}; made now if this is his first trip).");
            await bridge.Hub.SetStart("minecraft", new System.Text.Json.Nodes.JsonObject { ["type"] = "start", ["world"] = folder, ["name"] = name });
            if (game.State is GameState.NotRunning or GameState.Failed)
                await Dispatcher.UIThread.InvokeAsync(() => game.Start(settings, null, null));
        }
        else if (destination == "skyrim" && playing is { Game: "minecraft" })
        {
            // L4b-4: Skyrim needs a game loaded before Skyrim Together can connect, so Steve's visits load his hidden
            // visitor character; the first visit has our plugin make him (a new game without the opening, saved).
            var hasVisitor = File.Exists(Path.Combine(Characters.SkyrimSaves, Characters.VisitorSave + ".ess"));
            var start = new System.Text.Json.Nodes.JsonObject { ["type"] = "start" };
            if (hasVisitor) start["save"] = Characters.VisitorSave;
            else { start["visitor"] = Characters.VisitorSave; start["cell"] = "Riverwood"; }
            log.Write(hasVisitor
                ? "Starting Skyrim for Steve's visit with his visitor character."
                : "Starting Skyrim for Steve's first visit: Skyrim makes his hidden visitor character (a new game in Riverwood, no opening) and saves it.");
            await bridge.Hub.SetStart("skyrim", start);
            if (game.State is GameState.NotRunning or GameState.Failed)
            {
                var (connect, ownServer) = SkyrimTarget();
                game.GoToLeader = !ownServer;  // joining someone's session: appear next to the host
                await Dispatcher.UIThread.InvokeAsync(() => game.Start(settings, null, connect, ownServer));
            }
        }
        else if (game.State is GameState.NotRunning or GameState.Failed) return false;
        // Prism's first start downloads Minecraft (about 2 minutes, launcher L4a), so allow 5.
        var deadline = DateTime.Now.AddMinutes(5);
        while (game.State != GameState.Ready)
        {
            if (game.State == GameState.Failed || DateTime.Now > deadline)
            {
                log.Write($"{destination} did not get ready for the trip ({game.Detail}).");
                return false;
            }
            await Task.Delay(1000);
        }
        return true;
    }

    /// <summary>The Dragonborn's own Minecraft world: a folder named after him (with a short tag from his character id, as
    /// two Dragonborns can share a name), and the name Minecraft shows.</summary>
    private static (string Folder, string Name) DragonbornWorld(Character dragonborn)
    {
        var safe = new string(dragonborn.Name.Select(c => Path.GetInvalidFileNameChars().Contains(c) || c is '\'' or '"' ? '_' : c).ToArray()).Trim();
        if (safe.Length == 0) safe = "Dragonborn";
        var tag = Convert.ToHexString(System.Security.Cryptography.SHA1.HashData(System.Text.Encoding.UTF8.GetBytes(dragonborn.Id)))[..6];
        return ($"RP2 {safe} {tag}", $"{dragonborn.Name}'s world");
    }

    private bool following;

    /// <summary>L4b-5: after a trip, a joiner that was not following its host has left the group: leave the session and
    /// host the world this player is in now.</summary>
    private async Task LeftAlone(string game)
    {
        if (following || !sessionClient.Joined || sessionClient.Current is not { } s || s.HostWorld == game) return;
        log.Write($"You travelled to {game} by yourself, so you leave {s.Host}'s group (the others stay with {s.Host}) and host your own session there; friends can join you.");
        await sessionClient.Leave();
        if (playing is { } p && await sessionHost.Start(settings.PlayerName, TravellerOf(p.Game)))
            await sessionHost.SetHostWorld(game);
        RefreshSession();
    }

    /// <summary>
    /// The host is now in <paramref name="game"/>: start that game here in the host's world if it is not running, wait until
    /// the player can move there, then make the same trip. Runs once at a time; if the host moves again meanwhile, this
    /// follows to the newest place.
    /// </summary>
    private async Task FollowHost(string game)
    {
        if (!sessionClient.Joined || following) return;
        following = true;
        try
        {
            for (var tries = 0; tries < 5; tries++)
            {
                var target = sessionClient.Current?.HostWorld is { Length: > 0 } h ? h : game;
                if (bridge.Hub.Location is null) { log.Write("Following: not playing yet, so nothing to follow."); return; }
                if (bridge.Hub.Location == target) return;
                var host = sessionClient.Current?.Host ?? "the host";
                log.Write($"FOLLOWING {host} to {target}.");
                SessionLine.Text = $"FOLLOWING {host.ToUpperInvariant()} TO {target.ToUpperInvariant()} ...";
                if (!await PrepareToFollow(target)) return;
                if (sessionClient.Current?.HostWorld != target) continue;  // the host moved on meanwhile
                if (await bridge.Hub.TripTo(target)) log.Write($"Followed {host} to {target}.");
                else log.Write($"Could not follow {host} to {target}: the trip did not run (see above).");
                return;
            }
        }
        finally
        {
            following = false;
            RefreshSession();
        }
    }

    /// <summary>Gets <paramref name="target"/> running in the host's world here. True when the trip can run.</summary>
    private async Task<bool> PrepareToFollow(string target)
    {
        var game = games[target];
        if (target == "minecraft")
        {
            // The host's Minecraft world: open once the host's Minecraft is in it (our mod shares it, L3c).
            var until = DateTime.Now.AddSeconds(60);
            SessionWorld? world;
            while ((world = sessionClient.Current?.Worlds.FirstOrDefault(w => w.Game == "minecraft")) is not { Open: true })
            {
                if (!sessionClient.Joined || DateTime.Now > until)
                {
                    log.Write("Following: the host's Minecraft world did not open within a minute, so Minecraft was not started.");
                    return false;
                }
                await Task.Delay(1000);
            }
            if (game.State is GameState.Connected or GameState.Ready)
            {
                if (game.Joined != world.Address)
                {
                    // L4b-3: our mod leaves the world it is in (saving it) and joins the host's (bridge message "join").
                    log.Write($"Following: Minecraft leaves its world and joins the host's at {world.Address}.");
                    game.Rejoined(world.Address);
                    await bridge.Hub.SendTo("minecraft", new System.Text.Json.Nodes.JsonObject { ["type"] = "join", ["address"] = world.Address });
                }
            }
            else if (game.State == GameState.Starting && game.Joined != world.Address)
            {
                log.Write("Following: Minecraft is still starting into another world; follow again once it is in.");
                return false;
            }
            else if (game.State != GameState.Starting) game.Start(settings, null, world.Address);
        }
        else if (game.State is GameState.NotRunning or GameState.Failed)
        {
            // Skyrim not running here means the player is Steve: his hidden visitor character (L4b-4), connected to the
            // host's Skyrim Together server (SkyrimTarget), then the trip.
            return await StartForTrip("skyrim");
        }
        // Wait until the player can move there (the game says ready; launcher L2b).
        var deadline = DateTime.Now.AddMinutes(3);
        while (game.State != GameState.Ready)
        {
            if (game.State == GameState.Failed || DateTime.Now > deadline || !sessionClient.Joined)
            {
                log.Write($"Following: {target} did not get ready ({game.Detail}).");
                return false;
            }
            await Task.Delay(1000);
        }
        return true;
    }

    /// <summary>The play screen's session line: hosting (with the address and players), joined, or playing alone.</summary>
    private void RefreshSession()
    {
        if (sessionHost.Running)
        {
            var addresses = SessionProtocol.LocalAddresses();
            SessionLine.Text = $"HOSTING. FRIENDS JOIN WITH {(addresses.Count > 0 ? string.Join(" OR ", addresses) : "THIS PC'S ADDRESS")}. " +
                $"PLAYERS: {string.Join(", ", sessionHost.Players.Select(p => p.Name.ToUpperInvariant()))}";
        }
        else if (sessionClient.Current is { } s)
            SessionLine.Text = $"IN {s.Host.ToUpperInvariant()}'S SESSION AT {sessionClient.HostAddress}. PLAYERS: " +
                string.Join(", ", s.Players.Select(p => p.Name.ToUpperInvariant())) + ". WORLDS: " +
                string.Join(", ", s.Worlds.Select(w => $"{w.Game.ToUpperInvariant()} {(w.Open ? "OPEN" : "CLOSED")}"));
        else SessionLine.Text = "NOT IN A SESSION. START on the other card is a test tool: today a trip needs both games running.";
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
            var (connect, ownServer) = SkyrimTarget();
            games["skyrim"].Start(settings, null, connect, ownServer);
        }
        else games["minecraft"].Start(settings, save?.Start, MinecraftTarget());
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

    // ---- Setup screen (launcher L6b; Setup.cs) ----

    private static readonly Dictionary<LineState, (string Tag, string Colour)> LineLook = new()
    {
        [LineState.Checking] = ("..", "Dim"),
        [LineState.Done] = ("OK", "Green"),
        [LineState.Missing] = ("--", "Yellow"),
        [LineState.Working] = (">>", "Cyan"),
        [LineState.Failed] = ("!!", "Red"),
        [LineState.Waiting] = ("..", "Dim"),
    };

    private void RefreshSetup()
    {
        SetupLines.Children.Clear();
        foreach (var line in setup.Lines)
        {
            var look = LineLook[line.State];
            var colour = (IBrush)this.FindResource(look.Colour)!;
            var row = new Grid { ColumnDefinitions = new ColumnDefinitions("56,*,Auto") };
            row.Children.Add(new TextBlock { Classes = { "pixel" }, Text = look.Tag, Foreground = colour, VerticalAlignment = VerticalAlignment.Top });
            var words = new StackPanel { Spacing = 4 };
            words.Children.Add(new TextBlock { Classes = { "pixel" }, Text = line.Title, Foreground = colour });
            words.Children.Add(new TextBlock { Classes = { "pixel", "small" }, Text = line.Detail, TextWrapping = TextWrapping.Wrap });
            Grid.SetColumn(words, 1);
            row.Children.Add(words);
            if (line.CanFix && line.State is LineState.Missing or LineState.Failed)
            {
                var fix = new Button { Classes = { "arcade" }, Background = (IBrush)this.FindResource("Yellow")!, Content = "FIX",
                                       VerticalAlignment = VerticalAlignment.Top, Margin = new Avalonia.Thickness(16, 0, 0, 0) };
                var id = line.Id;
                fix.Click += async (_, _) => await FixLine(id);
                Grid.SetColumn(fix, 2);
                row.Children.Add(fix);
            }
            SetupLines.Children.Add(new Border { Background = (IBrush)this.FindResource("Panel")!, Padding = new Avalonia.Thickness(12, 8), Child = row });
        }
        SetupPlay.IsEnabled = setup.AllDone;
        SetupAll.IsEnabled = !settingUpAll && !setup.AllDone;
        SteamQr.IsEnabled = SteamSignIn.IsEnabled = setup.Line("version").State != LineState.Working;
        var version = setup.Line("version");
        if (version.State is LineState.Done) { SteamPanel.IsVisible = false; SteamQrView.Show(null); }
        if (version.State is not LineState.Working) { SteamQrView.IsVisible = false; SteamQuestionRow.IsVisible = false; }
        // While signing in, the box says what Steam says (approve on the phone, type the emailed code, downloading ...):
        // the line itself can be hidden under the box (owner, November 26: "says signing in and hasn't done anything").
        else { SteamPanel.IsVisible = true; SteamStatus.Text = version.Detail.ToUpperInvariant(); }
        SetupHint.Text = setup.AllDone ? "ALL SET. PRESS PLAY."
            : setup.Busy ? "WORKING. YOU CAN WATCH THE LINES; DO NOT CLOSE THE LAUNCHER."
            : "";
    }

    /// <summary>The 1.6.1170 line needs a Steam sign-in first: show the sign-in panel instead of fixing at once.</summary>
    private async Task FixLine(string id)
    {
        if (id == "version")
        {
            SteamPanel.IsVisible = true;
            SteamStatus.Text = "Choose QR CODE (the Steam app on your phone) or type your account name and password.";
            return;
        }
        await setup.Fix(id);
    }

    private async Task FixVersion(SteamSignIn how)
    {
        SteamStatus.Text = how.Qr ? "Asking Steam for a QR code ..." : "Signing in ...";
        await setup.Fix("version", how);
        var line = setup.Line("version");
        SteamStatus.Text = line.State == LineState.Done ? "Done: Skyrim 1.6.1170." : line.State == LineState.Failed ? $"Did not work: {line.Detail}" : "";
    }

    private async Task SignInWithPassword()
    {
        var user = SteamUser.Text?.Trim() ?? "";
        var password = SteamPassword.Text ?? "";
        if (user.Length == 0 || password.Length == 0) { SteamStatus.Text = "Type your Steam account name and password, or choose QR CODE."; return; }
        SteamPassword.Text = "";  // not kept in the window
        await FixVersion(new SteamSignIn(Qr: false, user, password));
    }

    private void SendSteamCode()
    {
        var code = SteamCode.Text?.Trim() ?? "";
        if (code.Length == 0) return;
        setup.Answer(code);
        SteamQuestionRow.IsVisible = false;
        SteamStatus.Text = "Code sent.";
    }

    /// <summary>Fixes every line that can fix itself, in order. The Steam sign-in needs the player, so for that line the
    /// sign-in panel opens and the other lines go on (SKSE and the files need only the copy).</summary>
    private bool settingUpAll;

    private async Task SetUpAll()
    {
        settingUpAll = true;
        RefreshSetup();
        try
        {
            foreach (var line in setup.Lines.ToList())
            {
                await Task.Run(setup.CheckAll);
                var now = setup.Line(line.Id);
                if (now.State is LineState.Done or LineState.Working || !now.CanFix) continue;
                if (now.Id == "version") { await FixLine("version"); continue; }
                await setup.Fix(now.Id);
                if (now.Id == "copy" && setup.Line("copy").State != LineState.Done) return;
            }
        }
        finally
        {
            settingUpAll = false;
            RefreshSetup();
        }
    }

    // ---- Updates (launcher 0.8.0; Updater.cs) ----

    private Updater.Release? newerRelease;

    /// <summary>First press: look for a newer release. Once one is found: download it, run its installer, close.</summary>
    private async Task CheckOrUpdate()
    {
        if (!Install.Installed)
        {
            UpdateStatus.Text = "DEVELOPMENT SETUP: THIS COPY RUNS FROM THE PROJECT FOLDER AND UPDATES WITH GIT.";
            return;
        }
        UpdateButton.IsEnabled = false;
        try
        {
            if (newerRelease is not { } release)
            {
                UpdateStatus.Text = "LOOKING ON GITHUB ...";
                await FindUpdate();
                return;
            }
            var path = await Updater.Download(release, s => Dispatcher.UIThread.Post(() => UpdateStatus.Text = s));
            UpdateStatus.Text = $"INSTALLING {release.Tag}. THE LAUNCHER CLOSES AND STARTS AGAIN BY ITSELF.";
            log.Write($"Update: installing {release.Tag} from {path}; the launcher closes now and the installer starts it again.");
            await Task.Delay(1500);
            Updater.RunInstaller(path);
            Close();
        }
        catch (Exception e) when (e is HttpRequestException or TaskCanceledException or IOException or InvalidOperationException or System.ComponentModel.Win32Exception)
        {
            UpdateStatus.Text = $"COULD NOT UPDATE: {e.Message.ToUpperInvariant()}";
            log.Write($"Update failed: {e.Message}");
        }
        finally { UpdateButton.IsEnabled = true; }
    }

    /// <summary>Asks GitHub for the newest release; shows the result in Settings and, when newer, on the main screen.</summary>
    private async Task FindUpdate()
    {
        try
        {
            var latest = await Updater.Latest();
            if (latest == null)
                UpdateStatus.Text = "NO RELEASE FOUND ON GITHUB (NONE PUBLISHED YET, OR THE REPOSITORY IS PRIVATE).";
            else if (latest.Version > Updater.Current)
            {
                newerRelease = latest;
                UpdateButton.Content = $"INSTALL {latest.Tag.ToUpperInvariant()}";
                UpdateStatus.Text = $"{latest.Tag.ToUpperInvariant()} IS OUT (YOU HAVE {BridgeServer.HubVersion}), {latest.Size >> 20} MB.";
                HubStatus.Text = $"UPDATE {latest.Tag.ToUpperInvariant()} IS OUT: SETTINGS, INSTALL.";
                log.Write($"Update: {latest.Tag} is out (this launcher is {BridgeServer.HubVersion}).");
            }
            else UpdateStatus.Text = $"UP TO DATE ({BridgeServer.HubVersion}).";
        }
        catch (Exception e) when (e is HttpRequestException or TaskCanceledException or System.Text.Json.JsonException)
        {
            UpdateStatus.Text = $"COULD NOT REACH GITHUB: {e.Message.ToUpperInvariant()}";
        }
    }

    private void ShowScreen(Control screen)
    {
        MainScreen.IsVisible = screen == MainScreen;
        SetupScreen.IsVisible = screen == SetupScreen;
        if (screen == SetupScreen) RefreshSetup();
        SettingsScreen.IsVisible = screen == SettingsScreen;
        CharacterScreen.IsVisible = screen == CharacterScreen;
        FindWorldScreen.IsVisible = screen == FindWorldScreen;
        PlayScreen.IsVisible = screen == PlayScreen;
        if (screen == PlayScreen) FlushLog(force: true);
    }

    private void ChangeSettings(Action change)
    {
        change();
        settings.Save();
        RefreshSettings();
    }

    /// <summary>Asks for the modlist's folder (the one with ModOrganizer.exe); true when a usable one was picked.</summary>
    private async Task<bool> PickModlist()
    {
        var start = settings.SkyrimModlist.Length > 0 ? settings.SkyrimModlist : Directory.Exists(@"C:\Modlists") ? @"C:\Modlists" : null;
        var options = new Avalonia.Platform.Storage.FolderPickerOpenOptions
        {
            Title = "The modlist's folder (where ModOrganizer.exe is)",
            SuggestedStartLocation = start != null ? await StorageProvider.TryGetFolderFromPathAsync(new Uri(start)) : null,
        };
        var picked = await StorageProvider.OpenFolderPickerAsync(options);
        if (picked.Count == 0 || Avalonia.Platform.Storage.StorageProviderExtensions.TryGetLocalPath(picked[0]) is not { } folder) return false;
        if (!Modlist.Looks(folder))
        {
            SkyrimModlistStatus.Text = $"NO MOD ORGANIZER 2 IN {folder.ToUpperInvariant()}: CHOOSE THE FOLDER WITH MODORGANIZER.EXE";
            return false;
        }
        settings.SkyrimModlist = folder;
        log.Write($"Skyrim modlist chosen: {folder}");
        return true;
    }

    private void RefreshSettings()
    {
        Mark(TogetherOn, settings.SkyrimTogether);
        Mark(TogetherOff, !settings.SkyrimTogether);
        Mark(PrismOn, settings.MinecraftPrism);
        Mark(PrismOff, !settings.MinecraftPrism);
        Mark(ShadersOn, settings.MinecraftShaders);
        Mark(ShadersOff, !settings.MinecraftShaders);
        Characters.UsePrism = settings.MinecraftPrism;
        Modlist.Folder = settings.SkyrimFromModlist && settings.SkyrimModlist.Length > 0 ? settings.SkyrimModlist : null;
        Mark(SkyrimCopyOn, Modlist.Folder == null);
        Mark(SkyrimModlistOn, Modlist.Folder != null);
        SkyrimModlistStatus.Text = settings.SkyrimModlist.Length == 0 ? "NO MODLIST CHOSEN YET"
            : Modlist.Problems(settings.SkyrimModlist) is { Count: > 0 } problems
                ? $"MODLIST {settings.SkyrimModlist.ToUpperInvariant()}: NOT READY ({string.Join("; ", problems).ToUpperInvariant()})"
                : $"MODLIST {settings.SkyrimModlist.ToUpperInvariant()}: READY (PROFILE {Modlist.Profile(settings.SkyrimModlist)?.ToUpperInvariant()})";
        if (!PlayerNameBox.IsFocused) PlayerNameBox.Text = settings.PlayerName;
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
