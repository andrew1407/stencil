using Stencil.TelegramBot.Application.Llm;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Sessions;

namespace Stencil.TelegramBot.Tests.Llm.Prompt;

/// <summary>The plan's `tilt` op: folded into the session and handed to the CLI as --tilt, its later layout coordinates turned about the same pivot, and a variant's tilt kept off the session.</summary>
public sealed class PromptTiltTests : PromptServiceTestBase
{
    public PromptTiltTests(PromptServiceFixture fixture) : base(fixture) { }

    [Fact]
    public async Task Should_Tilt_The_Session_And_Turn_A_Later_Layout_About_The_Same_Pivot()
    {
        await SeedImage();
        Reply(
            """
            {"reply":"tilted","actions":[
              {"op":"tilt","degrees":90},
              {"op":"layout","lines":[{"points":[{"x":320,"y":0},{"x":320,"y":240}]}]}]}
            """);

        PromptOutcome outcome = await Prompt("tilt it a quarter and draw a line");

        Assert.True(outcome.Mutated);
        await _editing.RenderAsync(UserId);
        Assert.Equal(new TiltSpec(90), _cli.LastRequest!.Tilt);
        // (320, 0) turns 90° clockwise about the 640x480 centre (320, 240) to (560, 240).
        UserSession session = await _store.GetAsync(UserId);
        LayoutPoint first = session.Edits.Layout!.Lines[0].Points[0];
        Assert.Equal(560, first.X, 6);
        Assert.Equal(240, first.Y, 6);
    }

    [Fact]
    public async Task Should_Map_A_Pivot_Through_An_Earlier_Crop_As_The_Layout_Points_Are()
    {
        await SeedImage();
        Reply(
            """
            {"reply":"cropped and tilted","actions":[
              {"op":"crop","spec":{"x1":"100px"}},
              {"op":"tilt","degrees":90,"x":370,"y":240},
              {"op":"layout","lines":[{"points":[{"x":370,"y":0}]}]}]}
            """);

        PromptOutcome outcome = await Prompt("crop, tilt about the middle, draw");

        Assert.True(outcome.Mutated);
        // (370, 240) less the crop's 100 is the 540x480 view's centre; (370, 0) → (270, 0) turns to (510, 240).
        UserSession session = await _store.GetAsync(UserId);
        LayoutPoint first = session.Edits.Layout!.Lines[0].Points[0];
        Assert.Equal(510, first.X, 6);
        Assert.Equal(240, first.Y, 6);
    }

    [Fact]
    public async Task Should_Render_A_Variants_Pivot_Tilt_Without_Touching_The_Session()
    {
        await SeedImage();
        int baseline = _cli.EditCalls;
        Reply(
            """
            {"reply":"one tilted take","actions":[],"variants":[
              {"label":"tilted","actions":[{"op":"tilt","degrees":-5,"x":100,"y":120.5}]}]}
            """);

        PromptOutcome outcome = await Prompt("show it tilted");

        Assert.Single(outcome.Renders);
        TiltSpec tilt = _cli.Requests.Skip(baseline).Single().Tilt!;
        Assert.Equal(-5, tilt.Degrees, 9);
        Assert.Equal(100, tilt.X!.Value, 6);
        Assert.Equal(120.5, tilt.Y!.Value, 6);
        Assert.Null((await _store.GetAsync(UserId)).Edits.Turn);
    }
}
