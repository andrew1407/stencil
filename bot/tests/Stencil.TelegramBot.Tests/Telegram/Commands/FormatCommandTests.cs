using Stencil.TelegramBot.Domain.Sessions;

namespace Stencil.TelegramBot.Tests.Telegram.Commands;

/// <summary><c>/format custom w h</c> takes each dim as cm, a fraction, or with a mm/in suffix; anything else is the usage reply and leaves the page alone.</summary>
public sealed class FormatCommandTests : IDisposable
{
    private const long _userId = 57;
    private const long _chatId = 68;

    private readonly HandlerRig _rig = new("bot-format", _userId, _chatId);

    public void Dispose() => _rig.Dispose();

    private async Task<UserSession> formatAsync(string command)
    {
        await _rig.Dispatch(command);
        return await _rig.Store.GetAsync(_userId);
    }

    [Theory]
    [InlineData("/format custom 10 15", 10.0, 15.0)]
    [InlineData("/format custom 21/2 29.7", 10.5, 29.7)]
    [InlineData("/format custom 148mm 21cm", 14.8, 21.0)]
    [InlineData("/format custom 17/2in 11in", 21.59, 27.94)]
    [InlineData("/format custom 1e1 .5", 10.0, 0.5)]
    public async Task Should_Set_Custom_Cm_Dims(string command, double widthCm, double heightCm)
    {
        UserSession session = await formatAsync(command);

        Assert.Equal("custom", session.Edits.PageFormat);
        Assert.Equal(widthCm, session.Edits.CustomPageWidth!.Value, 9);
        Assert.Equal(heightCm, session.Edits.CustomPageHeight!.Value, 9);
    }

    [Theory]
    [InlineData("/format custom 1/0 10")]
    [InlineData("/format custom 10 1/in")]
    [InlineData("/format custom 1//2 10")]
    [InlineData("/format custom 10 10px")]
    [InlineData("/format custom 0 10")]
    [InlineData("/format custom -1/2 10")]
    [InlineData("/format custom 10")]
    public async Task Should_Leave_The_Page_Alone_On_A_Malformed_Dim(string command)
    {
        UserSession session = await formatAsync(command);

        Assert.Null(session.Edits.PageFormat);
    }
}
