// The bridge (master design section 12, step 3; protocol/bridge.md) and trips between games (step 4a).
//
// Each game's adapter connects to ws://127.0.0.1:47682/bridge, says hello, and the hub passes its
// messages on to the other games. When a game reports that the player walked into a portal, the hub
// runs the trip: the destination game gets ready, the game being left goes to its safe home, and the
// destination's window comes to the front (GameWindows.cs). The hub also takes typed test commands
// (type "help" in the launcher's hub panel). Only this PC can connect (the hub listens on 127.0.0.1 only).
//
// Until launcher step L1 this ran as a console program (scripts/start-hub.cmd); it now runs inside the launcher window.

using System.Collections.Concurrent;
using System.Net.WebSockets;
using System.Text;
using System.Text.Json.Nodes;
using Microsoft.AspNetCore.Builder;
using Microsoft.AspNetCore.Hosting;
using Microsoft.AspNetCore.Http;
using Microsoft.Extensions.Logging;

namespace ReadyPlayer2.Launcher;

/// <summary>Runs the bridge's WebSocket server on 127.0.0.1.</summary>
sealed class BridgeServer(Log log)
{
    public static int Port => 47682 + Instance.Offset;  // a second test instance (--instance 2) uses 47692
    public const string ProtocolVersion = "0.2";
    public static readonly string HubVersion = typeof(BridgeServer).Assembly.GetName().Version?.ToString(3) ?? "0.3.0";

    private WebApplication? app;
    public Hub Hub { get; } = new(log, HubVersion, ProtocolVersion);

    /// <summary>Starts listening. Returns false (and logs why) when the port is taken, for example by another hub.</summary>
    public async Task<bool> Start()
    {
        var builder = WebApplication.CreateBuilder();
        builder.Logging.ClearProviders();  // the hub writes its own short log
        builder.WebHost.UseUrls($"http://127.0.0.1:{Port}");
        app = builder.Build();
        app.UseWebSockets(new WebSocketOptions { KeepAliveInterval = TimeSpan.FromSeconds(15) });
        app.Map("/bridge", async context =>
        {
            if (!context.WebSockets.IsWebSocketRequest)
            {
                context.Response.StatusCode = 400;
                await context.Response.WriteAsync("Ready Player-2 hub: connect with a WebSocket.");
                return;
            }
            using var socket = await context.WebSockets.AcceptWebSocketAsync();
            await Hub.Serve(socket, context.RequestAborted);
        });
        try
        {
            await app.StartAsync();
        }
        catch (IOException e)
        {
            log.Write($"Could not listen on port {Port}: {e.Message}");
            log.Write("Is another hub already running (the old \"RP2 1 - Hub\" window, or a second launcher)? Close it and start the launcher again.");
            app = null;
            return false;
        }
        log.Write($"Ready Player-2 hub {HubVersion} is running at ws://127.0.0.1:{Port}/bridge (bridge protocol {ProtocolVersion}).");
        log.Write($"Log file: {log.Path}");
        log.Write("Waiting for games to connect. Type \"help\" for test commands.");
        return true;
    }

    public async Task Stop()
    {
        if (app == null) return;
        log.Write("Hub stopping.");
        using var timeout = new CancellationTokenSource(TimeSpan.FromSeconds(2));
        await app.StopAsync(timeout.Token);
        app = null;
    }
}

/// <summary>The games connected right now, and the passing of messages between them.</summary>
sealed class Hub(Log log, string hubVersion, string protocolVersion)
{
    private readonly ConcurrentDictionary<string, Connection> games = new();
    private readonly ConcurrentDictionary<string, int> processIds = new();  // from hello, to find each game's window
    private readonly SemaphoreSlim tripGate = new(1, 1);  // one trip at a time
    private readonly ConcurrentDictionary<string, JsonObject> pendingStarts = new();  // launcher L2b: sent once the game connects

    /// <summary>A game said hello (its name, adapter version). Raised on a background thread.</summary>
    public event Action<string, string>? GameConnected;
    /// <summary>A game's connection ended. Raised on a background thread.</summary>
    public event Action<string>? GameDisconnected;
    /// <summary>A game said it is ready: the player is in the world and can move (launcher L2b). Raised on a background thread.</summary>
    public event Action<string>? GameReady;

