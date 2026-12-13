using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Tests.Llm.Conversation;

namespace Stencil.TelegramBot.Tests.Servers;

/// <summary>The one-shot prompts a tap arms — a new name, a description, a custom expiry: the next plain message is the answer and is consumed once, and a slash command sent instead supersedes the prompt, so the text after it is never taken as a name or a lifetime.</summary>
public sealed class PendingInputTests : ChatPersistenceTestBase
{
    private async Task<ProjectRecord> onServerAsync() =>
        (await ServerClient.ListProjectsAsync()).Single(static p => p.Id == ProjectId);

    private async Task<string?> pendingAsync() => (await _store.GetAsync(UserId)).PendingInput;

    [Fact]
    public async Task Should_Take_The_Next_Message_As_The_Name_Once()
    {
        await OpenProjectAsync();
        await Tap("name:menu");
        Assert.Equal(PendingInputs.PROJECT_NAME, await pendingAsync());

        await Send("Wall poster");

        Assert.Equal("Wall poster", (await onServerAsync()).Name);
        Assert.Equal("Wall poster", (await _store.GetAsync(UserId)).ActiveProjectName);
        Assert.Null(await pendingAsync());
    }

    [Fact]
    public async Task Should_Take_The_Next_Message_As_The_Description_And_A_Dash_As_None()
    {
        await OpenProjectAsync();
        await Tap("desc:menu");
        await Send("For the hallway");
        Assert.Equal("For the hallway", (await _store.GetAsync(UserId)).ActiveProjectDescription);
        Assert.Null(await pendingAsync());

        await Tap("desc:menu");
        await Send("-");

        Assert.True(string.IsNullOrEmpty((await _store.GetAsync(UserId)).ActiveProjectDescription));
    }

    [Fact]
    public async Task Should_Take_The_Next_Message_As_The_Custom_Expiry()
    {
        await OpenProjectAsync();
        await Tap("exp:custom");
        Assert.Equal(PendingInputs.EXPIRY_DURATION, await pendingAsync());
        long from = DateTimeOffset.UtcNow.ToUnixTimeMilliseconds();

        await Send("3 days");

        long expiresAt = (await onServerAsync()).ExpiresAt;
        Assert.InRange(expiresAt - from, TimeSpan.FromDays(3).TotalMilliseconds - 1, TimeSpan.FromDays(3).TotalMilliseconds + 60_000);
        Assert.Null(await pendingAsync());
    }

    /// <summary>An answer that is no duration changes nothing and does not re-arm the prompt: the usage is the reply.</summary>
    [Theory]
    [InlineData("-3 days")]
    [InlineData("soon")]
    public async Task Should_Set_No_Expiry_From_An_Answer_That_Is_No_Duration(string answer)
    {
        await OpenProjectAsync();
        long before = (await onServerAsync()).ExpiresAt;
        await Tap("exp:custom");

        await Send(answer);

        Assert.Equal(before, (await onServerAsync()).ExpiresAt);
        Assert.Equal(Replies.ExpireUsage(), Messages.Last().Text);
        Assert.Null(await pendingAsync());
    }

    [Theory]
    [InlineData("name:menu")]
    [InlineData("desc:menu")]
    [InlineData("exp:custom")]
    public async Task Should_Drop_The_Prompt_When_A_Command_Comes_Instead(string armed)
    {
        await OpenProjectAsync();
        ProjectRecord before = await onServerAsync();
        await Tap(armed);

        await Send("/status");
        Assert.Null(await pendingAsync());
        await Send("1 week");

        ProjectRecord after = await onServerAsync();
        Assert.Equal((before.Name, before.Description, before.ExpiresAt), (after.Name, after.Description, after.ExpiresAt));
        Assert.Equal("Poster", (await _store.GetAsync(UserId)).ActiveProjectName);
    }
}
