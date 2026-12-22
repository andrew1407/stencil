using System.Globalization;
using System.Text;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Bot.Telegram.Commands;

namespace Stencil.TelegramBot.Bot.Telegram.Messaging;

public static partial class Replies
{
    public static string ExpiryPrompt(long expiresAtMs)
    {
        string current = expiresAtMs > 0
            ? BotStrings.Reply("expiryCurrent", FmtDate(expiresAtMs))
            : BotStrings.Reply("expiryNone");
        return BotStrings.Reply("expiryChoose", current);
    }

    public static string ExpireUsage() => BotStrings.Reply("expireUsage");

    public static string DeleteConfirmPrompt(string name, string? serverUrl)
    {
        string where = serverUrl is null ? "" : BotStrings.Reply("deleteConfirmWhere", Host(serverUrl));
        return BotStrings.Reply("deleteConfirm", name, where);
    }

    // A loopback link resolves on whoever taps it, so say so rather than let it look shareable.
    public static string DesktopLink(string name, string url, bool loopback) =>
        BotStrings.Reply("desktopLinkHead", name, url)
        + (loopback ? BotStrings.Reply("desktopLinkLoopback", Glyph(Tone.NOTICE)) : "");

    public static string DesktopLinkUnusable() => Tag(Tone.NOTICE, BotStrings.Reply("desktopLinkUnusable"));

    public static string PageFormatList()
    {
        StringBuilder sb = new();
        sb.AppendLine(BotStrings.Reply("pageFormatsHeader"));
        foreach (var (name, w, h) in PageFormats.All)
        {
            sb.AppendLine(BotStrings.Reply("pageFormatsEntry", name, PageFormats.Cm(w), PageFormats.Cm(h)));
        }
        sb.AppendLine();
        sb.AppendLine(BotStrings.Reply("pageFormatsCustom"));
        sb.Append(BotStrings.Reply("pageFormatsFooter"));
        return sb.ToString();
    }

    public static string PenText(LineStyle pen)
    {
        StringBuilder sb = new();
        sb.AppendLine(BotStrings.Reply("penHeader"));
        sb.AppendLine(BotStrings.Reply("penColor", pen.Color));
        sb.AppendLine(BotStrings.Reply("penThickness", pen.Thickness));
        sb.AppendLine(BotStrings.Reply("penPoints", pen.PointSize));
        sb.AppendLine(BotStrings.Reply("penStyle", pen.Style));
        sb.Append(BotStrings.Reply("penFill", pen.FillColor));
        return sb.ToString();
    }

    private static string penSummary(LineStyle pen) =>
        BotStrings.Reply("penSummary", pen.Color, pen.Thickness, pen.Style, pen.PointSize, pen.FillColor);

