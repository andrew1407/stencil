using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Domain.Sessions;

namespace Stencil.TelegramBot.Application.Llm.Prompt;

// How a plan action's fields read as edit values, the same for an action applied to the session and
// one folded into a variant.
internal static class ActionValues
{
    internal const int MAX_LABEL_CHARS = 40;

    // left is negative.
    internal static int Turns(RotateAction rotate) =>
        rotate.Dir == "left" ? -rotate.Times : rotate.Times;

    internal static string? FilterValue(FilterAction filter) => filter.Mode switch
    {
        "none" => null,
        "custom" => filter.Tint,
        _ => filter.Mode,
    };

    internal static StencilLayout BuildLayout(LayoutAction layout, UserSession session) => new()
    {
        ImageWidth = session.OriginalWidth,
        ImageHeight = session.OriginalHeight,
        Lines = layout.Lines,
    };

    internal static string ShowServer(string server)
    {
        string s = server.Trim();
        return s.Length <= MAX_LABEL_CHARS ? s : s[..MAX_LABEL_CHARS] + "…";
    }
}
