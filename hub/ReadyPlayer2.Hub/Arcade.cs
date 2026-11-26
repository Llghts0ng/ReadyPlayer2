// The launcher's drawn pixel art: a twinkling starfield behind every screen and a small portal sprite. Both are original
// and drawn in code (no image files), so nothing here comes from any game.

using Avalonia;
using Avalonia.Controls;
using Avalonia.Media;
using Avalonia.Threading;

namespace ReadyPlayer2.Launcher;

/// <summary>Square pixel stars on the night colour, snapped to a 4-pixel grid, slowly drifting and twinkling.</summary>
sealed class Starfield : Control
{
    private readonly record struct Star(double X, double Y, int Size, int Phase, double Speed, IBrush Brush);

    private static readonly IBrush Night = new SolidColorBrush(Color.Parse("#0B0B1E"));
    private static readonly IBrush[] Colours =
    [
        new SolidColorBrush(Color.Parse("#F4F1FF")), new SolidColorBrush(Color.Parse("#8C86B8")),
        new SolidColorBrush(Color.Parse("#3DE0FF")), new SolidColorBrush(Color.Parse("#FF3E8A")),
        new SolidColorBrush(Color.Parse("#FFE14D")),
    ];
    private readonly Star[] stars;
    private readonly DispatcherTimer timer;
    private int frame;

    public Starfield()
    {
        var random = new Random(2);  // the same sky every time
        stars = Enumerable.Range(0, 140).Select(i => new Star(
            random.NextDouble(), random.NextDouble(), random.Next(4) == 0 ? 8 : 4, random.Next(24),
            0.4 + random.NextDouble() * 1.2, Colours[i % 7 < 3 ? 0 : i % 7 < 5 ? 1 : 2 + i % 3])).ToArray();
        timer = new DispatcherTimer(TimeSpan.FromMilliseconds(120), DispatcherPriority.Background, (_, _) =>
        {
            frame++;
            InvalidateVisual();
        });
        AttachedToVisualTree += (_, _) => timer.Start();
        DetachedFromVisualTree += (_, _) => timer.Stop();
    }

    public override void Render(DrawingContext context)
    {
        var size = Bounds.Size;
        context.FillRectangle(Night, new Rect(size));
        foreach (var s in stars)
        {
            if ((frame + s.Phase) % 24 < 3) continue;  // a short twinkle: off for 3 frames in 24
            var x = (s.X * size.Width - frame * s.Speed) % size.Width;
            if (x < 0) x += size.Width;
            var px = Math.Floor(x / 4) * 4;
            var py = Math.Floor(s.Y * size.Height / 4) * 4;
            context.FillRectangle(s.Brush, new Rect(px, py, s.Size, s.Size));
        }
    }
}

/// <summary>A 16 x 16 portal sprite, drawn from a character map; its rim colours swap to shimmer.</summary>
sealed class PortalSprite : Control
{
    // X outline, O purple rim, C cyan, W white, v inside, * spark, . empty.
    private static readonly string[] Map =
    [
        "....XXXXXXXX....",
        "..XXOOOOOOOOXX..",
        ".XOOCCCCCCCCOOX.",
        ".XOCCWWWWWWCCOX.",
        "XOCCWvvvvvvWCCOX",
        "XOCWvv*vvvvvWCOX",
        "XOCWvvvvvvvvWCOX",
        "XOCWvvvv*vvvWCOX",
        "XOCWvvvvvvvvWCOX",
        "XOCWv*vvvvvvWCOX",
        "XOCWvvvvvv*vWCOX",
        "XOCCWvvvvvvWCCOX",
        ".XOCCWWWWWWCCOX.",
        ".XOOCCCCCCCCOOX.",
        "..XXOOOOOOOOXX..",
        "....XXXXXXXX....",
    ];

    public static readonly StyledProperty<double> PixelSizeProperty =
        AvaloniaProperty.Register<PortalSprite, double>(nameof(PixelSize), 6);

