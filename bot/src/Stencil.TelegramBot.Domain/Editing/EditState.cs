using Stencil.TelegramBot.Domain.Layout;

namespace Stencil.TelegramBot.Domain.Editing;

// Editing intent, not pixels: one base image on disk, the result re-derived through the CLI pipeline.
// Crop/flip/rotate are the latest spec, never a baked snapshot, so a render stays reproducible.
public sealed record EditState
{
    public string? CropSpec { get; init; }

    // On a single-axis crop, derive the missing axis from the page proportion.
    public bool Landscape { get; init; }

    // Quarter-turns clockwise, normalised to 0..3.
    public int Rotate { get; init; }

    // Mirrored left-right after the crop and before the turn, as the CLI's --flip.
    public bool Flip { get; init; }

    // The tilt of the shown picture, applied last (the CLI's --tilt); null when untilted.
    public ImageTurn? Turn { get; init; }

    // bw/sepia/invert/contour/none, or a CSS colour / #hex tint.
    public string? Filter { get; init; }

    // A canonical ISO name (B5) or "custom"; null preserves whatever the fetched layout carried.
    public string? PageFormat { get; init; }

    // In cm, only when PageFormat is "custom".
    public double? CustomPageWidth { get; init; }

    public double? CustomPageHeight { get; init; }

    // A canonical PageFits mode; null is the default, crop.
    public string? PageFit { get; init; }

    // A canonical PageFits anchor, read only by the place modes; null is the default, center.
    public string? PageAnchor { get; init; }

    // Metadata, like the browser's: never changes the raster, rides the saved layout for other surfaces.
    public string? FormulaX { get; init; }

    public string? FormulaY { get; init; }

    public StencilLayout? Layout { get; init; }

    public LineStyle Pen { get; init; } = new();

    public int LineCount => Layout?.Lines.Count ?? 0;

    // A crop given against the view this state renders, composed onto the stored one, the lines
    // following as the editors' crop recalcs them; an unresolvable spec is stored as sent.
    public EditState WithViewCrop(string spec, double originalWidth, double originalHeight)
    {
        if (CropSpecResolver.Compose(spec, CropSpec, Landscape, Rotate, originalWidth, originalHeight)
            is not CropComposition c)
        {
            return this with { CropSpec = spec, Landscape = false };
        }
        return this with
        {
            CropSpec = c.Spec,
            Landscape = false,
            Layout = Layout?.Recropped(c.ViewWidth, c.ViewHeight, c.Window.Width, c.Window.Height),
        };
    }

    // The picture this state renders: the crop on the original, swapped on an odd turn. Nothing
    // else resizes it.
    public (double Width, double Height) ViewSize(double originalWidth, double originalHeight)
    {
        double w = originalWidth, h = originalHeight;
        if (CropSpec is string spec && CropSpecResolver.Resolve(spec, w, h, Landscape) is CropRect rect)
        {
            (w, h) = (rect.Width, rect.Height);
        }
        return Rotate % 2 != 0 ? (h, w) : (w, h);
    }

    // Tilted by degrees about (px, py) of the view, the centre when null: the lines turn along and
    // the angle stops where one would leave the picture. Applied is the angle that turned.
    public (EditState State, double Applied) WithTilt(
        double degrees, double? px, double? py, double originalWidth, double originalHeight)
    {
        var (w, h) = ViewSize(originalWidth, originalHeight);
        double x = px ?? w / 2.0, y = py ?? h / 2.0;
        var (applied, lines, turn) = TurnLines.Edit(
            Layout?.Lines ?? [], Turn ?? new ImageTurn(0, 0, 0), degrees, x, y, w, h);
        // A turn that cancels the angle about another pivot leaves a bare shift, which --tilt cannot render.
        bool isShiftOnly = turn.IsTurned && turn.ToTilt(w, h) is null;
        if (applied == 0.0 || isShiftOnly)
        {
            return (this, 0.0);
        }
        return (this with
        {
            Turn = turn.IsTurned ? turn : null,
            Layout = Layout is null ? null : Layout with { Lines = lines },
        }, applied);
    }

    // Line n alone turned about (px, py) of the view, its own centre when null, stopped at the edge; null
    // when the picture has no such line.
    public (EditState State, double Applied)? WithLineTurn(
        int n, double degrees, double? px, double? py, double originalWidth, double originalHeight)
    {
        var (w, h) = ViewSize(originalWidth, originalHeight);
        if (Layout is null || TurnLines.EditOne(Layout.Lines, n, degrees, px, py, w, h) is not var (applied, lines))
        {
            return null;
        }
        return (applied == 0.0 ? this : this with { Layout = Layout with { Lines = lines } }, applied);
    }

    // A bare original: the pen alone doesn't count as an edit.
    public bool IsEmpty =>
        CropSpec is null && !Landscape && Rotate == 0 && !Flip && Turn is null && Filter is null && PageFormat is null
        && PageFit is null && LineCount == 0;
}
