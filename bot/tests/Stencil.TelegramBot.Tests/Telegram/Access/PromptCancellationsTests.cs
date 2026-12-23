using Stencil.TelegramBot.Bot.Telegram.Access;

namespace Stencil.TelegramBot.Tests.Telegram.Access;

/// <summary>A stop cancels its turn at once, and the turn's own last word waits for the tap's answer.</summary>
public sealed class PromptCancellationsTests
{
    private const long _userId = 77;

    private readonly PromptCancellations _cancellations = new();

    [Fact]
    public async Task Should_Cancel_At_Once_And_Hold_The_Turn_Until_The_Stop_Is_Announced()
    {
        using PromptCancellations.Registration turn = _cancellations.Begin(_userId, CancellationToken.None);
        TaskCompletionSource sent = new();

        Task<bool> stop = _cancellations.CancelAsync(_userId, () => sent.Task);

        Assert.True(turn.Token.IsCancellationRequested);
        Assert.False(turn.StopAnnounced.IsCompleted);
        sent.SetResult();
        Assert.True(await stop);
        await turn.StopAnnounced.WaitAsync(TimeSpan.FromSeconds(10));
    }

    [Fact]
    public async Task Should_Release_The_Turn_When_The_Announcement_Fails()
    {
        using PromptCancellations.Registration turn = _cancellations.Begin(_userId, CancellationToken.None);

        await Assert.ThrowsAsync<HttpRequestException>(() =>
            _cancellations.CancelAsync(_userId, () => Task.FromException(new HttpRequestException("down"))));

        Assert.True(turn.Token.IsCancellationRequested);
        await turn.StopAnnounced.WaitAsync(TimeSpan.FromSeconds(10));
    }

    [Fact]
    public async Task Should_Announce_Nothing_When_No_Turn_Is_Running()
    {
        _cancellations.Begin(_userId, CancellationToken.None).Dispose();
        bool announced = false;

        Assert.False(await _cancellations.CancelAsync(_userId, () => { announced = true; return Task.CompletedTask; }));

        Assert.False(announced);
    }

    [Fact]
    public void Should_Hold_Nothing_When_A_Newer_Turn_Cancels_The_Older()
    {
        using PromptCancellations.Registration older = _cancellations.Begin(_userId, CancellationToken.None);
        using PromptCancellations.Registration newer = _cancellations.Begin(_userId, CancellationToken.None);

        Assert.True(older.Token.IsCancellationRequested);
        Assert.True(older.StopAnnounced.IsCompleted);
        Assert.False(newer.Token.IsCancellationRequested);
    }
}
