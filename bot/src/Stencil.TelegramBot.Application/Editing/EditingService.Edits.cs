using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Sessions;

namespace Stencil.TelegramBot.Application.Editing;

public sealed partial class EditingService
{
    public Task<UserSession> SetCropAsync(long userId, string spec, bool landscape, CancellationToken ct = default) =>
        applyEditAsync(userId, edits => edits with { CropSpec = spec, Landscape = landscape }, ct);

    // A crop of the view the session renders, composed onto the stored one; the lines rescale, or
    // clear on a landscape/portrait flip (a plan crop, llm-contract §2).
    public Task<UserSession> ComposeCropAsync(long userId, string spec, CancellationToken ct = default) =>
        applyEditAsync(userId, session => session.Edits.WithViewCrop(spec, session.OriginalWidth, session.OriginalHeight), ct);

    // Accumulates clockwise, normalised to 0..3.
    public Task<UserSession> RotateAsync(long userId, int quarterTurns, CancellationToken ct = default) =>
        applyEditAsync(userId, edits => Turned(edits, quarterTurns), ct);

    // A quarter turn of the whole picture keeps the tilt's angle and turns its shift.
    public static EditState Turned(EditState edits, int quarterTurns) => edits with
    {
        Rotate = (((edits.Rotate + quarterTurns) % 4) + 4) % 4,
        Turn = edits.Turn?.Quarters(quarterTurns),
    };

    // Flipping the shown view mirrors it and negates the turn: turn(q)·mirror = mirror·turn(−q); a
    // tilt mirrors to {−degrees, −dx, dy}.
    public Task<UserSession> FlipAsync(long userId, CancellationToken ct = default) =>
        applyEditAsync(userId, edits => edits with
        {
            Flip = !edits.Flip,
            Rotate = (4 - edits.Rotate) % 4,
            Turn = edits.Turn?.Mirror() is { IsTurned: true } mirrored ? mirrored : null,
        }, ct);

