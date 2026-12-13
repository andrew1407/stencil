using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Sessions;

namespace Stencil.TelegramBot.Tests.Telegram.Commands;

/// <summary><c>/draw</c> percentages measure the picture as the chat shows it — after its crop and quarter turns — the frame the stored lines are drawn in, as a script's or a plan's are.</summary>
public sealed class DrawCommandTests : IDisposable
{
    private const long _userId = 55;
    private const long _chatId = 66;

    private readonly HandlerRig _rig = new("bot-draw", _userId, _chatId);

    public void Dispose() => _rig.Dispose();

    private Task seedAsync(int width, int height, EditState edits) =>
        _rig.Store.SaveAsync(new UserSession
        {
            UserId = _userId,
            OriginalImagePath = Path.Combine(_rig.DataDir, "orig.png"),
            OriginalWidth = width,
            OriginalHeight = height,
            Edits = edits,
        });

    private async Task<IReadOnlyList<LayoutPoint>> drawnAsync(string command)
    {
        await _rig.Dispatch(command);
        UserSession after = await _rig.Store.GetAsync(_userId);
        return after.Edits.Layout!.Lines[^1].Points;
    }

    [Fact]
    public async Task Should_Measure_Percentages_Against_The_Cropped_Picture()
    {
        await seedAsync(500, 500, new EditState { CropSpec = "x1=10% x2=90% y1=10% y2=90%" });

        IReadOnlyList<LayoutPoint> points = await drawnAsync("/draw rect 20%,20% 80%,80%");

        // The crop leaves 400x400, so 20%..80% is 80..320 — never 100..400 of the 500x500 original;
        // a closed shape is stored back to its first corner.
        Assert.Equal(
            [new LayoutPoint(80, 80), new LayoutPoint(320, 80), new LayoutPoint(320, 320), new LayoutPoint(80, 320), new LayoutPoint(80, 80)],
            points);
    }

    [Fact]
    public async Task Should_Measure_Percentages_Against_The_Turned_Picture()
    {
        await seedAsync(600, 300, new EditState { Rotate = 1 });

        IReadOnlyList<LayoutPoint> points = await drawnAsync("/draw line 50%,50% 100%,100%");

        // A quarter turn shows the 600x300 original as 300x600.
        Assert.Equal([new LayoutPoint(150, 300), new LayoutPoint(300, 600)], points);
    }

    [Fact]
    public async Task Should_Keep_Pixel_Points_As_Written()
    {
        await seedAsync(500, 500, new EditState { CropSpec = "x1=10% x2=90% y1=10% y2=90%" });

        IReadOnlyList<LayoutPoint> points = await drawnAsync("/draw line 10,20 30,40");

        Assert.Equal([new LayoutPoint(10, 20), new LayoutPoint(30, 40)], points);
    }

    /// <summary>A value the CLI would refuse at every later render — a filter that is no mode or colour, a pen width that is no finite number — is answered with the usage and never stored.</summary>
    [Theory]
    [InlineData("/filter anything")]
    [InlineData("/thickness Infinity")]
    [InlineData("/thickness NaN")]
    [InlineData("/points Infinity")]
    public async Task Should_Store_Nothing_For_A_Value_No_Render_Would_Take(string command)
    {
        await seedAsync(500, 500, new EditState());

        await _rig.Dispatch(command);

        UserSession after = await _rig.Store.GetAsync(_userId);
        Assert.Null(after.Edits.Filter);
        Assert.Equal(new EditState().Pen, after.Edits.Pen);
        Assert.Equal(0, _rig.Cli.EditCalls);
    }

    [Theory]
    [InlineData("/filter BW", "BW")]
    [InlineData("/filter #ff5623", "#ff5623")]
    [InlineData("/filter teal", "teal")]
    public async Task Should_Still_Take_A_Mode_In_Any_Case_Or_A_Colour_As_The_Filter(string command, string stored)
    {
        await seedAsync(500, 500, new EditState());

        await _rig.Dispatch(command);

        Assert.Equal(stored, (await _rig.Store.GetAsync(_userId)).Edits.Filter);
    }
}
