// Ready Player-2 hub, version 0.1: the bridge (master design section 12, step 3; protocol/bridge.md).
//
// Each game's adapter connects to ws://127.0.0.1:47682/bridge, says hello, and the hub passes its
// messages on to the other games. The hub also takes typed test commands (type "help").
// Only this PC can connect (the hub listens on 127.0.0.1 only).

using System.Collections.Concurrent;
using System.Net.WebSockets;
using System.Text;
using System.Text.Json.Nodes;

const int Port = 47682;
const string ProtocolVersion = "0.1";
var hubVersion = typeof(Hub).Assembly.GetName().Version?.ToString(3) ?? "0.1.0";

var logPath = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "ReadyPlayer2", "hub.log");
var log = new Log(logPath);
var hub = new Hub(log, hubVersion, ProtocolVersion);

var builder = WebApplication.CreateBuilder(args);
builder.Logging.ClearProviders();  // the hub writes its own short log
builder.WebHost.UseUrls($"http://127.0.0.1:{Port}");
var app = builder.Build();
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
    await hub.Serve(socket, context.RequestAborted);
});

try
{
    await app.StartAsync();
}
catch (IOException e)
{
    log.Write($"Could not listen on port {Port}: {e.Message}");
    log.Write("Is another hub already running? Close it and try again.");
    return 1;
}

log.Write($"Ready Player-2 hub {hubVersion} is running at ws://127.0.0.1:{Port}/bridge (bridge protocol {ProtocolVersion}).");
log.Write($"Log file: {logPath}");
log.Write("Waiting for games to connect. Type \"help\" for test commands.");

var quit = new TaskCompletionSource();
_ = Task.Run(async () =>
{
    // With no keyboard attached (input closed), keep running until stopped.
    while (Console.ReadLine() is { } line)
    {
        if (!await hub.RunCommand(line.Trim()))
        {
            quit.TrySetResult();
            break;
        }
    }
});
Console.CancelKeyPress += (_, e) => { e.Cancel = true; quit.TrySetResult(); };

await quit.Task;
log.Write("Hub stopping.");
await app.StopAsync();
return 0;

/// <summary>The games connected right now, and the passing of messages between them.</summary>
sealed class Hub(Log log, string hubVersion, string protocolVersion)
{
    private readonly ConcurrentDictionary<string, Connection> games = new();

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
            log.Write($"CONNECTED: {game} (adapter {hello["adapter_version"]?.GetValue<string>() ?? "?"}). Games connected: {Names()}");
            await connection.Send(new JsonObject { ["type"] = "welcome", ["hub_version"] = hubVersion, ["peers"] = peers });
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
            case "bg" when parts.Length == 3 && parts[2] is "on" or "off":
                message = new JsonObject { ["type"] = "background", ["to"] = parts[1], ["on"] = parts[2] == "on" };
                break;
            default:
                log.Write("Commands:");
                log.Write("  list                          which games are connected");
                log.Write("  say <game|all> <text>         show a message in a game (games: minecraft, skyrim)");
                log.Write("  travel <game> away|back       send the character to the safe home, or back");
                log.Write("  bg <game> on|off              background mode on or off");
                log.Write("  quit                          stop the hub");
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

/// <summary>Writes each line with the time, to the window and to the log file.</summary>
sealed class Log
{
    private readonly object gate = new();
    private readonly StreamWriter file;

    public Log(string path)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        file = new StreamWriter(path, append: false) { AutoFlush = true };
    }

    public void Write(string line)
    {
        var stamped = $"[{DateTime.Now:HH:mm:ss}] {line}";
        lock (gate)
        {
            Console.WriteLine(stamped);
            file.WriteLine(stamped);
        }
    }
}