    /// <summary>
    /// Who travels: "dragonborn" or "steve", picked on the character screen (launcher L2c). Sent with every trip leg, so
    /// each game knows whether its own character leaves or a visitor arrives. Null: nobody picked (step 4a behaviour).
    /// </summary>
    public string? Character { get; private set; }

    /// <summary>
    /// Group travel (launcher L4b): the game the player is in now. Set to the home game when a character starts playing,
    /// then to each trip's destination. Null: not playing yet.
    /// </summary>
    public string? Location { get; private set; }

    /// <summary>A trip ended in a new game (from, to). Raised on a background thread. The host's launcher tells its session.</summary>
    public event Action<string, string>? Travelled;

    public void SetLocation(string? game) => Location = game;

    /// <summary>Launcher L4b-2: starts a game that a trip leads to but is not running; true once the player could move
    /// there. Set by the launcher window.</summary>
    public Func<string, Task<bool>>? StartForTrip { get; set; }

    /// <summary>A trip from where the player is now to <paramref name="destination"/>, as if they walked into a portal
    /// (joiners following their host, launcher L4b). False when it could not run.</summary>
    public async Task<bool> TripTo(string destination)
    {
        var from = Location ?? (destination == "skyrim" ? "minecraft" : "skyrim");
        if (from == destination) return true;
        return await Trip(from, destination);
    }

    /// <summary>
    /// Sets who travels and tells every connected game ({"type":"traveller","character":...}), so a game can prepare the
    /// traveller's body before any world opens (Minecraft loads the Dragonborn's at its title screen). Games that connect
    /// later are told right after their welcome.
    /// </summary>
    public async Task SetCharacter(string? character)
    {
        Character = character;
        foreach (var (_, connection) in games) await connection.Send(TravellerMessage());
    }

    private JsonObject TravellerMessage() => new() { ["type"] = "traveller", ["from"] = "hub", ["character"] = Character };

    /// <summary>A game's world was opened to the session or closed (launcher L3c, {"type":"shared"}): game, open.</summary>
    public event Action<string, bool>? WorldShared;

    /// <summary>
    /// Launcher L3c: the port Minecraft opens the player's world on while this launcher hosts a session, 0 when it does not.
    /// Sent to Minecraft now and whenever it connects ({"type":"share","port":N}).
    /// </summary>
    public int SharePort { get; private set; }

    public async Task SetShare(int port)
    {
        if (port == SharePort) return;
        SharePort = port;
        if (games.TryGetValue("minecraft", out var connection)) await connection.Send(ShareMessage());
    }

    private JsonObject ShareMessage() => new() { ["type"] = "share", ["from"] = "hub", ["port"] = SharePort };

    public bool IsConnected(string game) => games.ContainsKey(game);

    /// <summary>Sends one message from the hub to a connected game (for example Minecraft's "join", launcher L4b-3).
    /// False when that game is not connected.</summary>
    public async Task<bool> SendTo(string game, JsonObject message)
    {
        if (!games.TryGetValue(game, out var connection)) return false;
        message["from"] = "hub";
        log.Write($"hub -> {game}: {message.ToJsonString()}");
        await connection.Send(message);
        return true;
    }

    /// <summary>
    /// How a game should start (launcher L2b; protocol/launcher-adapter.md, section 3), for example Skyrim's
    /// {"type":"start","save":"..."}: sent as soon as the game connects, or now if it already is. Null forgets it.
    /// </summary>
    public async Task SetStart(string game, JsonObject? start)
    {
        if (start == null)
        {
            pendingStarts.TryRemove(game, out _);
            return;
        }
        if (games.TryGetValue(game, out var connection))
        {
            log.Write($"Telling {game} how to start: {start.ToJsonString()}");
            await connection.Send(start);
        }
        else pendingStarts[game] = start;
    }

