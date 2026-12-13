using System.Text.Json;
using Stencil.TelegramBot.Domain.Configuration;
using Stencil.TelegramBot.Domain.Serialization;

namespace Stencil.TelegramBot.Domain.Layout;

public static class StencilLayoutParser
{
    // Null for a layout that does not read, or one over LIMITS.layoutBytesMax (refused unread);
    // the lines and points of one that reads are bounded by LayoutCaps.Cap.
    public static StencilLayout? Parse(byte[] bytes)
    {
        if (bytes.LongLength > LayoutCaps.BytesMax)
        {
            return null;
        }
        try
        {
            using JsonDocument document = JsonDocument.Parse(bytes);
            StencilLayout? layout = StencilJson.FromElement<StencilLayout>(document.RootElement);
            // An explicit null binds over a list's empty default, and every reader of the layout
            // would then meet it: such a layout is refused like any other mistyped one.
            bool holed = layout?.Lines is null
                || layout.Lines.Any(static line => line?.Points is null || line.Points.Any(static p => p is null));
            return holed ? null : LayoutCaps.Cap(layout!);
        }
        catch (JsonException)
        {
            return null;
        }
    }
}
