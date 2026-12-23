using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Sessions;

namespace Stencil.TelegramBot.Tests.Telegram.Commands;

/// <summary><c>/rotateline &lt;n&gt; &lt;degrees&gt; [x y]</c>: the one line it turns, the note when the edge stops it, a missing line, the usage, and the undo step it takes.</summary>
public sealed class RotateLineCommandTests : IDisposable
{
    private const long _userId = 59;
    private const long _chatId = 70;

    private readonly HandlerRig _rig = new("bot-rotateline", _userId, _chatId);

    public void Dispose() => _rig.Dispose();

    private Task seedAsync() =>
        _rig.Store.SaveAsync(new UserSession
        {
            UserId = _userId,
            OriginalImagePath = Path.Combine(_rig.DataDir, "orig.png"),
            OriginalWidth = 200,
            OriginalHeight = 100,
            Edits = new EditState
            {
                Layout = new StencilLayout
                {
                    Lines =
                    [
                        new LayoutLine { Points = [new LayoutPoint(10, 10), new LayoutPoint(30, 10)] },
                        new LayoutLine { Points = [new LayoutPoint(100, 50), new LayoutPoint(180, 50)] },
                    ],
                },
            },
        });

    private async Task<LayoutPoint> pointAsync(int line, int point) =>
        (await _rig.Store.GetAsync(_userId)).Edits.Layout!.Lines[line].Points[point];

    [Fact]
    public async Task Should_Turn_One_Line_About_Its_Centre_Or_The_Given_Pixel()
    {
        await seedAsync();
        await _rig.Dispatch("/rotateline 1 90");
        LayoutPoint end = await pointAsync(0, 1);
        Assert.Equal(20, end.X, 9);
        Assert.Equal(20, end.Y, 9);
        Assert.Equal(new LayoutPoint(180, 50), await pointAsync(1, 1));

        await _rig.Dispatch("/rotateline -1 90 140 50");
        end = await pointAsync(1, 1);
        Assert.Equal(140, end.X, 9);
        Assert.Equal(90, end.Y, 9);

        await _rig.Dispatch("/undo");
        Assert.Equal(new LayoutPoint(180, 50), await pointAsync(1, 1));
    }

    [Fact]
    public async Task Should_Say_So_When_The_Edge_Stops_It_Or_The_Line_Is_Missing()
    {
        await seedAsync();
        await _rig.Dispatch("/rotateline 2 90 100 50");

        // The end point meets the bottom edge where sin θ = 50/80.
        Assert.Contains(_rig.Messages, m => m.Text == "rotated line 2 by 38.68° (stopped at the edge)");
        await _rig.Dispatch("/rotateline 3 10");
        Assert.StartsWith("there is no line 3", _rig.LastText);
    }

    [Theory]
    [InlineData("/rotateline")]
    [InlineData("/rotateline 1")]
    [InlineData("/rotateline 0 30")]
    [InlineData("/rotateline 1.5 30")]
    [InlineData("/rotateline 1 400")]
    [InlineData("/rotateline 1 30 5")]
    public async Task Should_Answer_With_The_Usage_When_The_Arguments_Do_Not_Read(string command)
    {
        await seedAsync();
        await _rig.Dispatch(command);
        Assert.StartsWith("rotateline takes a line and degrees", _rig.LastText);
        Assert.Equal(new LayoutPoint(30, 10), await pointAsync(0, 1));
    }
}
