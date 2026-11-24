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
