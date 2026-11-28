// The play session between launchers on different PCs (launcher step L3a; protocol/session.md; master design section 5,
// phase 1: the host's launcher runs the session, friends join by the host's IP address, DECIDED November 24, 2026).
//
// SessionHost listens on port 47683 on every network address of this PC while the player hosts; SessionClient joins
// another launcher's session. Both use the bridge's Connection helper (one JSON object per WebSocket text frame).
// The game servers themselves (Skyrim Together's, Minecraft's) are told apart by address only; connecting the games to
// them: L3b (Skyrim Together's --connect) and L3c (our mod opens the host's Minecraft world; joiners quick-play into it).

using System.Collections.Concurrent;
using System.Diagnostics;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Net.WebSockets;
using System.Text.Json.Nodes;
using Microsoft.AspNetCore.Builder;
using Microsoft.AspNetCore.Hosting;
using Microsoft.AspNetCore.Http;
using Microsoft.Extensions.Logging;

namespace ReadyPlayer2.Launcher;

/// <summary>
/// Test option "--instance N" (N 2 or more): a second launcher on the same PC, with its own ports (+10 per instance) and
/// its own folder for settings and logs, so joining can be checked on one PC. Games always talk to instance 1.
/// </summary>
static class Instance
{
    public static int Number { get; set; } = 1;
    public static int Offset => (Number - 1) * 10;
}

sealed record SessionPlayer(string Name, string Character);
sealed record SessionWorld(string Game, string Address, bool Open);
/// <param name="HostWorld">Launcher L4b: the game the host is in now ("skyrim", "minecraft", or "" before the host plays).</param>
sealed record SessionInfo(string Host, IReadOnlyList<SessionPlayer> Players, IReadOnlyList<SessionWorld> Worlds, string HostWorld = "");

static class SessionProtocol
{
    public const string Version = "0.2";  // 0.2: host_world (launcher L4b, group travel)
    public const int BasePort = 47683;
    public const int SkyrimTogetherPort = 10578;  // its default (STServer.ini)
    public const int MinecraftLanPort = 25565;    // our mod opens the host's world on it (L3c)

    public static JsonObject ToJson(SessionInfo s) => new()
    {
        ["type"] = "session",
        ["host"] = s.Host,
        ["host_world"] = s.HostWorld,
        ["players"] = new JsonArray(s.Players.Select(p => (JsonNode)new JsonObject { ["name"] = p.Name, ["character"] = p.Character }).ToArray()),
        ["worlds"] = new JsonArray(s.Worlds.Select(w => (JsonNode)new JsonObject { ["game"] = w.Game, ["address"] = w.Address, ["open"] = w.Open }).ToArray()),
    };

    public static SessionInfo? FromJson(JsonObject m)
    {
        if (m["type"]?.GetValue<string>() != "session") return null;
        var players = (m["players"] as JsonArray ?? []).OfType<JsonObject>()
            .Select(p => new SessionPlayer(p["name"]?.GetValue<string>() ?? "?", p["character"]?.GetValue<string>() ?? "?")).ToList();
        var worlds = (m["worlds"] as JsonArray ?? []).OfType<JsonObject>()
            .Select(w => new SessionWorld(w["game"]?.GetValue<string>() ?? "?", w["address"]?.GetValue<string>() ?? "", w["open"]?.GetValue<bool>() ?? false)).ToList();
        return new SessionInfo(m["host"]?.GetValue<string>() ?? "?", players, worlds, m["host_world"]?.GetValue<string>() ?? "");
    }

    /// <summary>This PC's IPv4 addresses on its working network adapters (what friends type to join).</summary>
    public static List<string> LocalAddresses()
    {
        var found = new List<string>();
        foreach (var nic in NetworkInterface.GetAllNetworkInterfaces())
        {
            if (nic.OperationalStatus != OperationalStatus.Up || nic.NetworkInterfaceType is NetworkInterfaceType.Loopback or NetworkInterfaceType.Tunnel) continue;
            foreach (var a in nic.GetIPProperties().UnicastAddresses)
                if (a.Address.AddressFamily == AddressFamily.InterNetwork && !IPAddress.IsLoopback(a.Address)
                    && !a.Address.ToString().StartsWith("169.254.", StringComparison.Ordinal))  // no address from a router
                    found.Add(a.Address.ToString());
        }
        return found.Distinct().ToList();
    }
}

