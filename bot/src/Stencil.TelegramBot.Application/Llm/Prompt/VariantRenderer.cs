using System.Text;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Application.Llm.Plan;

namespace Stencil.TelegramBot.Application.Llm.Prompt;

// A plan's variants: each folded from the post-actions state without touching the session, then
// rendered as its own take.
internal sealed class VariantRenderer
{
    private readonly EditingService _editing;

    public VariantRenderer(EditingService editing)
    {
        _editing = editing;
    }

    // Independent CLI processes, started together and joined; the CLI adapter's spawn gate bounds
    // them.
    public async Task<List<PromptRender>> RenderVariantsAsync(long userId, OpPlan plan, UserSession after, CancellationToken ct)
    {
        List<(string Label, EditState Edits)> folded = new(plan.Variants.Count);
        foreach (OpVariant variant in plan.Variants)
        {
            EditState edits = after.Edits;
            // Variants branch from the post-actions state, so each re-maps through its own
            // crop/rotate steps only.
            PlanFrameMapper variantMapper = PlanFrameMapper.ForSession(after);
            foreach (PlanAction action in variant.Actions)
            {
                edits = fold(edits, action, after, variantMapper);
            }
            folded.Add((sanitizeLabel(variant.Label, folded.Count + 1), edits));
        }
        // Fold everything before spawning anything: a rejected action can't orphan a started run.
        List<Task<RenderResult>> renders = [.. folded.Select(f => _editing.RenderAsync(userId, f.Edits, ct))];
        // WhenAll observes every run, and reports the first failure in plan order.
        await Task.WhenAll(renders);
        return [.. folded.Select((f, i) => new PromptRender(f.Label, renders[i].Result))];
    }

    // No session mutation; the variant's own crop/rotate steps are recorded for its layout lines.
    private static EditState fold(EditState edits, PlanAction action, UserSession session, PlanFrameMapper mapper) => action switch
    {
        CropAction crop => foldCrop(edits, crop, session, mapper),
        RotateAction rotate => foldRotate(edits, rotate, mapper),
        TiltAction tilt => foldTilt(edits, tilt, session, mapper),
        FilterAction filter => edits with { Filter = ActionValues.FilterValue(filter) },
        LayoutAction layout => edits with { Layout = ActionValues.BuildLayout(new LayoutAction(mapper.MapLines(layout.Lines)), session) },
        FormulaAction formula => foldFormula(edits, formula),
        PageAction page => page.Format is string format
            ? edits with { PageFormat = format, CustomPageWidth = null, CustomPageHeight = null }
            : edits with { PageFormat = "custom", CustomPageWidth = page.WidthCm, CustomPageHeight = page.HeightCm },
        PageFitAction fit => edits with
        {
            PageFit = fit.Fit == PageFits.DefaultMode ? null : fit.Fit,
            PageAnchor = (fit.Anchor ?? edits.PageAnchor) is string a && a != PageFits.DefaultAnchor ? a : null,
        },
        // blank/frame are rejected by the pre-flight; anything else would be a parser bug.
        _ => throw new InvalidOperationException($"The bot can't apply \"{action.Op}\" inside a variant."),
    };

    // enabled:false clears both axes (the session path's mapping); enabled:true changes nothing.
    private static EditState foldFormula(EditState edits, FormulaAction formula)
    {
        if (formula.Enabled is bool enabled)
        {
            return enabled ? edits : edits with { FormulaX = null, FormulaY = null };
        }
        string? value = string.IsNullOrWhiteSpace(formula.Expr) ? null : formula.Expr;
        return formula.Axis == "y" ? edits with { FormulaY = value } : edits with { FormulaX = value };
    }

    private static EditState foldCrop(EditState edits, CropAction crop, UserSession session, PlanFrameMapper mapper)
    {
        mapper.RecordCrop(crop.Spec);
        return edits.WithViewCrop(crop.Spec, session.OriginalWidth, session.OriginalHeight);
    }

    private static EditState foldRotate(EditState edits, RotateAction rotate, PlanFrameMapper mapper)
    {
        mapper.RecordRotate(ActionValues.Turns(rotate));
        return EditingService.Turned(edits, ActionValues.Turns(rotate));
    }

    private static EditState foldTilt(EditState edits, TiltAction tilt, UserSession session, PlanFrameMapper mapper)
    {
        var (w, h) = edits.ViewSize(session.OriginalWidth, session.OriginalHeight);
        LayoutPoint? at = EditActions.PivotOf(tilt, mapper);
        var (tilted, applied) = edits.WithTilt(tilt.Degrees, at?.X, at?.Y, session.OriginalWidth, session.OriginalHeight);
        mapper.RecordTilt(applied, at?.X ?? w / 2.0, at?.Y ?? h / 2.0);
        return tilted;
    }

    private static string sanitizeLabel(string label, int number)
    {
        StringBuilder sb = new();
        foreach (char c in label)
        {
            if (char.IsLetterOrDigit(c) || c is '-' or '_' or ' ')
            {
                sb.Append(c);
            }
            if (sb.Length >= ActionValues.MAX_LABEL_CHARS)
            {
                break;
            }
        }
        string cleaned = sb.ToString().Trim();
        return cleaned.Length == 0 ? $"variant {number}" : cleaned;
    }
}
