// Ready Player-2 launcher and hub, version 0.3 (launcher step L1; docs/research/launcher-plan.md).
//
// The launcher window (MainWindow) holds the hub: the bridge between the game adapters on this PC and trips between
// games (Bridge.cs, protocol/bridge.md). Closing the window stops the hub. Its log is %LOCALAPPDATA%\ReadyPlayer2\hub.log.

using Avalonia;

namespace ReadyPlayer2.Launcher;

static class Program
{
    [STAThread]
    public static int Main(string[] args)
    {
        // Test option (launcher L3a): "--instance 2" runs a second launcher on this PC with its own ports and folder (Session.cs).
        var i = Array.IndexOf(args, "--instance");
        if (i >= 0 && i + 1 < args.Length && int.TryParse(args[i + 1], out var n) && n >= 1) Instance.Number = n;
        return BuildAvaloniaApp().StartWithClassicDesktopLifetime(args);
    }

    public static AppBuilder BuildAvaloniaApp() => AppBuilder.Configure<App>().UsePlatformDetect().LogToTrace();
}
