using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Tests.Llm.Conversation;

namespace Stencil.TelegramBot.Tests.Servers;

/// <summary>A tapped <c>/projects</c> row: its token names the server as well as the project, so the tap opens that server's project — never another connection's that merely answers to the same id or name — and a row whose server has since been disconnected opens nothing.</summary>
public sealed class ProjectRowTapTests : ChatPersistenceTestBase
{
    private const string Other = "http://other:8090";

    private async Task<string> rowTokenAsync(string name)
    {
        // The first server's project is NAMED like the second server's id.
        ServerClient.Seed(new ProjectRecord { Id = "p_a", Name = "p_b", HasImage = true, ImageW = 10, ImageH = 10, Version = 1 });
        _factory.ClientFor(Other).Seed(new ProjectRecord { Id = "p_b", Name = "Theirs", HasImage = true, ImageW = 20, ImageH = 20, Version = 1 });
        await _store.SaveAsync((await _store.GetAsync(UserId)) with
        {
            Connections = [new ServerConnectionInfo { Url = Server, Token = "a" }, new ServerConnectionInfo { Url = Other, Token = "b" }],
        });
        await Send("/projects");
        return Messages.Last().ReplyMarkup!.InlineKeyboard.SelectMany(static row => row)
            .Single(button => button.Text.StartsWith(name, StringComparison.Ordinal)).CallbackData!;
    }

    [Fact]
    public async Task Should_Open_The_Project_On_The_Server_Its_Row_Names()
    {
        await Tap(await rowTokenAsync("Theirs"));

        UserSession session = await _store.GetAsync(UserId);
        Assert.Equal(Other, session.ActiveServerUrl);
        Assert.Equal("p_b", session.ActiveProjectId);
        Assert.Equal("Theirs", session.ActiveProjectName);
    }

    [Fact]
    public async Task Should_Open_Nothing_Once_The_Rows_Server_Is_Disconnected()
    {
        string token = await rowTokenAsync("Theirs");
        await Send($"/disconnect {Other}");

        await Assert.ThrowsAsync<InvalidOperationException>(() => Tap(token));

        Assert.Null((await _store.GetAsync(UserId)).ActiveProjectId);
    }
}
