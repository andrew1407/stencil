using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Application.Llm.Plan;

namespace Stencil.TelegramBot.Application.Llm.Prompt;

// The §2 pixel ops: crop, rotate, tilt, filter, layout, page, page fit, blank, frame, reset and formula.
internal sealed class EditActions
{
    private readonly EditingService _editing;
    private readonly ISessionStore _store;
    private readonly FrameSeeder _frames;

    public EditActions(EditingService editing, ISessionStore store, FrameSeeder frames)
    {
        _editing = editing;
        _store = store;
        _frames = frames;
    }

    internal async Task ApplyCropAsync(ActionContext ctx, CropAction crop, CancellationToken ct)
    {
        ctx.Mapper.RecordCrop(crop.Spec);
        await _editing.ComposeCropAsync(ctx.UserId, crop.Spec, ct);
    }

    internal async Task ApplyRotateAsync(ActionContext ctx, RotateAction rotate, CancellationToken ct)
    {
        ctx.Mapper.RecordRotate(ActionValues.Turns(rotate));
        await _editing.RotateAsync(ctx.UserId, ActionValues.Turns(rotate), ct);
    }

    // Later plan coordinates turn with the picture: about the same pivot, by the degrees applied.
    internal async Task ApplyTiltAsync(ActionContext ctx, TiltAction tilt, CancellationToken ct)
    {
        LayoutPoint? at = PivotOf(tilt, ctx.Mapper);
        TiltOutcome outcome = await _editing.TiltAsync(ctx.UserId, tilt.Degrees, at?.X, at?.Y, ct);
        ctx.Mapper.RecordTilt(outcome.Applied, outcome.Px, outcome.Py);
    }

    // §1: a named pivot is in the frame the model saw, mapped through the plan so far.
    internal static LayoutPoint? PivotOf(TiltAction tilt, PlanFrameMapper mapper) =>
        tilt.X is double x && tilt.Y is double y ? mapper.MapUnclamped(new LayoutPoint(x, y)) : null;

    internal Task ApplyFilterAsync(ActionContext ctx, FilterAction filter, CancellationToken ct) =>
        _editing.SetFilterAsync(ctx.UserId, ActionValues.FilterValue(filter), ct);

    // §2: the drawn lines become exactly the action's lines, an empty array clearing them — one
    // history entry either way.
    internal async Task ApplyLayoutAsync(ActionContext ctx, LayoutAction layout, CancellationToken ct)
    {
        UserSession session = await _store.GetAsync(ctx.UserId, ct);
        LayoutAction remapped = new(ctx.Mapper.MapLines(layout.Lines));
        await _editing.ApplyLayoutAsync(ctx.UserId, ActionValues.BuildLayout(remapped, session), combine: false, ct);
    }

    internal Task ApplyPageAsync(ActionContext ctx, PageAction page, CancellationToken ct) =>
        page.Format is string format
            ? _editing.SetPageFormatAsync(ctx.UserId, format, null, null, ct)
            : _editing.SetPageFormatAsync(ctx.UserId, "custom", page.WidthCm, page.HeightCm, ct);

    internal Task ApplyPageFitAsync(ActionContext ctx, PageFitAction fit, CancellationToken ct) =>
        _editing.SetPageFitAsync(ctx.UserId, fit.Fit, fit.Anchor, asStep: false, ct);

    // Explicit cm dims are stored as the custom page size first, so BlankAsync converts them like
    // the CLI console.
    internal async Task ApplyBlankAsync(ActionContext ctx, BlankAction blank, CancellationToken ct)
    {
        if (blank.WidthCm is double widthCm && blank.HeightCm is double heightCm)
        {
            await _editing.SetPageFormatAsync(ctx.UserId, "custom", widthCm, heightCm, ct);
            await _editing.BlankAsync(ctx.UserId, new BlankSpec(null, null, blank.Color, null), ct);
        }
        else
        {
            await _editing.BlankAsync(ctx.UserId, new BlankSpec(null, null, blank.Color, blank.Format), ct);
        }
        await _frames.ResetMapperAsync(ctx.UserId, ctx.Mapper, ct);
    }

    // Every frame but the last is rendered right away; the last stays current for the main render.
    internal async Task ApplyFrameAsync(ActionContext ctx, FrameAction frame, CancellationToken ct)
    {
        for (int i = 0; i < frame.Indices.Count; i++)
        {
            await _editing.ExtractFrameAsync(ctx.UserId, frame.Indices[i], ct);
            if (i < frame.Indices.Count - 1)
            {
                RenderResult result = await _editing.RenderAsync(ctx.UserId, ct);
                ctx.Renders.Add(new PromptRender($"frame {frame.Indices[i]}", result));
            }
        }
        await _frames.ResetMapperAsync(ctx.UserId, ctx.Mapper, ct);
    }

    internal async Task ApplyResetAsync(ActionContext ctx, CancellationToken ct)
    {
        await _editing.ResetEditsAsync(ctx.UserId, ct);
        await _frames.ReseedMapperAsync(ctx.UserId, ctx.Mapper, ct);
    }

    // enabled:false clears BOTH axes (the bot has no kept-but-disabled state); enabled:true is a
    // no-op.
    internal async Task ApplyFormulaAsync(ActionContext ctx, FormulaAction formula, CancellationToken ct)
    {
        if (formula.Enabled is bool enabled)
        {
            if (!enabled)
            {
                await _editing.SetFormulaAsync(ctx.UserId, "x", "", ct);
                await _editing.SetFormulaAsync(ctx.UserId, "y", "", ct);
            }
            return;
        }
        await _editing.SetFormulaAsync(ctx.UserId, formula.Axis!, formula.Expr!, ct);
    }
}
