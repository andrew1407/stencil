using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Sessions;

namespace Stencil.TelegramBot.Tests.Telegram.Commands;

/// <summary><c>/tilt &lt;degrees&gt; [x y]</c>: the angle and pivot it stores, the note when the edge stops it short, and the usage for anything it cannot read.</summary>
public sealed class TiltCommandTests : IDisposable
{
    private const long _userId = 57;
    private const long _chatId = 68;

    private readonly HandlerRig _rig = new("bot-tilt", _userId, _chatId);

    public void Dispose() => _rig.Dispose();

    private Task seedAsync(EditState edits) =>
        _rig.Store.SaveAsync(new UserSession
        {
            UserId = _userId,
            OriginalImagePath = Path.Combine(_rig.DataDir, "orig.png"),
            OriginalWidth = 200,
            OriginalHeight = 100,
            Edits = edits,
        });

    [Fact]
    public async Task Should_Tilt_About_The_Centre_Or_The_Given_Pixel()
    {
        await seedAsync(new EditState());
        await _rig.Dispatch("/tilt 7.5");
        Assert.Equal(new ImageTurn(7.5, 0, 0), (await _rig.Store.GetAsync(_userId)).Edits.Turn);

        await seedAsync(new EditState());
        await _rig.Dispatch("/tilt -30 0 0");
        ImageTurn turn = (await _rig.Store.GetAsync(_userId)).Edits.Turn!;
        Assert.Equal(new ImageTurn(0, 0, 0).About(-30, 0, 0, 200, 100), turn);
    }

    [Fact]
    public async Task Should_Say_So_When_The_Edge_Stops_The_Lines_Short()
    {
        LayoutLine line = new() { Points = [new LayoutPoint(100, 50), new LayoutPoint(180, 50)] };
        await seedAsync(new EditState { Layout = new StencilLayout { Lines = [line] } });

        await _rig.Dispatch("/tilt 90");

        // The end point meets the bottom edge where sin θ = 50/80.
        Assert.Contains(_rig.Messages, m => m.Text == "tilted 38.68° (stopped at the edge)");
    }

    [Theory]
    [InlineData("/tilt")]
    [InlineData("/tilt seven")]
    [InlineData("/tilt 400")]
    [InlineData("/tilt 10 5")]
    [InlineData("/tilt 10 5 y")]
    public async Task Should_Answer_With_The_Usage_When_The_Arguments_Do_Not_Read(string command)
    {
        await seedAsync(new EditState());
        await _rig.Dispatch(command);
        Assert.StartsWith("tilt takes degrees", _rig.LastText);
        Assert.Null((await _rig.Store.GetAsync(_userId)).Edits.Turn);
    }
}