    public static string DescribeEdits(EditState edits)
    {
        if (edits.IsEmpty)
        {
            return "none";
        }
        List<string> parts = new();
        if (edits.CropSpec is not null)
        {
            parts.Add(edits.Landscape ? $"crop[{edits.CropSpec}] landscape" : $"crop[{edits.CropSpec}]");
        }
        if (edits.Flip)
        {
            parts.Add("flip");
        }
        if (edits.Rotate != 0)
        {
            parts.Add($"rotate {edits.Rotate * 90}°");
        }
        if (edits.Turn is ImageTurn turn)
        {
            parts.Add($"tilt {turn.Degrees.ToString("0.##", CultureInfo.InvariantCulture)}°");
        }
        if (edits.Filter is not null)
        {
            parts.Add($"filter {edits.Filter}");
        }
        if (edits.PageFormat is not null)
        {
            parts.Add(edits.PageFormat == "custom" && edits.CustomPageWidth is double pw && edits.CustomPageHeight is double ph
                ? $"page custom {PageFormats.Cm(pw)}×{PageFormats.Cm(ph)}cm"
                : $"page {edits.PageFormat}");
        }
        if (edits.PageFit is not null)
        {
            parts.Add($"page fit {pageFitText(edits)}");
        }
        if (edits.Layout is not null)
        {
            int lines = edits.Layout.Lines.Count;
            parts.Add($"layout ({lines} line{(lines == 1 ? "" : "s")})");
        }
        return string.Join(", ", parts);
    }

    public static string DrawNeedsImage() => BotStrings.Reply("drawNeedsImage");

    public static string DrawRectPoints() => BotStrings.Reply("drawRectPoints");

    public static string DrawPolygonPoints() => BotStrings.Reply("drawPolygonPoints");

    public static string DrawLinePoints() => BotStrings.Reply("drawLinePoints");

    public static string PenColorUsage() => BotStrings.Reply("penColorUsage");

    public static string PenColorSet(string color) => BotStrings.Reply("penColorSet", color);

    public static string PenThicknessUsage() => BotStrings.Reply("penThicknessUsage");

    public static string PenThicknessSet(double px) => BotStrings.Reply("penThicknessSet", px);

    public static string PenPointsUsage() => BotStrings.Reply("penPointsUsage");

    public static string PenPointsSet(double px) => BotStrings.Reply("penPointsSet", px);

    public static string PenStyleUsage() => BotStrings.Reply("penStyleUsage");

    public static string PenStyleSet(string style) => BotStrings.Reply("penStyleSet", style);

    public static string PenFillUsage() => BotStrings.Reply("penFillUsage");

    // null: the fill was cleared.
    public static string PenFillSet(string? fill) =>
        fill is null ? BotStrings.Reply("penFillCleared") : BotStrings.Reply("penFillSet", fill);

    public static string TintHelp() => BotStrings.Reply("tintHelp");

    public static string UndoEmpty() => BotStrings.Reply("undoEmpty");

    public static string RedoEmpty() => BotStrings.Reply("redoEmpty");

    public static string ImageDropped() => BotStrings.Reply("imageDropped");

    public static string LayoutUsage() => BotStrings.Reply("layoutUsage");

    public static string LayoutCommandNeedsImage() => BotStrings.Reply("layoutCommandNeedsImage");

    public static string LayoutFetchFailed() => BotStrings.Reply("layoutFetchFailed");

    public static string LayoutInvalid() => BotStrings.Reply("layoutInvalid");

    public static string FormatCustomUsage() => BotStrings.Reply("formatCustomUsage");

    public static string FormatCustomSet(string w, string h) => BotStrings.Reply("formatCustomSet", w, h);

    public static string FormatUnknown(string name) => BotStrings.Reply("formatUnknown", name);

    public static string FormatSet(string name, string w, string h) => BotStrings.Reply("formatSet", name, w, h);

    public static string PageFitCurrent(EditState edits) => BotStrings.Reply("pageFitCurrent", pageFitText(edits));

    // A place mode goes on to its anchor grid, so the reply asks for the pick.
    public static string PageFitSet(EditState edits) =>
        BotStrings.Reply("pageFitSet", pageFitText(edits))
        + (PageFits.IsPlace(edits.PageFit) ? "\n" + BotStrings.Reply("pageFitPickAnchor") : "");

    public static string PageFitUnknown(string value) =>
        BotStrings.Reply("pageFitUnknown", value,
            string.Join(", ", PageFits.Modes.Select(static m => m.Name)),
            string.Join(", ", PageFits.Anchors.Select(static a => a.Name)));

    public static string PageFitAnchorNeedsPlace() => BotStrings.Reply("pageFitAnchorNeedsPlace");

    private static string pageFitText(EditState edits)
    {
        string mode = PageFits.ModeLabel(edits.PageFit ?? PageFits.DefaultMode);
        return PageFits.IsPlace(edits.PageFit)
            ? BotStrings.Reply("pageFitPlaced", mode, PageFits.AnchorLabel(edits.PageAnchor ?? PageFits.DefaultAnchor))
            : mode;
    }

    public static string DrawBadPoint(string token) => BotStrings.Reply("drawBadPoint", token);

    public static string DrawNoPoints() => BotStrings.Reply("drawNoPoints");

    public static string ScriptUsage() => BotStrings.Reply("scriptUsage");

    public static string ScriptNeedsImage() => BotStrings.Reply("scriptNeedsImage");
}
