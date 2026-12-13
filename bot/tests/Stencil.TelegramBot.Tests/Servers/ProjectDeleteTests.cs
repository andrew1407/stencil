using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Tests.Llm.Conversation;

namespace Stencil.TelegramBot.Tests.Servers;

/// <summary><c>/delete</c> and its taps: the server's copy of the open project is removed only by the word <c>confirm</c> or the confirm button — the bare command, the menu tap, any other word and the cancel tap all leave it — and the working image outlives the removal.</summary>
public sealed class ProjectDeleteTests : ChatPersistenceTestBase
{
    private async Task<bool> onServerAsync() =>
        (await ServerClient.ListProjectsAsync()).Any(static p => p.Id == ProjectId);

    [Theory]
    [InlineData("/delete")]
    [InlineData("/delete confirm")]
    public async Task Should_Ask_For_An_Open_Project_First(string command)
    {
        await Send(command);

        Assert.Equal(Replies.DeleteNeedsProject(), Messages.Last().Text);
    }

    [Theory]
    [InlineData("/delete", false)]
    [InlineData("/delete Poster", false)]
    [InlineData("/delete yes", false)]
    [InlineData("/delete confirmed", false)]
    [InlineData("del:menu", true)]
    public async Task Should_Only_Ask_Until_The_Removal_Is_Confirmed(string input, bool tapped)
    {
        await OpenProjectAsync();

        await (tapped ? Tap(input) : Send(input));

        SendMessageRequest asked = Messages.Last();
        Assert.Equal(Replies.DeleteConfirmPrompt("Poster", Server), asked.Text);
        Assert.Equal(
            ["del:confirm", "del:cancel"],
            asked.ReplyMarkup!.InlineKeyboard.SelectMany(static row => row).Select(static b => b.CallbackData));
        Assert.True(await onServerAsync());
        Assert.Equal(ProjectId, (await _store.GetAsync(UserId)).ActiveProjectId);
    }

    [Fact]
    public async Task Should_Keep_The_Project_On_A_Cancel_Tap()
    {
        await OpenProjectAsync();
        await Send("/delete");

        await Tap("del:cancel");

        Assert.Equal(Replies.RemovalCancelled(), _bot.Requests.OfType<EditMessageTextRequest>().Last().Text);
        Assert.True(await onServerAsync());
        Assert.Equal(ProjectId, (await _store.GetAsync(UserId)).ActiveProjectId);
    }

    [Theory]
    [InlineData("del:confirm", true)]
    [InlineData("/delete confirm", false)]
    [InlineData("/delete CONFIRM", false)]
    public async Task Should_Remove_The_Servers_Copy_And_Keep_The_Working_Image_Once_Confirmed(string input, bool tapped)
    {
        await OpenProjectAsync();
        string image = (await _store.GetAsync(UserId)).OriginalImagePath!;

        await (tapped ? Tap(input) : Send(input));

        Assert.False(await onServerAsync());
        UserSession after = await _store.GetAsync(UserId);
        Assert.Null(after.ActiveProjectId);
        Assert.Null(after.ActiveServerUrl);
        Assert.Equal(image, after.OriginalImagePath);
        Assert.Contains(Replies.ProjectRemoved("Poster"), Messages.Last().Text);
        // A second confirm has no project left to remove.
        await (tapped ? Tap(input) : Send(input));
        Assert.Equal(Replies.DeleteNeedsProject(), Messages.Last().Text);
    }
}