/// <summary>Runs this PC's session while the player hosts.</summary>
sealed class SessionHost(Log log)
{
    public static int Port => SessionProtocol.BasePort + Instance.Offset;

    private sealed record Joiner(Connection Connection, SessionPlayer Player, string LocalAddress);

    private WebApplication? app;
    private readonly ConcurrentDictionary<Guid, Joiner> joiners = new();
    private Timer? watch;
    private bool skyrimOpen;
    private bool minecraftOpen;  // set by our mod through the bridge (launcher L3c)
    private string hostName = "";
    private string hostCharacter = "";

    public bool Running => app != null;
    /// <summary>The players or worlds changed. Raised on a background thread.</summary>
    public event Action? Changed;

    public IReadOnlyList<SessionPlayer> Players =>
        [new SessionPlayer(hostName, hostCharacter), .. joiners.Values.Select(j => j.Player)];

    /// <summary>Starts hosting (or updates the host's character if already hosting). False when the port is taken.</summary>
    /// <param name="localOnly">Test option "--host local": listen on this PC only (no firewall question; joinable at 127.0.0.1).</param>
    public async Task<bool> Start(string name, string character, bool localOnly = false)
    {
        hostName = name;
        hostCharacter = character;
        if (app != null)
        {
            await Broadcast();
            return true;
        }
        var builder = WebApplication.CreateBuilder();
        builder.Logging.ClearProviders();
        builder.WebHost.UseUrls($"http://{(localOnly ? "127.0.0.1" : "0.0.0.0")}:{Port}");
        var web = builder.Build();
        web.UseWebSockets(new WebSocketOptions { KeepAliveInterval = TimeSpan.FromSeconds(15) });
        web.Map("/session", async context =>
        {
            if (!context.WebSockets.IsWebSocketRequest)
            {
                context.Response.StatusCode = 400;
                await context.Response.WriteAsync("Ready Player-2 session: connect with a WebSocket.");
                return;
            }
            using var socket = await context.WebSockets.AcceptWebSocketAsync();
            await Serve(socket, context.Connection.LocalIpAddress, context.Connection.RemoteIpAddress, context.RequestAborted);
        });
        try { await web.StartAsync(); }
        catch (IOException e)
        {
            log.Write($"Could not host: port {Port} is taken ({e.Message}). Is another launcher hosting on this PC?");
            return false;
        }
        app = web;
        skyrimOpen = SkyrimServerRunning();
        watch = new Timer(_ => _ = WatchWorlds(), null, TimeSpan.FromSeconds(3), TimeSpan.FromSeconds(3));
        var addresses = SessionProtocol.LocalAddresses();
        log.Write($"HOSTING a session on port {Port}. Friends on your network join with: {(addresses.Count > 0 ? string.Join(" or ", addresses) : "(no network address found)")}");
        log.Write("If Windows asks whether to allow Ready Player-2 through the firewall, allow it on private networks.");
        Changed?.Invoke();
        return true;
    }

    public async Task Stop()
    {
        if (app == null) return;
        watch?.Dispose();
        foreach (var j in joiners.Values) await j.Connection.Close();
        joiners.Clear();
        using var timeout = new CancellationTokenSource(TimeSpan.FromSeconds(2));
        await app.StopAsync(timeout.Token);
        app = null;
        log.Write("Stopped hosting.");
        Changed?.Invoke();
    }

    /// <summary>The session as a joiner who reached this PC at <paramref name="localAddress"/> sees it.</summary>
    public SessionInfo Snapshot(string localAddress) => new(hostName, Players,
    [
        new SessionWorld("skyrim", $"{localAddress}:{SessionProtocol.SkyrimTogetherPort}", skyrimOpen),
        new SessionWorld("minecraft", $"{localAddress}:{SessionProtocol.MinecraftLanPort}", minecraftOpen),
    ], hostWorld);

    private string hostWorld = "";