    public async Task Serve(WebSocket socket, CancellationToken stop)
    {
        var connection = new Connection(socket);
        string? game = null;
        try
        {
            // The first message must be hello.
            using var helloTimeout = CancellationTokenSource.CreateLinkedTokenSource(stop);
            helloTimeout.CancelAfter(TimeSpan.FromSeconds(10));
            var hello = await connection.Receive(helloTimeout.Token);
            if (hello?["type"]?.GetValue<string>() != "hello" || hello["game"]?.GetValue<string>() is not { Length: > 0 } name)
            {
                log.Write($"A connection did not start with hello; closing it. It sent: {hello?.ToJsonString() ?? "nothing"}");
                return;
            }
            game = name;
            var theirProtocol = hello["protocol"]?.GetValue<string>();
            if (theirProtocol != protocolVersion)
                log.Write($"Note: {game} speaks bridge protocol {theirProtocol}, the hub speaks {protocolVersion}.");

            if (games.TryRemove(game, out var old))
            {
                log.Write($"{game} connected again; dropping its old connection.");
                await old.Close();
            }
            var peers = new JsonArray(games.Keys.Select(k => (JsonNode)k).ToArray());
            games[game] = connection;
            if (hello["pid"] is JsonValue pidValue && pidValue.TryGetValue<int>(out var pid)) processIds[game] = pid;
            else processIds.TryRemove(game, out _);
            var adapterVersion = hello["adapter_version"]?.GetValue<string>() ?? "?";
            log.Write($"CONNECTED: {game} (adapter {adapterVersion}). Games connected: {Names()}");
            GameConnected?.Invoke(game, adapterVersion);
            await connection.Send(new JsonObject { ["type"] = "welcome", ["hub_version"] = hubVersion, ["peers"] = peers });
            if (Character != null) await connection.Send(TravellerMessage());
            if (game == "minecraft") await connection.Send(ShareMessage());
            if (pendingStarts.TryRemove(game, out var start))
            {
                log.Write($"Telling {game} how to start: {start.ToJsonString()}");
                await connection.Send(start);
            }
            await SendToOthers(game, new JsonObject { ["type"] = "peer", ["game"] = game, ["connected"] = true });

            while (await connection.Receive(stop) is { } message)
            {
                log.Write($"{game} -> {message.ToJsonString()}");
                await Route(game, message);
            }
        }
        catch (Exception e) when (e is WebSocketException or OperationCanceledException or System.Text.Json.JsonException)
        {
            log.Write($"Connection {(game ?? "(before hello)")} ended: {e.Message}");
        }
        finally
        {
            if (game != null && games.TryRemove(new KeyValuePair<string, Connection>(game, connection)))
            {
                log.Write($"DISCONNECTED: {game}. Games connected: {Names()}");
                GameDisconnected?.Invoke(game);
                await SendToOthers(game, new JsonObject { ["type"] = "peer", ["game"] = game, ["connected"] = false });
            }
        }
    }

    /// <summary>Passes a message on to the game named in "to" (or every other game for "all").</summary>
    private async Task Route(string from, JsonObject message)
    {
        var type = message["type"]?.GetValue<string>();
        var to = message["to"]?.GetValue<string>();
        if (type == "hello") return;
        if (type == "ready")
        {
            GameReady?.Invoke(from);
            return;
        }
        if (type == "visitor_saved")
        {
            // Launcher L4b-4: Skyrim made and saved Steve's hidden visitor character; later visits load it.
            log.Write($"Skyrim saved Steve's visitor character as {message["save"]?.GetValue<string>()}.");
            return;
        }
        if (type == "shared")
        {
            WorldShared?.Invoke(from, message["open"]?.GetValue<bool>() ?? false);
            return;
        }
        if (type == "portal")
        {
            // Not awaited: a trip may wait minutes for a game to start (L4b-2), and this game's messages must keep flowing.
            if (message["destination"]?.GetValue<string>() is { Length: > 0 } destination)
                _ = Task.Run(async () =>
                {
                    try { await Trip(from, destination); }
                    catch (Exception e) when (e is WebSocketException or ObjectDisposedException or InvalidOperationException) { log.Write($"  TRIP {from} -> {destination} stopped: {e.Message}"); }
                });
            else log.Write($"  (portal from {from} has no destination)");
            return;
        }
        if (to == null)
        {
            log.Write($"  (message from {from} has no \"to\"; nothing to pass on)");
            return;
        }
        message["from"] = from;
        if (to == "all")
        {
            await SendToOthers(from, message);
        }
        else if (games.TryGetValue(to, out var target))
        {
            await target.Send(message);
        }
        else if (games.TryGetValue(from, out var sender))
        {
            log.Write($"  ({to} is not connected; told {from})");
            await sender.Send(new JsonObject { ["type"] = "error", ["text"] = $"{to} is not connected to the hub" });
        }
    }

