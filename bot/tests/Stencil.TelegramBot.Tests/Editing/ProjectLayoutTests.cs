using System.Text.Json;
using System.Text.Json.Nodes;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;

namespace Stencil.TelegramBot.Tests.Editing;

/// <summary>The project-layout round trip, pinned as one because read and write are each other's inverse: <see cref="ProjectLayoutMapper"/> rebuilds the edit state from a fetched layout (rotated-space crop → CLI crop in original pixels) and <see cref="ProjectLayoutWriter"/> saves it back.</summary>
public sealed class ProjectLayoutTests
{
    // The actual "cat" project: original 500x330, rotated one quarter, cropped in that
    // rotated space to 330x467, one yellow line, no filter.
    private const string _catLayout = """
    {
      "imageWidth": 330, "imageHeight": 467,
      "imageFilter": "none", "filterColor": "#7c3aed",
      "rotationQuarters": 1,
      "cropRect": { "x": 0, "y": 16, "w": 330, "h": 467 },
      "lines": [ { "color": "#FFFF00", "style": "solid", "locked": false,
                   "points": [ {"x": 238.3, "y": 165}, {"x": 71.3, "y": 206} ],
                   "fillColor": "transparent" } ]
    }
    """;

    private static JsonElement parse(string json) => JsonDocument.Parse(json).RootElement;

    private static JsonElement built(string? baseLayout, EditState edits, int w, int h) =>
        JsonSerializer.Deserialize<JsonElement>(
            ProjectLayoutWriter.Build(baseLayout, edits, w, h).ToJsonString());

    // ── reading a fetched layout ──

    /// <summary>A line another client stored malformed is skipped: the project still opens with the lines that read.</summary>
    [Fact]
    public void Should_Skip_The_Lines_That_Do_Not_Read_And_Keep_The_Rest()
    {
        EditState edits = ProjectLayoutMapper.ToEditState(parse(
            """{"lines":[5,null,{"points":"x"},{"points":[null]},{"thickness":"wide"},{"points":[{"x":1,"y":2},{"x":3,"y":4}]}]}"""), 100, 100);

        LayoutLine line = Assert.Single(edits.Layout!.Lines);
        Assert.Equal([new LayoutPoint(1, 2), new LayoutPoint(3, 4)], line.Points);
    }

    [Fact]
    public void Should_Map_A_Real_Rotated_And_Cropped_Project()
    {
        EditState edits = ProjectLayoutMapper.ToEditState(parse(_catLayout), 500, 330);

        Assert.Equal(1, edits.Rotate);
        Assert.Null(edits.Filter);                                  // imageFilter "none"
        Assert.Equal("x1=16px x2=483px y1=0px y2=329px", edits.CropSpec); // un-rotated to original space
        Assert.NotNull(edits.Layout);
        Assert.Single(edits.Layout!.Lines);
        Assert.Equal("#FFFF00", edits.Layout.Lines[0].Color);
    }

    [Fact]
    public void Should_Resolve_A_Custom_Filter_To_The_Tint_Colour()
    {
        var layout = parse("""{ "imageFilter": "custom", "filterColor": "#ff5623", "lines": [] }""");
        Assert.Equal("#ff5623", ProjectLayoutMapper.ToEditState(layout, 100, 100).Filter);
    }

    [Theory]
    [InlineData("bw")]
    [InlineData("sepia")]
    [InlineData("invert")]
    [InlineData("contour")]
    public void Should_Map_Named_Filters_Through(string mode)
    {
        var layout = parse($$"""{ "imageFilter": "{{mode}}", "lines": [] }""");
        Assert.Equal(mode, ProjectLayoutMapper.ToEditState(layout, 100, 100).Filter);
    }