    /// <summary>Launcher L4b: the host is now in <paramref name="game"/> (its home game when it starts playing, then each
    /// trip's destination). Joiners follow (sessions follow the host, DECIDED, owner, November 25, 2026).</summary>
    public async Task SetHostWorld(string game)
    {
        if (game == hostWorld) return;
        hostWorld = game;
        if (app == null) return;
        log.Write($"Session: the host is now in {game}; joiners follow.");
        Changed?.Invoke();
        await Broadcast();
    }

    /// <summary>Launcher L3c: our mod opened (or closed) the host's Minecraft world to the session.</summary>
    public async Task SetMinecraftOpen(bool open)
    {
        if (open == minecraftOpen) return;
        minecraftOpen = open;
        log.Write($"Session: the Minecraft world is {(open ? $"open (port {SessionProtocol.MinecraftLanPort})" : "closed")}.");
        Changed?.Invoke();
        await Broadcast();
    }

    private async Task Serve(WebSocket socket, IPAddress? local, IPAddress? remote, CancellationToken stop)
    {
        var connection = new Connection(socket);
        var id = Guid.NewGuid();
        var localAddress = local is null ? "127.0.0.1" : (local.IsIPv4MappedToIPv6 ? local.MapToIPv4() : local).ToString();
        try
        {
            using var first = CancellationTokenSource.CreateLinkedTokenSource(stop);
            first.CancelAfter(TimeSpan.FromSeconds(10));
            var join = await connection.Receive(first.Token);
            if (join?["type"]?.GetValue<string>() != "join")
            {
                log.Write($"A session connection from {remote} did not start with join; closed.");
                return;
            }
            var protocol = join["protocol"]?.GetValue<string>();
            var player = new SessionPlayer(join["name"]?.GetValue<string>() ?? "?", join["character"]?.GetValue<string>() ?? "?");
            if (protocol != SessionProtocol.Version)
            {
                log.Write($"{player.Name} ({remote}) speaks session protocol {protocol}; this launcher speaks {SessionProtocol.Version}. Refused.");
                await connection.Send(new JsonObject { ["type"] = "refused", ["text"] = $"The host's launcher speaks session protocol {SessionProtocol.Version}, yours {protocol}. Update both to the same version." });
                return;
            }
            joiners[id] = new Joiner(connection, player, localAddress);
            log.Write($"JOINED: {player.Name} as {player.Character} (from {remote}). Players: {string.Join(", ", Players.Select(p => p.Name))}");
            Changed?.Invoke();
            await Broadcast();
            while (await connection.Receive(stop) is not null) { }  // joiners send nothing else in version 0.1
        }
        catch (Exception e) when (e is WebSocketException or OperationCanceledException or IOException) { }
        finally
        {
            if (joiners.TryRemove(id, out var gone))
            {
                log.Write($"LEFT: {gone.Player.Name}. Players: {string.Join(", ", Players.Select(p => p.Name))}");
                Changed?.Invoke();
                await Broadcast();
            }
        }
    }

    private async Task Broadcast()
    {
        foreach (var j in joiners.Values) await j.Connection.Send(SessionProtocol.ToJson(Snapshot(j.LocalAddress)));
    }

    private async Task WatchWorlds()
    {
        var now = SkyrimServerRunning();
        if (now == skyrimOpen) return;
        skyrimOpen = now;
        log.Write($"Session: the Skyrim world is {(now ? "open" : "closed")} (Skyrim Together's server {(now ? "running" : "stopped")}).");
        Changed?.Invoke();
        await Broadcast();
    }

    private static bool SkyrimServerRunning() => Process.GetProcessesByName("SkyrimTogetherServer").Length > 0;
}

/// <summary>This launcher's place in a friend's session.</summary>
sealed class SessionClient(Log log)
{
    private ClientWebSocket? socket;
    private Connection? connection;

    public SessionInfo? Current { get; private set; }
    public string? HostAddress { get; private set; }
    public bool Joined => connection != null;
    /// <summary>The session changed or ended. Raised on a background thread.</summary>
    public event Action? Changed;
    /// <summary>Launcher L4b: the host went to another game (its name); this launcher follows. Raised on a background thread.</summary>
    public event Action<string>? HostTravelled;