    public double PixelSize
    {
        get => GetValue(PixelSizeProperty);
        set => SetValue(PixelSizeProperty, value);
    }

    private readonly DispatcherTimer timer;
    private int frame;

    public PortalSprite()
    {
        timer = new DispatcherTimer(TimeSpan.FromMilliseconds(260), DispatcherPriority.Background, (_, _) =>
        {
            frame++;
            InvalidateVisual();
        });
        AttachedToVisualTree += (_, _) => timer.Start();
        DetachedFromVisualTree += (_, _) => timer.Stop();
    }

    protected override Size MeasureOverride(Size availableSize) => new(16 * PixelSize, 16 * PixelSize);

    private static readonly IBrush Outline = new SolidColorBrush(Color.Parse("#2B0F54"));
    private static readonly IBrush Purple = new SolidColorBrush(Color.Parse("#A03BFF"));
    private static readonly IBrush Cyan = new SolidColorBrush(Color.Parse("#3DE0FF"));
    private static readonly IBrush White = new SolidColorBrush(Color.Parse("#E8FDFF"));
    private static readonly IBrush Inside = new SolidColorBrush(Color.Parse("#140A35"));
    private static readonly IBrush Spark = new SolidColorBrush(Color.Parse("#FFE14D"));

    public override void Render(DrawingContext context)
    {
        var p = PixelSize;
        var swap = frame % 2 == 1;
        for (var row = 0; row < 16; row++)
        for (var col = 0; col < 16; col++)
        {
            IBrush? brush = Map[row][col] switch
            {
                'X' => Outline,
                'O' => Purple,
                'C' => swap ? White : Cyan,
                'W' => swap ? Cyan : White,
                'v' => Inside,
                '*' => (frame + row) % 3 == 0 ? Inside : Spark,
                _ => null,
            };
            if (brush != null) context.FillRectangle(brush, new Rect(col * p, row * p, p, p));
        }
    }
}

/// <summary>
/// A game's circle on the character screen (launcher plan, "Character screen layout"): original pixel art drawn in code
/// on a 48 x 48 grid, in a design inspired by the game, with no heads, faces, logos or official art. Picked: a thick
/// yellow ring. A later game adds its own case to <see cref="Paint"/>.
/// </summary>
sealed class GameCircle : Control
{
    private const int N = 48;
    private const double C = 23.5;  // centre of the grid

    public static readonly StyledProperty<string> GameProperty = AvaloniaProperty.Register<GameCircle, string>(nameof(Game), "");
    public static readonly StyledProperty<bool> PickedProperty = AvaloniaProperty.Register<GameCircle, bool>(nameof(Picked));
    public static readonly StyledProperty<double> PixelSizeProperty = AvaloniaProperty.Register<GameCircle, double>(nameof(PixelSize), 4);

    static GameCircle() => AffectsRender<GameCircle>(GameProperty, PickedProperty, PixelSizeProperty);

    public string Game { get => GetValue(GameProperty); set => SetValue(GameProperty, value); }
    public bool Picked { get => GetValue(PickedProperty); set => SetValue(PickedProperty, value); }
    public double PixelSize { get => GetValue(PixelSizeProperty); set => SetValue(PixelSizeProperty, value); }

    protected override Size MeasureOverride(Size availableSize) => new(N * PixelSize, N * PixelSize);

    private static readonly Dictionary<(string, bool), Color?[,]> Cache = [];

    public override void Render(DrawingContext context)
    {
        var key = (Game, Picked);
        if (!Cache.TryGetValue(key, out var map)) Cache[key] = map = Paint(Game, Picked);
        var p = PixelSize;
        var brushes = new Dictionary<Color, IBrush>();
        for (var y = 0; y < N; y++)
        for (var x = 0; x < N; x++)
        {
            if (map[x, y] is not { } colour) continue;
            if (!brushes.TryGetValue(colour, out var brush)) brushes[colour] = brush = new SolidColorBrush(colour);
            context.FillRectangle(brush, new Rect(x * p, y * p, p, p));
        }
    }