    [Fact]
    public void Should_Read_W_H_And_The_Legacy_Width_Height_Keys_For_Crop_Rect_And_Write_Them_Canonical()
    {
        // Canonical browser form {x,y,w,h} reads.
        var canonical = parse("""{ "cropRect": {"x":0,"y":16,"w":330,"h":467}, "rotationQuarters": 1, "lines": [] }""");
        Assert.Equal("x1=16px x2=483px y1=0px y2=329px",
            ProjectLayoutMapper.ToEditState(canonical, 500, 330).CropSpec);
        // The legacy {width,height} spelling projects saved before the rename carry still reads the same.
        var old = parse("""{ "cropRect": {"x":0,"y":16,"width":330,"height":467}, "rotationQuarters": 1, "lines": [] }""");
        Assert.Equal("x1=16px x2=483px y1=0px y2=329px",
            ProjectLayoutMapper.ToEditState(old, 500, 330).CropSpec);
        // Preserved through a save, it goes back out in the canonical keys alone.
        JsonObject built = ProjectLayoutWriter.Build(
            """{ "cropRect": {"x":1,"y":2,"width":3,"height":4}, "lines": [] }""", new EditState(), 10, 10);
        var rect = Assert.IsType<JsonObject>(built["cropRect"]);
        Assert.Equal(["x", "y", "w", "h"], rect.Select(static kv => kv.Key).ToArray());
        Assert.Equal(3, (int)rect["w"]!);
        Assert.Equal(4, (int)rect["h"]!);
    }

    [Fact]
    public void Should_Read_A_Mirrored_Layout_And_Unmirror_Its_Crop()
    {
        var layout = parse("""{ "cropRect": {"x":10,"y":0,"w":30,"h":80}, "mirrored": true, "lines": [] }""");
        EditState edits = ProjectLayoutMapper.ToEditState(layout, 100, 80);
        Assert.True(edits.Flip);
        Assert.Equal("x1=60px x2=90px y1=0px y2=80px", edits.CropSpec);
        Assert.False(ProjectLayoutMapper.ToEditState(parse("""{ "mirrored": "yes", "lines": [] }"""), 100, 80).Flip);
    }

    [Fact]
    public void Should_Write_Mirrored_Only_While_Flipped()
    {
        JsonElement on = built("""{ "mirrored": true }""", new EditState { Flip = true }, 10, 10);
        Assert.True(on.GetProperty("mirrored").GetBoolean());
        JsonElement off = built("""{ "mirrored": true }""", new EditState(), 10, 10);
        Assert.False(off.TryGetProperty("mirrored", out _));
    }

    [Fact]
    public void Should_Skip_A_Full_Cover_Crop()
    {
        var layout = parse("""{ "rotationQuarters": 0, "cropRect": {"x":0,"y":0,"w":100,"h":80}, "lines": [] }""");
        EditState edits = ProjectLayoutMapper.ToEditState(layout, 100, 80);
        Assert.Null(edits.CropSpec);   // covers the whole original — no crop
        Assert.Equal(0, edits.Rotate);
        Assert.Null(edits.Layout);     // no lines
    }

    // ── writing it back ──

    /// <summary>The session keeps the base without its lines (they live in the edit state); every save writes the same bytes.</summary>
    [Fact]
    public void Should_Keep_A_Session_Base_Without_Lines_That_Builds_The_Same_Layout()
    {
        EditState edits = ProjectLayoutMapper.ToEditState(parse(_catLayout), 500, 330);
        string kept = ProjectLayoutWriter.SessionBase(_catLayout)!;

        Assert.Equal(0, parse(kept).GetProperty("lines").GetArrayLength());
        Assert.Equal(ProjectLayoutWriter.BuildJson(_catLayout, edits, 330, 467), ProjectLayoutWriter.BuildJson(kept, edits, 330, 467));
        Assert.Equal("{not json", ProjectLayoutWriter.SessionBase("{not json"));
    }