    /// <summary>Joins the session at <paramref name="address"/> ("ip" or "ip:port"). Returns null, or why it failed.</summary>
    public async Task<string?> Join(string address, string name, string character)
    {
        await Leave();
        address = address.Trim();
        if (address.Length == 0) return "Type the address the host's launcher shows.";
        var hostPart = address;
        var port = SessionProtocol.BasePort;
        var colon = address.LastIndexOf(':');
        if (colon > 0 && int.TryParse(address[(colon + 1)..], out var p)) { hostPart = address[..colon]; port = p; }
        var ws = new ClientWebSocket();
        ws.Options.KeepAliveInterval = TimeSpan.FromSeconds(15);
        try
        {
            using var timeout = new CancellationTokenSource(TimeSpan.FromSeconds(5));
            await ws.ConnectAsync(new Uri($"ws://{hostPart}:{port}/session"), timeout.Token);
        }
        catch (Exception e) when (e is WebSocketException or OperationCanceledException or UriFormatException or HttpRequestException)
        {
            ws.Dispose();
            log.Write($"Could not reach a session at {hostPart}:{port}: {e.Message}");
            return $"No session found at {hostPart}:{port}. Is the host's launcher hosting, on the same network, and allowed through its firewall?";
        }
        var c = new Connection(ws);
        await c.Send(new JsonObject
        {
            ["type"] = "join", ["name"] = name, ["character"] = character,
            ["launcher_version"] = BridgeServer.HubVersion, ["protocol"] = SessionProtocol.Version,
        });
        JsonObject? first;
        try
        {
            using var timeout = new CancellationTokenSource(TimeSpan.FromSeconds(5));
            first = await c.Receive(timeout.Token);
        }
        catch (Exception e) when (e is WebSocketException or OperationCanceledException) { first = null; }
        if (first?["type"]?.GetValue<string>() == "refused")
        {
            ws.Dispose();
            return first["text"]?.GetValue<string>() ?? "The host refused.";
        }
        if (first is null || SessionProtocol.FromJson(first) is not { } info)
        {
            ws.Dispose();
            return "The host did not answer as a Ready Player-2 session.";
        }
        socket = ws;
        connection = c;
        HostAddress = $"{hostPart}:{port}";
        Current = info;
        log.Write($"JOINED {info.Host}'s session at {HostAddress}. {Describe(info)}");
        Changed?.Invoke();
        _ = Listen(c);
        return null;
    }

    public static string Describe(SessionInfo s) =>
        $"Players: {string.Join(", ", s.Players.Select(p => $"{p.Name} ({p.Character})"))}. Host in: {(s.HostWorld.Length > 0 ? s.HostWorld : "not playing yet")}. Worlds: " +
        string.Join(", ", s.Worlds.Select(w => $"{w.Game} at {w.Address} {(w.Open ? "open" : "closed")}"));

    private async Task Listen(Connection c)
    {
        try
        {
            while (await c.Receive(CancellationToken.None) is { } message)
                if (SessionProtocol.FromJson(message) is { } info)
                {
                    var before = Current?.HostWorld ?? "";
                    Current = info;
                    log.Write($"Session update. {Describe(info)}");
                    Changed?.Invoke();
                    if (info.HostWorld.Length > 0 && info.HostWorld != before)
                    {
                        log.Write($"{info.Host} travelled to {info.HostWorld}.");
                        HostTravelled?.Invoke(info.HostWorld);
                    }
                }
        }
        catch (Exception e) when (e is WebSocketException or OperationCanceledException) { }
        if (connection == c)
        {
            log.Write("The session ended (the host stopped hosting, closed the launcher, or the network dropped).");
            connection = null;
            Current = null;
            socket?.Dispose();
            socket = null;
            Changed?.Invoke();
        }
    }

    public async Task Leave()
    {
        if (connection is not { } c) return;
        connection = null;
        Current = null;
        await c.Close();
        socket?.Dispose();
        socket = null;
        log.Write("Left the session.");
        Changed?.Invoke();
    }
}