    // Tilts the view about picture pixel (x, y), the centre when null, the lines along; an angle the
    // edge stopped at nothing adds no undo step.
    public async Task<TiltOutcome> TiltAsync(long userId, double degrees, double? x, double? y, CancellationToken ct = default)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        var (w, h) = session.Edits.ViewSize(session.OriginalWidth, session.OriginalHeight);
        var (tilted, applied) = session.Edits.WithTilt(degrees, x, y, session.OriginalWidth, session.OriginalHeight);
        if (applied != 0.0)
        {
            await saveAsync(EditSessions.WithHistory(session, tilted), ct);
        }
        return new TiltOutcome(applied, x ?? w / 2.0, y ?? h / 2.0);
    }

    // Turns drawn line n alone (1 the first, -1 the last); an angle the edge stopped at nothing adds no
    // undo step. The degrees applied, or null when the picture has no such line.
    public async Task<double?> RotateLineAsync(long userId, int n, double degrees, double? x, double? y, CancellationToken ct = default)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        if (session.Edits.WithLineTurn(n, degrees, x, y, session.OriginalWidth, session.OriginalHeight) is not var (turned, applied))
        {
            return null;
        }
        if (applied != 0.0)
        {
            await saveAsync(EditSessions.WithHistory(session, turned), ct);
        }
        return applied;
    }

    // Null/empty/"none" clears it.
    public Task<UserSession> SetFilterAsync(long userId, string? filter, CancellationToken ct = default) =>
        applyEditAsync(userId, edits => edits with { Filter = normalizeFilter(filter) }, ct);

    // A canonical ISO name (B5) or "custom" with cm; a named format is the /blank default page.
    public Task<UserSession> SetPageFormatAsync(long userId, string format, double? widthCm = null, double? heightCm = null, CancellationToken ct = default) =>
        applyEditAsync(userId, edits => withPageFormat(edits, format, widthCm, heightCm), ct);

    // cm dims only ride a custom format.
    private static EditState withPageFormat(EditState edits, string format, double? widthCm, double? heightCm) =>
        edits with
        {
            PageFormat = format,
            CustomPageWidth = format == "custom" ? widthCm : null,
            CustomPageHeight = format == "custom" ? heightCm : null,
        };

    // Canonical PageFits names; a null anchor keeps the stored one, and a default is stored as null.
    // /pagefit is an undo step like /page; a plan's (asStep false) is not, as `@fit` (stc-contract §7).
    public async Task<UserSession> SetPageFitAsync(long userId, string mode, string? anchor = null, bool asStep = true, CancellationToken ct = default)
    {
        var session = await _store.GetAsync(userId, ct);
        EditState edits = session.Edits with
        {
            PageFit = mode == PageFits.DefaultMode ? null : mode,
            PageAnchor = (anchor ?? session.Edits.PageAnchor) is string a && a != PageFits.DefaultAnchor ? a : null,
        };
        return await saveAsync(asStep ? EditSessions.WithHistory(session, edits) : session with { Edits = edits }, ct);
    }

    // A plan's undo or redo steps over edits only, so it keeps the fit on screen (keepFit).
    private static EditState keepFit(EditState stepped, EditState current) =>
        stepped with { PageFit = current.PageFit, PageAnchor = current.PageAnchor };

    // combine appends to the lines already drawn; false replaces them (the editors'
    // Combine/Replace).
    public Task<UserSession> ApplyLayoutAsync(
        long userId, StencilLayout layout, bool combine = false, CancellationToken ct = default) =>
        applyEditAsync(userId, edits =>
        {
            // Combine keeps what is drawn and puts the incoming lines on top, like the editors and
            // the CLI console.
            if (!combine || edits.Layout is null) return edits with { Layout = layout };
            List<LayoutLine> merged = [.. edits.Layout.Lines, .. layout.Lines];
            return edits with { Layout = layout with { Lines = merged } };
        }, ct);

    // Metadata like the browser's formulaX/Y: never changes the raster; an empty expr clears the
    // axis.
    public Task<UserSession> SetFormulaAsync(long userId, string axis, string expr, CancellationToken ct = default) =>
        applyEditAsync(userId, edits =>
        {
            string? value = string.IsNullOrWhiteSpace(expr) ? null : expr;
            return axis.Equals("y", StringComparison.OrdinalIgnoreCase)
                ? edits with { FormulaY = value }
                : edits with { FormulaX = value };
        }, ct);

    public async Task<UserSession> UndoAsync(long userId, bool keepPageFit = false, CancellationToken ct = default)
    {
        var session = await _store.GetAsync(userId, ct);
        var history = EditSessions.History(session);
        if (!history.CanUndo)
        {
            return session;
        }
        var (stepped, previous) = history.Undo(session.Edits);
        return await saveAsync(EditSessions.With(session, stepped, keepPageFit ? keepFit(previous, session.Edits) : previous), ct);
    }

    public async Task<UserSession> RedoAsync(long userId, bool keepPageFit = false, CancellationToken ct = default)
    {
        var session = await _store.GetAsync(userId, ct);
        var history = EditSessions.History(session);
        if (!history.CanRedo)
        {
            return session;
        }
        var (stepped, next) = history.Redo(session.Edits);
        return await saveAsync(EditSessions.With(session, stepped, keepPageFit ? keepFit(next, session.Edits) : next), ct);
    }

    // Keeps the working image.
    public async Task<UserSession> ResetEditsAsync(long userId, CancellationToken ct = default)
    {
        var session = await _store.GetAsync(userId, ct);
        return await saveAsync(
            EditSessions.With(session, HistoryStack<EditState>.Empty, new EditState()), ct);
    }

    // Drops the working image AND the active project, and wipes the workspace.
    public async Task<UserSession> DropImageAsync(long userId, CancellationToken ct = default)
    {
        var session = await _store.GetAsync(userId, ct);
        _workspace.Clear(userId);
        var updated = session with
        {
            OriginalImagePath = null,
            OriginalWidth = 0,
            OriginalHeight = 0,
            ImageLabel = null,
            VideoSourcePath = null,
            Edits = new EditState(),
            EditHistory = [],
            EditRedo = [],
            ActiveServerUrl = null,
            ActiveProjectId = null,
            ActiveProjectName = null,
            ActiveProjectDescription = null,
            ActiveProjectCreatedAt = 0,
            ActiveProjectExpiresAt = 0,
            ActiveProjectVersion = 0,
            ActiveProjectLayoutJson = null,
        };
        await _store.SaveAsync(updated, ct);
        return updated;
    }

    private async Task<UserSession> applyEditAsync(long userId, Func<UserSession, EditState> mutate, CancellationToken ct)
    {
        var session = await _store.GetAsync(userId, ct);
        return await saveAsync(EditSessions.WithHistory(session, mutate(session)), ct);
    }

    private Task<UserSession> applyEditAsync(long userId, Func<EditState, EditState> mutate, CancellationToken ct) =>
        applyEditAsync(userId, session => mutate(session.Edits), ct);

    private async Task<UserSession> saveAsync(UserSession updated, CancellationToken ct)
    {
        await _store.SaveAsync(updated, ct);
        return updated;
    }

    private static string? normalizeFilter(string? filter)
    {
        if (string.IsNullOrEmpty(filter) || string.Equals(filter, "none", StringComparison.OrdinalIgnoreCase))
        {
            return null;
        }
        return filter;
    }
}