    [Fact]
    public void Should_Preserve_Crop_And_Page_While_Updating_Bot_Fields()
    {
        // A fetched project layout the bot doesn't fully model (crop + page + formulas).
        string baseLayout = """
        {
          "imageWidth": 330, "imageHeight": 467,
          "imageFilter": "none", "rotationQuarters": 1,
          "cropRect": { "x": 0, "y": 16, "w": 330, "h": 467 },
          "pageSize": "A4", "allowFormulas": true, "formulaX": "x*2",
          "lines": []
        }
        """;
        var edits = new EditState
        {
            Rotate = 1,
            Filter = "#ff5623",
            Layout = new StencilLayout { Lines = [new LayoutLine { Points = [new LayoutPoint(1, 2)] }] },
        };

        JsonElement el = built(baseLayout, edits, 330, 467);

        Assert.Equal("A4", el.GetProperty("pageSize").GetString());
        Assert.True(el.GetProperty("allowFormulas").GetBoolean());
        Assert.Equal("x*2", el.GetProperty("formulaX").GetString());
        Assert.Equal(330, el.GetProperty("cropRect").GetProperty("w").GetInt32());
        Assert.Equal(467, el.GetProperty("cropRect").GetProperty("h").GetInt32());
        Assert.Equal("custom", el.GetProperty("imageFilter").GetString());
        Assert.Equal("#ff5623", el.GetProperty("filterColor").GetString());
        Assert.Equal(1, el.GetProperty("rotationQuarters").GetInt32());
        Assert.Equal(1, el.GetProperty("lines").GetArrayLength());
    }

    [Theory]
    [InlineData("invert")]
    [InlineData("contour")]
    public void Should_Keep_Invert_And_Contour_As_Named_Filters(string mode)
    {
        JsonElement el = built(null, new EditState { Filter = mode }, 100, 100);

        Assert.Equal(mode, el.GetProperty("imageFilter").GetString()); // NOT coerced to custom
        Assert.False(el.TryGetProperty("filterColor", out _));
    }

    [Fact]
    public void Should_Override_The_Fetched_Page_Size_With_The_Page_Format()
    {
        JsonElement el = built("""{ "pageSize": "A4", "lines": [] }""", new EditState { PageFormat = "B5" }, 100, 100);

        Assert.Equal("B5", el.GetProperty("pageSize").GetString());
    }

    [Fact]
    public void Should_Carry_The_Cm_Dimensions_For_A_Custom_Page_Format()
    {
        var edits = new EditState { PageFormat = "custom", CustomPageWidth = 10, CustomPageHeight = 15.5 };
        JsonElement el = built(null, edits, 100, 100);

        Assert.Equal("custom", el.GetProperty("pageSize").GetString());
        Assert.Equal(10, el.GetProperty("customPageWidth").GetDouble());
        Assert.Equal(15.5, el.GetProperty("customPageHeight").GetDouble());
    }

    [Fact]
    public void Should_Build_A_Fresh_Layout_When_No_Base_Is_Given()
    {
        JsonElement el = built(null, new EditState { Filter = "bw" }, 640, 480);

        Assert.Equal("bw", el.GetProperty("imageFilter").GetString());
        Assert.Equal(0, el.GetProperty("rotationQuarters").GetInt32());
        Assert.Equal(640, el.GetProperty("imageWidth").GetInt32());
        Assert.Equal(0, el.GetProperty("lines").GetArrayLength());
    }

    // ── the two together ──

    [Fact]
    public void Should_Keep_The_Bot_Owned_Fields_On_Write_Then_Read()
    {
        // Map the fetched project, write it straight back, and map it again: the fields the bot
        // owns (rotation, filter, crop, lines) must survive the round trip unchanged.
        EditState first = ProjectLayoutMapper.ToEditState(parse(_catLayout), 500, 330);
        JsonElement written = built(_catLayout, first, 330, 467);
        EditState second = ProjectLayoutMapper.ToEditState(written, 500, 330);

        Assert.Equal(first.Rotate, second.Rotate);
        Assert.Equal(first.Filter, second.Filter);
        Assert.Equal(first.CropSpec, second.CropSpec);
        Assert.Equal(first.Layout!.Lines.Count, second.Layout!.Lines.Count);
        Assert.Equal(first.Layout.Lines[0].Color, second.Layout.Lines[0].Color);
    }
}
