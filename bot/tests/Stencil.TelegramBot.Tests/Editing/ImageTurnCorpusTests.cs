using System.Text.Json;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;

namespace Stencil.TelegramBot.Tests.Editing;

/// <summary>Walks the shared image-turn corpus <c>common/fixtures/geometry/turn.json</c> through <see cref="ImageTurn"/> and <see cref="TurnLines"/> (the core turnGeometry port), within its 1e-6, and pins the pivot the CLI's --tilt-at is handed.</summary>
public sealed class ImageTurnCorpusTests
{
    private const double _tolerance = 1e-6;

    private static readonly Lazy<string> _raw = new(() =>
        File.ReadAllText(SharedFixtures.PathOf("common", "fixtures", "geometry", "turn.json")));

    public static TheoryData<string, int> Cases()
    {
        using JsonDocument doc = JsonDocument.Parse(_raw.Value);
        TheoryData<string, int> data = new();
        foreach (string section in new[] { "normalize", "about", "quarter", "mirror", "edit" })
        {
            int count = doc.RootElement.GetProperty(section).GetArrayLength();
            for (int i = 0; i < count; i++)
            {
                data.Add(section, i);
            }
        }
        return data;
    }

    [Theory]
    [MemberData(nameof(Cases))]
    public void Should_Match_The_Corpus_Case(string section, int index)
    {
        using JsonDocument doc = JsonDocument.Parse(_raw.Value);
        JsonElement c = doc.RootElement.GetProperty(section)[index];
        switch (section)
        {
            case "normalize":
                Assert.Equal(c[1].GetDouble(), ImageTurn.NormalizeDegrees(c[0].GetDouble()), _tolerance);
                break;
            case "about":
                assertTurn(c.GetProperty("expect"), turnOf(c.GetProperty("turn")).About(c.GetProperty("degrees").GetDouble(),
                    x(c.GetProperty("pivot")), y(c.GetProperty("pivot")), c.GetProperty("w").GetDouble(), c.GetProperty("h").GetDouble()));
                break;
            case "quarter":
                assertTurn(c.GetProperty("expect"), turnOf(c.GetProperty("turn")).Quarter(c.GetProperty("clockwise").GetBoolean()));
                break;
            case "mirror":
                assertTurn(c.GetProperty("expect"), turnOf(c.GetProperty("turn")).Mirror());
                break;
            default:
                assertEdit(c);
                break;
        }
    }

    [Theory]
    [InlineData(30, 10, 20, 100, 80)]
    [InlineData(-12.25, 120.5, 80, 640, 480)]
    [InlineData(179, -5, 300, 200, 100)]
    public void Should_Hand_The_Cli_The_Pivot_A_Tilt_Was_Made_About(double degrees, double px, double py, double w, double h)
    {
        TiltSpec tilt = new ImageTurn(0, 0, 0).About(degrees, px, py, w, h).ToTilt(w, h)!;
        Assert.Equal(degrees, tilt.Degrees, _tolerance);
        Assert.Equal(px, tilt.X!.Value, _tolerance);
        Assert.Equal(py, tilt.Y!.Value, _tolerance);
        Assert.Equal(new TiltSpec(7.5), new ImageTurn(7.5, 0, 0).ToTilt(w, h));
        Assert.Null(new ImageTurn(0, 3, 4).ToTilt(w, h));
    }

    [Fact]
    public void Should_Turn_One_Line_Alone_As_The_Corpus_Says()
    {
        using JsonDocument doc = JsonDocument.Parse(File.ReadAllText(SharedFixtures.PathOf("common", "fixtures", "geometry", "turn.json")));
        LayoutLine other = new() { Points = [new LayoutPoint(1, 1), new LayoutPoint(2, 2)] };
        foreach (JsonElement c in doc.RootElement.GetProperty("line").EnumerateArray())
        {
            LayoutLine line = new() { Points = [.. c.GetProperty("points").EnumerateArray().Select(p => new LayoutPoint(x(p), y(p)))] };
            JsonElement pivot = c.GetProperty("pivot");
            bool hasPivot = pivot.ValueKind == JsonValueKind.Object;
            var (applied, lines) = TurnLines.EditOne([other, line], -1, c.GetProperty("degrees").GetDouble(),
                hasPivot ? x(pivot) : null, hasPivot ? y(pivot) : null, c.GetProperty("w").GetDouble(), c.GetProperty("h").GetDouble())!.Value;
            Assert.Equal(c.GetProperty("expectDegrees").GetDouble(), applied, _tolerance);
            Assert.Same(other, lines[0]);
            JsonElement[] want = [.. c.GetProperty("expectPoints").EnumerateArray()];
            for (int i = 0; i < want.Length; i++)
            {
                Assert.Equal(x(want[i]), lines[1].Points[i].X, _tolerance);
                Assert.Equal(y(want[i]), lines[1].Points[i].Y, _tolerance);
            }
        }
        Assert.Null(TurnLines.EditOne([other], 2, 5, null, null, 10, 10));
        Assert.Null(TurnLines.EditOne([other], 0, 5, null, null, 10, 10));
    }

    private static void assertEdit(JsonElement c)
    {
        LayoutLine line = new() { Points = [.. c.GetProperty("points").EnumerateArray().Select(p => new LayoutPoint(x(p), y(p)))] };
        JsonElement pivot = c.GetProperty("pivot");
        var (applied, lines, turn) = TurnLines.Edit([line], turnOf(c.GetProperty("turn")), c.GetProperty("degrees").GetDouble(),
            x(pivot), y(pivot), c.GetProperty("w").GetDouble(), c.GetProperty("h").GetDouble());
        Assert.Equal(c.GetProperty("expectDegrees").GetDouble(), applied, _tolerance);
        assertTurn(c.GetProperty("expectTurn"), turn);
        JsonElement[] want = [.. c.GetProperty("expectPoints").EnumerateArray()];
        Assert.Equal(want.Length, lines[0].Points.Count);
        for (int i = 0; i < want.Length; i++)
        {
            Assert.Equal(x(want[i]), lines[0].Points[i].X, _tolerance);
            Assert.Equal(y(want[i]), lines[0].Points[i].Y, _tolerance);
        }
    }

    private static ImageTurn turnOf(JsonElement t) =>
        new(t.GetProperty("degrees").GetDouble(), t.GetProperty("dx").GetDouble(), t.GetProperty("dy").GetDouble());

    private static void assertTurn(JsonElement want, ImageTurn got)
    {
        Assert.Equal(want.GetProperty("degrees").GetDouble(), got.Degrees, _tolerance);
        Assert.Equal(want.GetProperty("dx").GetDouble(), got.Dx, _tolerance);
        Assert.Equal(want.GetProperty("dy").GetDouble(), got.Dy, _tolerance);
    }

    private static double x(JsonElement p) => p.GetProperty("x").GetDouble();

    private static double y(JsonElement p) => p.GetProperty("y").GetDouble();
}
