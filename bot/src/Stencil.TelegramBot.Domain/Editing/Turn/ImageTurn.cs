namespace Stencil.TelegramBot.Domain.Editing;

// The image turn (tilt) of the shown picture, a port of core/geometry/turnGeometry.cpp:
// shown = R(Degrees)·(source − c) + c + (Dx, Dy), c the centre, degrees clockwise in (−180, 180].
public sealed record ImageTurn(double Degrees, double Dx, double Dy)
{
    // Degrees or px below which a turn is none.
    private const double _eps = 1e-9;

    public bool IsTurned => Math.Abs(Degrees) >= _eps || Math.Abs(Dx) >= _eps || Math.Abs(Dy) >= _eps;

    public static double NormalizeDegrees(double degrees)
    {
        if (!double.IsFinite(degrees))
        {
            return 0;
        }
        double d = degrees % 360.0;
        if (d <= -180.0)
        {
            d += 360.0;
        }
        else if (d > 180.0)
        {
            d -= 360.0;
        }
        return tidy(d);
    }

    // R(t + a) about p: d' = R(a)(c + d − p) + p − c.
    public ImageTurn About(double degrees, double px, double py, double w, double h)
    {
        double a = degrees * Math.PI / 180.0;
        double cos = Math.Cos(a), sin = Math.Sin(a);
        double cx = w / 2.0, cy = h / 2.0;
        double vx = cx + Dx - px, vy = cy + Dy - py;
        return new ImageTurn(NormalizeDegrees(Degrees + degrees), tidy(vx * cos - vy * sin + px - cx),
            tidy(vx * sin + vy * cos + py - cy));
    }

    // A quarter turn commutes with R, so only the shift turns with the picture.
    public ImageTurn Quarter(bool clockwise) =>
        clockwise ? new ImageTurn(Degrees, tidy(-Dy), Dx) : new ImageTurn(Degrees, Dy, tidy(-Dx));

    // n quarter turns clockwise (negative counter-clockwise).
    public ImageTurn Quarters(int turns)
    {
        ImageTurn t = this;
        for (int i = 0; i < ((turns % 4) + 4) % 4; i++)
        {
            t = t.Quarter(clockwise: true);
        }
        return t;
    }

    // A mirror conjugates R(a) into R(−a).
    public ImageTurn Mirror() => new(NormalizeDegrees(-Degrees), tidy(-Dx), Dy);

    // The CLI's --tilt/--tilt-at for a w × h picture: d = (I − R)(p − c) solved for the pivot p, the
    // centre (no pivot) when the shift is none. A pure shift (no angle) has no pivot and is dropped.
    public TiltSpec? ToTilt(double w, double h)
    {
        if (Math.Abs(Degrees) < _eps)
        {
            return null;
        }
        if (Math.Abs(Dx) < _eps && Math.Abs(Dy) < _eps)
        {
            return new TiltSpec(Degrees);
        }
        double a = Degrees * Math.PI / 180.0;
        double cos = Math.Cos(a), sin = Math.Sin(a);
        double det = 2.0 - 2.0 * cos;
        if (det < 1e-12)
        {
            return null;   // an angle this small has no pivot that carries the shift: a bare shift
        }
        double px = w / 2.0 + ((1.0 - cos) * Dx - sin * Dy) / det;
        double py = h / 2.0 + (sin * Dx + (1.0 - cos) * Dy) / det;
        return new TiltSpec(Degrees, px, py);
    }

    private static double tidy(double v) => Math.Abs(v) < _eps ? 0.0 : v;
}
