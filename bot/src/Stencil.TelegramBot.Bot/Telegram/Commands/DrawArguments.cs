using System.Globalization;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands;

// A point token is x,y in pixels of the picture as shown, or x%,y% as a share of its width and
// height (the caller passes the shown frame's size).
public static class DrawArguments
{
    public static bool TryParsePoints(
        IReadOnlyList<string> tokens,
        double width,
        double height,
        out List<LayoutPoint> points,
        out string? error)
    {
        points = new List<LayoutPoint>();
        error = null;
        foreach (string token in tokens)
        {
            if (!TryParsePoint(token, width, height, out LayoutPoint point))
            {
                error = Replies.DrawBadPoint(token);
                points = new List<LayoutPoint>();
                return false;
            }
            points.Add(point);
        }
        if (points.Count == 0)
        {
            error = Replies.DrawNoPoints();
            return false;
        }
        return true;
    }

    public static bool TryParsePoint(string token, double width, double height, out LayoutPoint point)
    {
        point = new LayoutPoint(0, 0);
        string[] parts = token.Split(',');
        if (parts.Length != 2)
        {
            return false;
        }
        if (!tryCoord(parts[0], width, out double x))
        {
            return false;
        }
        if (!tryCoord(parts[1], height, out double y))
        {
            return false;
        }
        point = new LayoutPoint(x, y);
        return true;
    }

    public static IReadOnlyList<LayoutPoint> Rectangle(LayoutPoint a, LayoutPoint b) =>
        new[]
        {
            new LayoutPoint(a.X, a.Y),
            new LayoutPoint(b.X, a.Y),
            new LayoutPoint(b.X, b.Y),
            new LayoutPoint(a.X, b.Y),
        };

    private static bool tryCoord(string raw, double dim, out double value)
    {
        value = 0;
        string s = raw.Trim();
        if (s.Length == 0)
        {
            return false;
        }
        bool percent = s.EndsWith('%');
        if (percent)
        {
            s = s[..^1];
        }
        // NumberStyles.Float also reads NaN and Infinity, which no render or session JSON survives.
        if (!double.TryParse(s, NumberStyles.Float, CultureInfo.InvariantCulture, out double n) || !double.IsFinite(n))
        {
            return false;
        }
        value = percent ? n / 100.0 * dim : n;
        return true;
    }
}