    /// <summary>
    /// The player walked into a portal in <paramref name="from"/> leading to <paramref name="destination"/>
    /// (protocol/bridge.md, "Trips"). Each game decides for itself how to arrive and how to depart.
    /// </summary>
    private async Task<bool> Trip(string from, string destination)
    {
        if (from == destination)
        {
            log.Write($"  TRIP refused: {from} is already the destination");
            return false;
        }
        // Launcher L4b-2, start on travel: the launcher starts a game that is not running (and waits until the player
        // could move there) before the trip goes on.
        if (!games.ContainsKey(destination) && StartForTrip is { } start)
        {
            log.Write($"TRIP {from} -> {destination}: {destination} is not running; starting it first.");
            if (games.TryGetValue(from, out var waiting))
                await waiting.Send(new JsonObject { ["type"] = "notice", ["from"] = "hub", ["text"] = $"Starting {destination}; the trip follows when it is ready." });
            if (!await start(destination)) log.Write($"  {destination} could not be started for the trip.");
        }
        if (!games.TryGetValue(destination, out var target))
        {
            log.Write($"  TRIP {from} -> {destination} refused: {destination} is not connected");
            if (games.TryGetValue(from, out var sender))
                await sender.Send(new JsonObject { ["type"] = "error", ["text"] = $"The portal leads to {destination}, which is not running or not connected to the hub" });
            return false;
        }
        await tripGate.WaitAsync();
        try
        {
            log.Write($"TRIP {from} -> {destination}{(Character != null ? $" with {Character}" : "")}");
            // The destination gets ready first, so the player never arrives in a game still in background mode.
            await target.Send(new JsonObject { ["type"] = "trip", ["from"] = "hub", ["leg"] = "arrive", ["other"] = from, ["character"] = Character });
            if (games.TryGetValue(from, out var source))
                await source.Send(new JsonObject { ["type"] = "trip", ["from"] = "hub", ["leg"] = "depart", ["other"] = destination, ["character"] = Character });
            // Give the game being left a moment to enter background mode before it loses focus, so
            // Minecraft does not open its pause menu (which would pause a single-player world).
            await Task.Delay(TimeSpan.FromMilliseconds(500));
            SwapWindows(from, destination);
            Location = destination;
        }
        finally { tripGate.Release(); }
        Travelled?.Invoke(from, destination);
        return true;
    }

    private void SwapWindows(string from, string destination)
    {
        if (!processIds.TryGetValue(destination, out var toPid))
        {
            log.Write($"  {destination} did not send its process id, so its window cannot be brought to the front");
            return;
        }
        var toWindow = GameWindows.MainWindow(toPid);
        if (toWindow == IntPtr.Zero)
        {
            log.Write($"  could not find {destination}'s window (process {toPid})");
            return;
        }
        var how = GameWindows.BringToFront(toWindow);
        log.Write(how == null ? $"  could not bring {destination}'s window to the front (Windows refused)" : $"  {destination}'s window is in front ({how}); {from} stays behind it");
        // The game left behind is not minimized: restoring a minimized borderless Skyrim left the Windows
        // pointer showing over the game (owner's 4a test). Staying behind is the same as an Alt-Tab, which
        // both games handle themselves; their background modes already cut their cost.
    }

    private async Task SendToOthers(string except, JsonObject message)
    {
        foreach (var (name, connection) in games)
            if (name != except) await connection.Send(message.DeepClone().AsObject());
    }

    private string Names() => games.IsEmpty ? "none" : string.Join(", ", games.Keys.Order());

