using System.Text.Json;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Tests.Editing;

/// <summary>The tilt through <see cref="EditingService"/>: the --tilt it hands the CLI, the lines turning along and stopping at the edge, the quarter turns and flips it rides, undo, and the project layout's <c>imageTurn</c>.</summary>
public sealed class EditingTiltTests : EditingServiceTestBase
{
    [Fact]
    public async Task Should_Hand_The_Cli_A_Centre_Tilt_Then_The_Pivot_Of_A_Composed_One()
    {
        // The mock CLI's blank is 640x480.
        await _service.BlankAsync(UserId, new BlankSpec());
        TiltOutcome first = await _service.TiltAsync(UserId, 7.5, null, null);
        Assert.Equal(new TiltOutcome(7.5, 320, 240), first);
        await _service.RenderAsync(UserId);
        Assert.Equal(new TiltSpec(7.5), _cli.LastRequest!.Tilt);

        await _service.TiltAsync(UserId, -37.5, 320, 240);
        await _service.RenderAsync(UserId);
        Assert.Equal(-30, _cli.LastRequest!.Tilt!.Degrees, 9);
        Assert.Null(_cli.LastRequest!.Tilt!.X);
    }

    [Fact]
    public async Task Should_Refuse_A_Tilt_That_Would_Leave_Only_A_Shift()
    {
        await _service.BlankAsync(UserId, new BlankSpec());
        await _service.TiltAsync(UserId, 30, 0, 0);
        TiltOutcome undone = await _service.TiltAsync(UserId, -30, null, null);
        Assert.Equal(0.0, undone.Applied);
        await _service.RenderAsync(UserId);
        Assert.Equal(30, _cli.LastRequest!.Tilt!.Degrees, 9);
    }

    [Fact]
    public async Task Should_Turn_The_Lines_Along_And_Stop_Where_One_Would_Leave_The_Picture()
    {
        await _service.BlankAsync(UserId, new BlankSpec());
        await _service.ApplyLayoutAsync(UserId, new StencilLayout
        {
            Lines = [new LayoutLine { Points = [new LayoutPoint(320, 400), new LayoutPoint(560, 400)] }],
        });

        TiltOutcome outcome = await _service.TiltAsync(UserId, 45, 320, 400);

        // The end point meets the bottom edge (y 480) where sin θ = 80/240.
        Assert.Equal(Math.Asin(1.0 / 3.0) * 180.0 / Math.PI, outcome.Applied, 6);
        UserSession session = await _store.GetAsync(UserId);
        LayoutPoint end = session.Edits.Layout!.Lines[0].Points[1];
        Assert.Equal(320 + 240 * Math.Sqrt(8.0 / 9.0), end.X, 4);
        Assert.Equal(480, end.Y, 4);
        Assert.Contains("tilt 19.47°", Replies.DescribeEdits(session.Edits));

        await _service.UndoAsync(UserId);
        Assert.Null((await _store.GetAsync(UserId)).Edits.Turn);
    }

    [Fact]
    public async Task Should_Turn_The_Shift_On_A_Quarter_Turn_And_Mirror_The_Tilt_On_A_Flip()
    {
        await _service.BlankAsync(UserId, new BlankSpec());
        await _service.TiltAsync(UserId, 12, 10, 20);
        ImageTurn tilted = (await _store.GetAsync(UserId)).Edits.Turn!;

        await _service.RotateAsync(UserId, 1);
        Assert.Equal(tilted.Quarter(clockwise: true), (await _store.GetAsync(UserId)).Edits.Turn);

        await _service.FlipAsync(UserId);
        Assert.Equal(tilted.Quarter(clockwise: true).Mirror(), (await _store.GetAsync(UserId)).Edits.Turn);
    }

    [Fact]
    public void Should_Write_ImageTurn_Only_When_Tilted_And_Read_Back_Only_A_Well_Formed_One()
    {
        EditState tilted = new() { Turn = new ImageTurn(30, 1.5, -2) };
        JsonElement written = parse(ProjectLayoutWriter.BuildJson("""{"imageTurn":{"degrees":5,"dx":0,"dy":0}}""", tilted, 100, 80));
        Assert.Equal(30, written.GetProperty("imageTurn").GetProperty("degrees").GetDouble());
        Assert.Equal(new ImageTurn(30, 1.5, -2), ProjectLayoutMapper.ToEditState(written, 100, 80).Turn);

        JsonElement cleared = parse(ProjectLayoutWriter.BuildJson(written.GetRawText(), new EditState(), 100, 80));
        Assert.False(cleared.TryGetProperty("imageTurn", out _));

        Assert.Equal(-170, ProjectLayoutMapper.ToEditState(parse("""{"imageTurn":{"degrees":190,"dx":0,"dy":0}}"""), 9, 9).Turn!.Degrees, 9);
        Assert.Null(ProjectLayoutMapper.ToEditState(parse("""{"imageTurn":{"degrees":"7","dx":0,"dy":0}}"""), 9, 9).Turn);
        Assert.Null(ProjectLayoutMapper.ToEditState(parse("""{"imageTurn":{"degrees":7,"dx":0}}"""), 9, 9).Turn);
        Assert.Null(ProjectLayoutMapper.ToEditState(parse("""{"imageTurn":[7,0,0]}"""), 9, 9).Turn);
    }

    private static JsonElement parse(string json)
    {
        using JsonDocument doc = JsonDocument.Parse(json);
        return doc.RootElement.Clone();
    }
}