    private static Color Hex(string hex) => Color.Parse(hex);
    private static int Noise(int x, int y) => ((x * 73856093) ^ (y * 19349663) ^ (x * y * 83492791)) & 0xff;

    private static Color?[,] Paint(string game, bool picked) => game switch
    {
        "skyrim" => PaintSkyrim(picked),
        "minecraft" => PaintMinecraft(picked),
        _ => PaintBlank(picked),
    };

    private static readonly Color Outline = Hex("#0B0B1E");
    private static readonly Color Yellow = Hex("#FFE14D");

    /// <summary>A carved grey stone ring with notches and a pale blue glow, around snowy mountains under a cold sky.</summary>
    private static Color?[,] PaintSkyrim(bool picked)
    {
        var map = new Color?[N, N];
        (double x, double h)[] peaks = [(17, 17), (29, 21), (37, 25)];
        for (var y = 0; y < N; y++)
        for (var x = 0; x < N; x++)
        {
            var dx = x - C; var dy = y - C;
            var r = Math.Sqrt(dx * dx + dy * dy);
            var n = Noise(x, y);
            if (r > 23.5) continue;
            if (r > 21.5) { map[x, y] = picked ? Yellow : (x + y) % 2 == 0 && r < 22.5 ? Hex("#5FB8E8") : null; continue; }
            if (r > 20.5) { map[x, y] = picked ? Yellow : Hex("#9FE3FF"); continue; }  // the glow's bright edge
            if (r > 19.5) { map[x, y] = Outline; continue; }
            if (r > 15.5)
            {
                // Stone, lit from the top left, with carved notches every 30 degrees.
                var angle = (Math.Atan2(dy, dx) * 180 / Math.PI + 360) % 30;
                var notch = (angle < 3 || angle > 27) && r > 16.2 && r < 19;
                var light = -(dx + dy) / 20.0;
                var shade = light + (n % 7 - 3) * 0.06;
                map[x, y] = notch ? Hex("#2E3142") : shade > 0.35 ? Hex("#A3A8BA") : shade > -0.25 ? Hex("#7A8093") : Hex("#555A6C");
                continue;
            }
            if (r > 14.5) { map[x, y] = Hex("#1E2133"); continue; }
            // The scene inside: sky, a few stars, mountains with snow caps, a snowfield.
            var top = double.MaxValue;
            var capLine = 0.0;
            foreach (var (px, ph) in peaks)
            {
                var t = ph + Math.Abs(x - px) * 1.1;
                if (t < top) { top = t; capLine = ph + 3.5; }
            }
            if (y >= 33) map[x, y] = n % 5 == 0 ? Hex("#B4C2DD") : Hex("#DCE5F4");
            else if (y >= top) map[x, y] = y < capLine || y < top + 1.5 ? Hex("#EEF4FF") : (x + n) % 9 == 0 ? Hex("#3B4766") : Hex("#4A5878");
            else if (n < 4 && y < 20) map[x, y] = Hex("#F4F1FF");
            else map[x, y] = y < 16 ? Hex("#1B2A55") : y < 24 ? Hex("#2E4680") : Hex("#5F7FBF");
        }
        return map;
    }

