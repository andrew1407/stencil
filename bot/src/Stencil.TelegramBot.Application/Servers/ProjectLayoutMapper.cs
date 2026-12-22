using System.Text.Json;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Serialization;

namespace Stencil.TelegramBot.Application.Servers;

// Translates a server project's stored layout (the browser's buildLayoutPayload shape) into an EditState.
// The browser mirrors, rotates then crops; the CLI crops, flips then rotates, so ReadCrop un-rotates
// and un-mirrors cropRect.
public static class ProjectLayoutMapper
{
    public static EditState ToEditState(JsonElement layout, int originalWidth, int originalHeight)
    {
        if (layout.ValueKind != JsonValueKind.Object)
        {
            return new EditState();
        }
        var lines = readLines(layout);
        var rotate = readRotation(layout);
        bool flip = layout.TryGetProperty("mirrored", out var m) && m.ValueKind == JsonValueKind.True;
        StencilLayout? drawing = lines.Count == 0
            ? null
            : new StencilLayout
            {
                ImageWidth = readDouble(layout, "imageWidth"),
                ImageHeight = readDouble(layout, "imageHeight"),
                Lines = lines,
            };
        return new EditState
        {
            Layout = drawing,
            Filter = readFilter(layout),
            Rotate = rotate,
            Flip = flip,
            Turn = readTurn(layout),
            CropSpec = readCrop(layout, rotate, flip, originalWidth, originalHeight),
            PageFit = PageFits.TryMode(readString(layout, "pageFit"), out string fit) && fit != PageFits.DefaultMode ? fit : null,
            PageAnchor = PageFits.TryAnchor(readString(layout, "pageAnchor"), out string anchor)
                && anchor != PageFits.DefaultAnchor ? anchor : null,
        };
    }

    private static IReadOnlyList<LayoutLine> readLines(JsonElement layout)
    {
        if (!layout.TryGetProperty("lines", out var lines) || lines.ValueKind != JsonValueKind.Array)
        {
            return [];
        }
        return [.. lines.EnumerateArray().Select(lineOf).OfType<LayoutLine>()];
    }

    // A line another client wrote malformed is skipped, so the project still opens.
    private static LayoutLine? lineOf(JsonElement element)
    {
        try
        {
            LayoutLine? line = StencilJson.FromElement<LayoutLine>(element);
            return line?.Points is null || line.Points.Any(static p => p is null) ? null : line;
        }
        catch (JsonException)
        {
            return null;
        }
    }

    // A custom tint resolves to its filterColor.
    private static string? readFilter(JsonElement layout)
    {
        string? mode = readString(layout, "imageFilter");
        if (mode is null)
        {
            return null;
        }
        if (mode.Equals("bw", StringComparison.OrdinalIgnoreCase))
        {
            return "bw";
        }
        if (mode.Equals("sepia", StringComparison.OrdinalIgnoreCase))
        {
            return "sepia";
        }
        if (mode.Equals("invert", StringComparison.OrdinalIgnoreCase))
        {
            return "invert";
        }
        if (mode.Equals("contour", StringComparison.OrdinalIgnoreCase))
        {
            return "contour";
        }
        if (mode.Equals("custom", StringComparison.OrdinalIgnoreCase))
        {
            return readString(layout, "filterColor");
        }
        return null; // "none" or anything else: no filter
    }

    private static int readRotation(JsonElement layout)
    {
        if (!layout.TryGetProperty("rotationQuarters", out var q) || q.ValueKind != JsonValueKind.Number)
        {
            return 0;
        }
        int quarters = (int)Math.Round(q.GetDouble());
        return (((quarters % 4) + 4) % 4);
    }

    // Only an object of three finite numbers is a turn; anything else, or an identity, is none.
    private static ImageTurn? readTurn(JsonElement layout)
    {
        if (!layout.TryGetProperty("imageTurn", out var t) || t.ValueKind != JsonValueKind.Object
            || readDouble(t, "degrees") is not double degrees || readDouble(t, "dx") is not double dx
            || readDouble(t, "dy") is not double dy)
        {
            return null;
        }
        ImageTurn turn = new(ImageTurn.NormalizeDegrees(degrees), dx, dy);
        return turn.IsTurned ? turn : null;
    }

    // cropRect is in rotated-image space ({x,y,w,h}, or the legacy {width,height} older projects carry); null = no
    // crop.
    private static string? readCrop(JsonElement layout, int rotate, bool flip, int originalWidth, int originalHeight)
    {
        if (originalWidth <= 0 || originalHeight <= 0)
        {
            return null;
        }
        if (!layout.TryGetProperty("cropRect", out var rect) || rect.ValueKind != JsonValueKind.Object)
        {
            return null;
        }
        double rx = readDouble(rect, "x") ?? 0;
        double ry = readDouble(rect, "y") ?? 0;
        // Canonical {w,h} wins; the legacy {width,height} keys still read.
        double rw = readDouble(rect, "w") ?? readDouble(rect, "width") ?? 0;
        double rh = readDouble(rect, "h") ?? readDouble(rect, "height") ?? 0;
        if (rw <= 0 || rh <= 0)
        {
            return null;
        }

        var (ox1, oy1) = unrotatePoint(rx, ry, rotate, originalWidth, originalHeight);
        var (ox2, oy2) = unrotatePoint(rx + rw, ry + rh, rotate, originalWidth, originalHeight);
        if (flip)
        {
            (ox1, ox2) = (originalWidth - ox1, originalWidth - ox2);
        }
        int x1 = clamp((int)Math.Round(Math.Min(ox1, ox2)), 0, originalWidth);
        int x2 = clamp((int)Math.Round(Math.Max(ox1, ox2)), 0, originalWidth);
        int y1 = clamp((int)Math.Round(Math.Min(oy1, oy2)), 0, originalHeight);
        int y2 = clamp((int)Math.Round(Math.Max(oy1, oy2)), 0, originalHeight);

        if (x1 <= 0 && y1 <= 0 && x2 >= originalWidth && y2 >= originalHeight)
        {
            return null;
        }
        return $"x1={x1}px x2={x2}px y1={y1}px y2={y2}px";
    }

    private static (double X, double Y) unrotatePoint(double xr, double yr, int rotate, int w, int h) =>
        rotate switch
        {
            1 => (yr, (h - 1) - xr),
            2 => ((w - 1) - xr, (h - 1) - yr),
            3 => ((w - 1) - yr, xr),
            _ => (xr, yr),
        };

    private static int clamp(int value, int min, int max) => Math.Max(min, Math.Min(max, value));

    private static double? readDouble(JsonElement obj, string name) =>
        obj.TryGetProperty(name, out var v) && v.ValueKind == JsonValueKind.Number ? v.GetDouble() : null;

    private static string? readString(JsonElement obj, string name) =>
        obj.TryGetProperty(name, out var v) && v.ValueKind == JsonValueKind.String ? v.GetString() : null;
}
