using System.Text.Json;
using Stencil.TelegramBot.Domain.Layout;

namespace Stencil.TelegramBot.Domain.Configuration;

// The layout caps every surface shares: common/config/constants.json LIMITS, embedded, parsed once.
// A layout over layoutBytesMax is refused unread; under it, the browser's sanitizeLines bounds what is
// applied: a line keeps its first layoutLinePointsMax points, the line that spends the last of
// layoutPointsMax is cut there and every line after it dropped, and at most layoutLinesMax are read.
public static class LayoutCaps
{
    private const string _resourceName = "Stencil.TelegramBot.Domain.Assets.constants.json";

    private static readonly Lazy<(int Lines, int LinePoints, int Points, long Bytes)> _parsed = new(load);

    public static int LinesMax => _parsed.Value.Lines;

    public static int LinePointsMax => _parsed.Value.LinePoints;

    public static int PointsMax => _parsed.Value.Points;

    public static long BytesMax => _parsed.Value.Bytes;

    // The same layout when it is under every cap, else a capped copy.
    public static StencilLayout Cap(StencilLayout layout)
    {
        List<LayoutLine> kept = [];
        int budget = PointsMax;
        bool cut = layout.Lines.Count > LinesMax;
        foreach (LayoutLine line in layout.Lines)
        {
            if (kept.Count >= LinesMax || budget <= 0)
            {
                cut = true;
                break;
            }
            int take = Math.Min(line.Points.Count, Math.Min(LinePointsMax, budget));
            kept.Add(take == line.Points.Count ? line : line with { Points = [.. line.Points.Take(take)] });
            cut |= take != line.Points.Count;
            budget -= take;
        }
        return cut ? layout with { Lines = kept } : layout;
    }

    private static (int, int, int, long) load()
    {
        using Stream stream = typeof(LayoutCaps).Assembly.GetManifestResourceStream(_resourceName)
            ?? throw new InvalidOperationException($"embedded resource {_resourceName} is missing");
        using JsonDocument doc = JsonDocument.Parse(stream);
        JsonElement limits = doc.RootElement.GetProperty("LIMITS");
        return (limits.GetProperty("layoutLinesMax").GetInt32(), limits.GetProperty("layoutLinePointsMax").GetInt32(),
            limits.GetProperty("layoutPointsMax").GetInt32(), limits.GetProperty("layoutBytesMax").GetInt64());
    }
}