    /// <summary>A stepped, blocky ring (grass green on top, earth brown below) around a blocky landscape.</summary>
    private static Color?[,] PaintMinecraft(bool picked)
    {
        var map = new Color?[N, N];
        int[] ground = [30, 30, 29, 29, 28, 28, 28, 27, 27, 28, 29, 30, 30, 29, 28, 28, 27, 26, 26, 27, 28, 29, 30, 31];
        for (var y = 0; y < N; y++)
        for (var x = 0; x < N; x++)
        {
            // The ring is measured in 2 x 2 blocks, so its edge steps like a circle built from cubes.
            var bx = x / 2 - 11.5; var by = y / 2 - 11.5;
            var rb = Math.Sqrt(bx * bx + by * by);
            var n = Noise(x / 2, y / 2);
            if (rb > 11.6) continue;
            if (rb > 10.6) { map[x, y] = picked ? Yellow : null; continue; }
            if (rb > 9.7) { map[x, y] = Outline; continue; }
            if (rb > 7.7)
            {
                var grass = by < 0 || (by < 2 && n % 3 == 0);
                map[x, y] = grass ? (n % 4 == 0 ? Hex("#79D24F") : Hex("#5DBB3A")) : (n % 4 == 0 ? Hex("#6E4520") : Hex("#8B5A2B"));
                continue;
            }
            if (rb > 7.0) { map[x, y] = Hex("#1E2133"); continue; }
            var fine = Noise(x, y);
            var g = ground[Math.Clamp(x / 2, 0, ground.Length - 1)];
            if (x >= 30 && x < 34 && y >= 11 && y < 15) map[x, y] = Hex("#FFF27A");                       // the sun
            else if (y >= 15 && y < 18 && x >= 12 && x < 22 && !(y == 15 && (x < 14 || x > 19))) map[x, y] = Hex("#F4F7FF");  // a cloud
            else if (x >= 15 && x < 17 && y >= g - 5 && y < g) map[x, y] = Hex("#6B4A2A");               // a tree trunk
            else if (x >= 12 && x < 20 && y >= g - 10 && y < g - 5) map[x, y] = fine % 5 == 0 ? Hex("#2F7A22") : Hex("#3E9A2E");  // leaves
            else if (y == g || y == g + 1) map[x, y] = fine % 6 == 0 ? Hex("#79D24F") : Hex("#5DBB3A");  // grass top
            else if (y > g + 1) map[x, y] = y > g + 6 ? (fine % 5 == 0 ? Hex("#5E5E66") : Hex("#7A7A82")) : fine % 5 == 0 ? Hex("#6E4520") : Hex("#8B5A2B");
            else map[x, y] = y < 20 ? Hex("#6E9CFF") : Hex("#8DB4FF");
        }
        return map;
    }

    /// <summary>A game without its own art yet: a plain ring.</summary>
    private static Color?[,] PaintBlank(bool picked)
    {
        var map = new Color?[N, N];
        for (var y = 0; y < N; y++)
        for (var x = 0; x < N; x++)
        {
            var r = Math.Sqrt((x - C) * (x - C) + (y - C) * (y - C));
            map[x, y] = r > 23.5 ? null : r > 21.5 ? (picked ? Yellow : null) : r > 19.5 ? Outline : r > 15.5 ? Hex("#4D7CFF") : Hex("#1A1440");
        }
        return map;
    }
}

/// <summary>Steam's sign-in QR code from DepotDownloader (launcher L6b), drawn as black squares on white with a quiet
/// border, so the phone's camera reads it.</summary>
sealed class QrView : Control
{
    private bool[,]? modules;

    public void Show(bool[,]? grid)
    {
        modules = grid;
        InvalidateVisual();
    }

    public override void Render(DrawingContext context)
    {
        if (modules is not { } m) return;
        int rows = m.GetLength(0), cols = m.GetLength(1);
        var size = Math.Floor(Math.Min(Bounds.Width / (cols + 4), Bounds.Height / (rows + 4)));
        if (size < 1) return;
        var ox = Math.Floor((Bounds.Width - size * cols) / 2);
        var oy = Math.Floor((Bounds.Height - size * rows) / 2);
        context.FillRectangle(Brushes.White, new Rect(ox - 2 * size, oy - 2 * size, size * (cols + 4), size * (rows + 4)));
        for (var y = 0; y < rows; y++)
            for (var x = 0; x < cols; x++)
                if (m[y, x]) context.FillRectangle(Brushes.Black, new Rect(ox + x * size, oy + y * size, size, size));
    }
}
