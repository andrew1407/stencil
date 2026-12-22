using Stencil.TelegramBot.Domain.Layout;

namespace Stencil.TelegramBot.Domain.Editing;

// Drawn lines turning with the picture, stopping at the edge: a port of core turnEdit and
// pointMath.cpp clampRotation (points already outside never block).
public static class TurnLines
{
    // Image px of float slack at the edge; a 1° sweep, then a 40-step bisection.
    private const double _edgeEps = 1e-6;
    private const double _sweepStep = Math.PI / 180.0;
    private const int _bisectSteps = 40;

    // The degrees actually applied, the lines turned about (px, py) by them and the turn composed.
    public static (double Applied, IReadOnlyList<LayoutLine> Lines, ImageTurn Turn) Edit(
        IReadOnlyList<LayoutLine> lines, ImageTurn turn, double degrees, double px, double py, double w, double h)
    {
        if (!double.IsFinite(degrees) || degrees == 0.0)
        {
            return (0.0, lines, turn);
        }
        List<LayoutPoint> all = [.. lines.SelectMany(static l => l.Points)];
        double rad = degrees * Math.PI / 180.0;
        double clamped = ClampRotation(all, px, py, rad, w, h);
        double allowed = clamped == rad ? degrees : clamped * 180.0 / Math.PI;
        if (allowed == 0.0)
        {
            return (0.0, lines, turn);
        }
        double by = allowed * Math.PI / 180.0;
        List<LayoutLine> turned = [.. lines.Select(l => l with { Points = [.. l.Points.Select(p => Rotate(p, px, py, by))] })];
        return (allowed, turned, turn.About(allowed, px, py, w, h));
    }

    public static LayoutPoint Rotate(LayoutPoint p, double cx, double cy, double angle)
    {
        double cos = Math.Cos(angle), sin = Math.Sin(angle);
        double dx = p.X - cx, dy = p.Y - cy;
        return new LayoutPoint(cx + dx * cos - dy * sin, cy + dx * sin + dy * cos);
    }

    public static double ClampRotation(IReadOnlyList<LayoutPoint> points, double cx, double cy, double angle, double w, double h)
    {
        if (!(w > 0.0) || !(h > 0.0) || !double.IsFinite(angle) || angle == 0.0)
        {
            return angle;
        }
        int n = Math.Max(1, (int)Math.Ceiling(Math.Abs(angle) / _sweepStep));
        for (int k = 1; k <= n; ++k)
        {
            double hi = angle * k / n;
            if (staysInside(points, cx, cy, hi, w, h))
            {
                continue;
            }
            double lo = angle * (k - 1) / n;
            for (int i = 0; i < _bisectSteps; ++i)
            {
                double mid = (lo + hi) / 2.0;
                if (staysInside(points, cx, cy, mid, w, h))
                {
                    lo = mid;
                }
                else
                {
                    hi = mid;
                }
            }
            return lo;
        }
        return angle;
    }

    private static bool inBounds(double x, double y, double w, double h) =>
        x >= -_edgeEps && x <= w + _edgeEps && y >= -_edgeEps && y <= h + _edgeEps;

    private static bool staysInside(IReadOnlyList<LayoutPoint> points, double cx, double cy, double angle, double w, double h)
    {
        foreach (LayoutPoint p in points)
        {
            if (!inBounds(p.X, p.Y, w, h))
            {
                continue;
            }
            LayoutPoint q = Rotate(p, cx, cy, angle);
            if (!inBounds(q.X, q.Y, w, h))
            {
                return false;
            }
        }
        return true;
    }
}
