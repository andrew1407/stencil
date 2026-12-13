using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Commands;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Servers;

/// <summary>The <c>/connections</c> handler — bare listing, <c>admin</c>/<c>session</c> credential filters, usage reply — over the real <see cref="CommandHandlers"/> and a <see cref="RecordingServerService"/>.</summary>
public sealed class ConnectionsHandlerTests : IDisposable
{
    private const long _userId = 91;
    private const long _chatId = 92;

    private readonly RecordingServerService _servers = new();
    private readonly HandlerRig _rig;

    public ConnectionsHandlerTests()
    {
        _rig = new HandlerRig("bot-conn", _userId, _chatId, servers: _ => _servers);
        _servers.Connections =
        [
            new ServerConnectionInfo
            {
                Url = "http://a:8090",
                Token = "sess-a",
                Credential = "adm-secret",
                CredentialKind = CredentialKind.ADMIN,
            },
            new ServerConnectionInfo { Url = "http://b:8090", Token = "sess-b", CredentialKind = CredentialKind.NONE },
            new ServerConnectionInfo
            {
                Url = "http://c:8090",
                Token = "sess-c",
                Credential = "sess-c",
                CredentialKind = CredentialKind.SESSION,
            },
        ];
    }

    public void Dispose() => _rig.Dispose();

    [Fact]
    public async Task Should_List_Them_All_And_Mark_The_Admin_One_Without_Its_Token_On_A_Bare_Command()
    {
        await _rig.Dispatch("/connections");

        string text = _rig.LastText;
        Assert.Contains("Connections (3):", text);
        Assert.Contains("http://a:8090 [admin]", text);
        Assert.Contains("http://b:8090", text);
        Assert.Contains("http://c:8090", text);
        Assert.DoesNotContain("adm-secret", text); // never print a credential
        Assert.DoesNotContain("sess-", text);
    }

    [Fact]
    public async Task Should_Keep_Only_The_Admin_Credential_Connections_For_The_Admin_Filter()
    {
        await _rig.Dispatch("/connections admin");

        string text = _rig.LastText;
        Assert.Contains("Admin-token connections (1):", text);
        Assert.Contains("http://a:8090 [admin]", text);
        Assert.DoesNotContain("http://b:8090", text);
        Assert.DoesNotContain("http://c:8090", text);
    }

    [Fact]
    public async Task Should_Keep_Everything_That_Is_Not_An_Admin_Credential_For_The_Session_Filter()
    {
        await _rig.Dispatch("/connections SESSION"); // case-insensitive, like the other arguments

        string text = _rig.LastText;
        Assert.Contains("Session-token connections (2):", text);
        Assert.Contains("http://b:8090", text);
        Assert.Contains("http://c:8090", text);
        Assert.DoesNotContain("http://a:8090", text);
    }

    [Fact]
    public async Task Should_Say_So_Instead_Of_The_Connect_Hint_When_Filtering_Out_Everything()
    {
        _servers.Connections = [new ServerConnectionInfo { Url = "http://b:8090", CredentialKind = CredentialKind.NONE }];

        await _rig.Dispatch("/connections admin");

        Assert.Contains("No admin-token connections.", _rig.LastText);
    }

    [Fact]
    public async Task Should_Reply_With_Usage_And_List_Nothing_For_An_Unknown_Argument()
    {
        await _rig.Dispatch("/connections everything");

        string text = _rig.LastText;
        Assert.Contains("/connections admin", text);
        Assert.Contains("/connections session", text);
        Assert.DoesNotContain("http://a:8090", text);
    }
}