    /// <summary>Runs one typed command. Returns false to quit.</summary>
    public async Task<bool> RunCommand(string line)
    {
        var parts = line.Split(' ', 3, StringSplitOptions.RemoveEmptyEntries);
        if (parts.Length == 0) return true;
        JsonObject? message = null;
        switch (parts[0].ToLowerInvariant())
        {
            case "quit" or "exit":
                return false;
            case "list":
                log.Write($"Games connected: {Names()}");
                return true;
            case "say" when parts.Length == 3:
                message = new JsonObject { ["type"] = "notice", ["to"] = parts[1], ["text"] = parts[2] };
                break;
            case "travel" when parts.Length == 3 && parts[2] is "away" or "back":
                message = new JsonObject { ["type"] = "travel", ["to"] = parts[1], ["direction"] = parts[2] };
                break;
            case "portal" when parts.Length == 3:
                log.Write($"hub: as if the player walked into a portal in {parts[1]} leading to {parts[2]}");
                await Trip(parts[1], parts[2]);
                return true;
            case "where" when parts.Length == 2:
                // Test (launcher L4b): as if a trip had just ended in that game, without games: a hosting launcher
                // tells its session, so joiners follow.
                var was = Location ?? "nowhere";
                Location = parts[1];
                log.Write($"hub: the player is now in {parts[1]} (test, no trip run)");
                Travelled?.Invoke(was, parts[1]);
                return true;
            case "join" when parts.Length == 2:
                // Test (launcher L4b-3): Minecraft leaves its world and joins the server at that address.
                message = new JsonObject { ["type"] = "join", ["to"] = "minecraft", ["address"] = parts[1] };
                break;
            case "bg" when parts.Length == 3 && parts[2] is "on" or "off":
                message = new JsonObject { ["type"] = "background", ["to"] = parts[1], ["on"] = parts[2] == "on" };
                break;
            default:
                log.Write("Commands:");
                log.Write("  list                          which games are connected");
                log.Write("  say <game|all> <text>         show a message in a game (games: minecraft, skyrim)");
                log.Write("  travel <game> away|back       send the character to the safe home, or back");
                log.Write("  bg <game> on|off              background mode on or off");
                log.Write("  portal <from> <to>            a trip, as if the player walked into a portal in <from>");
                log.Write("  where <game>                  test: as if a trip had ended in <game> (a host's joiners follow)");
                log.Write("  join <ip:port>                test: Minecraft leaves its world and joins that server");
                log.Write("  quit                          close the launcher (stops the hub)");
                return true;
        }
        message["from"] = "hub";
        var to = message["to"]!.GetValue<string>();
        log.Write($"hub -> {message.ToJsonString()}");
        if (to == "all") await SendToOthers("hub", message);
        else if (games.TryGetValue(to, out var target)) await target.Send(message);
        else log.Write($"  {to} is not connected. Games connected: {Names()}");
        return true;
    }
}

/// <summary>One adapter's WebSocket. Sends are queued one at a time, as WebSockets require.</summary>
sealed class Connection(WebSocket socket)
{
    private const int MaxMessageBytes = 64 * 1024;
    private readonly SemaphoreSlim sending = new(1, 1);

    /// <summary>The next message, or null when the connection closes.</summary>
    public async Task<JsonObject?> Receive(CancellationToken stop)
    {
        var buffer = new byte[4096];
        using var whole = new MemoryStream();
        while (true)
        {
            var result = await socket.ReceiveAsync(buffer, stop);
            if (result.MessageType == WebSocketMessageType.Close) return null;
            whole.Write(buffer, 0, result.Count);
            if (whole.Length > MaxMessageBytes) throw new WebSocketException("message too large");
            if (!result.EndOfMessage) continue;
            if (result.MessageType != WebSocketMessageType.Text) { whole.SetLength(0); continue; }
            JsonNode? parsed = null;
            try { parsed = JsonNode.Parse(whole.ToArray()); }
            catch (System.Text.Json.JsonException) { }
            if (parsed is JsonObject message && message["type"] is not null) return message;
            whole.SetLength(0);  // not a bridge message; ignore it
        }
    }

    public async Task Send(JsonObject message)
    {
        var bytes = Encoding.UTF8.GetBytes(message.ToJsonString());
        await sending.WaitAsync();
        try
        {
            if (socket.State == WebSocketState.Open)
                await socket.SendAsync(bytes, WebSocketMessageType.Text, true, CancellationToken.None);
        }
        catch (WebSocketException) { }  // the receive loop notices and cleans up
        finally { sending.Release(); }
    }

    public async Task Close()
    {
        try { await socket.CloseAsync(WebSocketCloseStatus.NormalClosure, "replaced", CancellationToken.None); }
        catch (WebSocketException) { }
    }
}

/// <summary>Writes each line with the time to the log file, and passes it to the launcher's hub panel.</summary>
sealed class Log
{
    private readonly object gate = new();
    private readonly StreamWriter file;
    public string Path { get; }

    /// <summary>Each stamped line, raised on whichever thread wrote it.</summary>
    public event Action<string>? Line;

    public Log(string path)
    {
        Path = path;
        Directory.CreateDirectory(System.IO.Path.GetDirectoryName(path)!);
        file = new StreamWriter(path, append: false) { AutoFlush = true };
    }

    public void Write(string line)
    {
        var stamped = $"[{DateTime.Now:HH:mm:ss}] {line}";
        lock (gate) file.WriteLine(stamped);
        Line?.Invoke(stamped);
    }
}
