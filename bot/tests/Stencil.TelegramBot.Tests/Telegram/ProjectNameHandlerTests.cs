using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Tests.Telegram;

/// <summary>The <c>/project-name</c> handler's local branch: with no active server project it just relabels the working image (the name <c>/create</c> will save under), and a <see cref="ThrowingServerService"/> fails the test loudly on any server call.</summary>
public sealed class ProjectNameHandlerTests : IDisposable
{
    private const long _userId = 77;
    private const long _chatId = 88;

    private readonly HandlerRig _rig = new("bot-name", _userId, _chatId);

    public void Dispose() => _rig.Dispose();

    [Fact]
    public async Task Should_Relabel_The_Local_Working_Image_Without_Touching_The_Server()
    {
        await _rig.Dispatch("/blank");
        await _rig.Dispatch("/project-name Poster draft");

        UserSession session = await _rig.Store.GetAsync(_userId);
        Assert.Equal("Poster draft", session.ImageLabel);
        SendMessageRequest confirm = _rig.Bot.Requests.OfType<SendMessageRequest>().Last();
        Assert.Contains("Working image renamed to: Poster draft", confirm.Text);
    }

    [Fact]
    public async Task Should_Ask_For_A_Working_Image_When_There_Is_None()
    {
        await _rig.Dispatch("/project-name Whatever");

        SendMessageRequest reply = Assert.Single(_rig.Bot.Requests.OfType<SendMessageRequest>());
        Assert.Contains("No working image", reply.Text);
        UserSession session = await _rig.Store.GetAsync(_userId);
        Assert.False(session.HasImage);
    }

    [Fact]
    public async Task Should_Send_Usage_And_Keep_The_Label_On_A_Blank_Argument()
    {
        await _rig.Dispatch("/blank");
        UserSession before = await _rig.Store.GetAsync(_userId);

        await _rig.Dispatch("/project-name    ");

        SendMessageRequest usage = _rig.Bot.Requests.OfType<SendMessageRequest>().Last();
        Assert.Contains("Usage: /project-name", usage.Text);
        UserSession after = await _rig.Store.GetAsync(_userId);
        Assert.Equal(before.ImageLabel, after.ImageLabel); // unchanged ("blank")
    }

    [Fact]
    public async Task Should_Hold_The_Description_Locally_And_Show_It_In_Status_Before_Saving()
    {
        await _rig.Dispatch("/blank");
        await _rig.Dispatch("/project-description A red study");

        UserSession session = await _rig.Store.GetAsync(_userId);
        Assert.Equal("A red study", session.ActiveProjectDescription);
        Assert.Contains("description: A red study", Replies.StatusText(session));
    }

    [Fact]
    public async Task Should_Clear_The_Local_Description_On_An_Empty_Description()
    {
        await _rig.Dispatch("/blank");
        await _rig.Dispatch("/project-description Something");
        await _rig.Dispatch("/project-description");

        UserSession session = await _rig.Store.GetAsync(_userId);
        Assert.Equal("", session.ActiveProjectDescription);
        Assert.DoesNotContain("description:", Replies.StatusText(session));
    }
}
