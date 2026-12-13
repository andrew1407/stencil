using System.Text;
using System.Text.Json;
using Stencil.TelegramBot.Domain.Configuration;
using Stencil.TelegramBot.Domain.Layout;

namespace Stencil.TelegramBot.Tests.Editing;

/// <summary>The layout caps of common/config/constants.json LIMITS, as every surface applies them: a document over layoutBytesMax is refused unread; under it, the lines and points are cut as the browser's sanitizeLines cuts them.</summary>
public sealed class LayoutCapsTests
{
    [Fact]
    public void Should_Read_The_Caps_From_Constants_Json_Limits()
    {
        using JsonDocument doc = SharedFixtures.Load(SharedFixtures.PathOf("common", "config", "constants.json"));
        JsonElement limits = doc.RootElement.GetProperty("LIMITS");
        Assert.Equal(limits.GetProperty("layoutLinesMax").GetInt32(), LayoutCaps.LinesMax);
        Assert.Equal(limits.GetProperty("layoutLinePointsMax").GetInt32(), LayoutCaps.LinePointsMax);
        Assert.Equal(limits.GetProperty("layoutPointsMax").GetInt32(), LayoutCaps.PointsMax);
        Assert.Equal(limits.GetProperty("layoutBytesMax").GetInt64(), LayoutCaps.BytesMax);
    }

    [Fact]
    public void Should_Refuse_A_Document_Over_The_Byte_Cap_Unread()
    {
        byte[] head = Encoding.UTF8.GetBytes("{\"lines\":[]}");
        byte[] fits = new byte[LayoutCaps.BytesMax];
        Array.Fill(fits, (byte)' ');
        head.CopyTo(fits, 0);
        Assert.NotNull(StencilLayoutParser.Parse(fits));
        byte[] over = new byte[LayoutCaps.BytesMax + 1];
        Array.Fill(over, (byte)' ');
        head.CopyTo(over, 0);
        Assert.Null(StencilLayoutParser.Parse(over));
    }

    [Fact]
    public void Should_Cut_A_Line_Past_The_Per_Line_Cap_And_Drop_Lines_Past_The_Line_Cap()
    {
        LayoutLine longLine = new() { Points = [.. Enumerable.Range(0, LayoutCaps.LinePointsMax + 5).Select(i => new LayoutPoint(i, 1))] };
        StencilLayout one = LayoutCaps.Cap(new StencilLayout { Lines = [longLine] });
        Assert.Equal(LayoutCaps.LinePointsMax, one.Lines[0].Points.Count);
        Assert.Equal(LayoutCaps.LinePointsMax - 1, one.Lines[0].Points[^1].X);
        StencilLayout many = LayoutCaps.Cap(new StencilLayout { Lines = [.. Enumerable.Repeat(new LayoutLine(), LayoutCaps.LinesMax + 3)] });
        Assert.Equal(LayoutCaps.LinesMax, many.Lines.Count);
    }

    [Fact]
    public void Should_Cut_The_Line_That_Spends_The_Last_Of_The_Budget_And_Drop_The_Rest()
    {
        int per = LayoutCaps.LinePointsMax;
        int whole = LayoutCaps.PointsMax / per;
        LayoutLine full = new() { Points = [.. Enumerable.Range(0, per).Select(i => new LayoutPoint(i, 1))] };
        LayoutLine extra = new() { Points = [new LayoutPoint(0, 0)] };
        StencilLayout capped = LayoutCaps.Cap(new StencilLayout { Lines = [.. Enumerable.Repeat(full, whole), extra, extra] });
        Assert.Equal(whole, capped.Lines.Count);
        Assert.Equal(LayoutCaps.PointsMax, capped.Lines.Sum(l => l.Points.Count));
        StencilLayout small = new() { Lines = [extra, extra] };
        Assert.Same(small, LayoutCaps.Cap(small));
    }
}
