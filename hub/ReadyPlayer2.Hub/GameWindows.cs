// Bringing a game's window to the front during a trip (master design section 12, step 4a).
//
// Windows only lets a program take the front if the program in front allows it. The game the player
// is leaving calls AllowSetForegroundWindow before it reports the portal, so the hub may then bring the
// destination forward. When that permission is missing (for example a trip typed in the hub window),
// the hub falls back to the common workaround of a simulated Alt key press, which Windows counts as
// input and which lifts the lock.

using System.Runtime.InteropServices;

static class GameWindows
{
    /// <summary>The process's largest visible top-level window, or zero.</summary>
    public static IntPtr MainWindow(int processId)
    {
        IntPtr best = IntPtr.Zero;
        long bestArea = 0;
        EnumWindows((window, _) =>
        {
            GetWindowThreadProcessId(window, out var pid);
            if (pid != processId || !IsWindowVisible(window) || GetWindow(window, GwOwner) != IntPtr.Zero) return true;
            GetWindowRect(window, out var r);
            long area = IsIconic(window) ? 1 : (long)(r.Right - r.Left) * (r.Bottom - r.Top);
            if (area >= bestArea) { best = window; bestArea = area; }
            return true;
        }, IntPtr.Zero);
        return best;
    }

    /// <summary>Restores and focuses the window. Returns how it worked, or null if Windows refused.</summary>
    public static string? BringToFront(IntPtr window)
    {
        if (IsIconic(window)) ShowWindow(window, SwRestore);
        if (SetForegroundWindow(window) && GetForegroundWindow() == window) return "allowed by the game left behind";
        keybd_event(VkMenu, 0, 0, UIntPtr.Zero);
        keybd_event(VkMenu, 0, KeyeventfKeyup, UIntPtr.Zero);
        if (SetForegroundWindow(window) && GetForegroundWindow() == window) return "after the Alt key workaround";
        return null;
    }

    public static void Minimize(IntPtr window) => ShowWindow(window, SwMinimize);

    private const uint GwOwner = 4;
    private const int SwMinimize = 6;
    private const int SwRestore = 9;
    private const byte VkMenu = 0x12;
    private const uint KeyeventfKeyup = 2;

    [StructLayout(LayoutKind.Sequential)]
    private struct Rect { public int Left, Top, Right, Bottom; }

    private delegate bool EnumWindowsProc(IntPtr window, IntPtr param);

    [DllImport("user32.dll")] private static extern bool EnumWindows(EnumWindowsProc callback, IntPtr param);
    [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr window, out int processId);
    [DllImport("user32.dll")] private static extern bool IsWindowVisible(IntPtr window);
    [DllImport("user32.dll")] private static extern bool IsIconic(IntPtr window);
    [DllImport("user32.dll")] private static extern IntPtr GetWindow(IntPtr window, uint command);
    [DllImport("user32.dll")] private static extern bool GetWindowRect(IntPtr window, out Rect rect);
    [DllImport("user32.dll")] private static extern bool ShowWindow(IntPtr window, int command);
    [DllImport("user32.dll")] private static extern bool SetForegroundWindow(IntPtr window);
    [DllImport("user32.dll")] private static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] private static extern void keybd_event(byte key, byte scan, uint flags, UIntPtr extra);
}
