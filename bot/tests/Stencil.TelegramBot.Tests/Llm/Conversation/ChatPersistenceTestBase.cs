using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Infrastructure.Sessions;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Llm.Conversation;

/// <summary>The shared rig for the §12 chat-persistence suites: the real router, handlers, prompt and server services over in-memory mocks, plus a seeded-and-opened server project.</summary>
public abstract class ChatPersistenceTestBase : IDisposable
{
    protected const long UserId = 95;
    protected const long ChatId = 96;
    protected const string Server = "http://srv:8090";
    protected const string ProjectId = "p_1";

    protected readonly MockStencilCli _cli = new();
    protected readonly MockBotClient _bot = new();
    protected readonly MockLlmClient _llm = new();
    protected readonly InMemorySessionStore _store = new();
    protected readonly MockServerClientFactory _factory = new();
    private readonly HandlerRig _rig;

    protected ChatPersistenceTestBase() =>
        _rig = new HandlerRig("bot-chatsave", UserId, ChatId, new BotOptions { AllowedUsers = AnyUser.Instance },
            _store, _cli, _bot, _llm, servers: rig => new ServerService(_factory, rig.Store, rig.Editing, rig.Cli));

    public void Dispose()
    {
        _rig.Dispose();
        GC.SuppressFinalize(this);
    }

    protected MockStencilServerClient ServerClient => _factory.ClientFor(Server);

    protected Task Send(string text) => _rig.Send(text);

    protected Task Tap(string data) => _rig.Tap(data);

    protected IEnumerable<SendMessageRequest> Messages => _rig.Messages;

    /// <summary>Seed a server project and open it, bypassing DNS-touching /connect validation.</summary>
    protected async Task OpenProjectAsync()
    {
        ServerClient.Seed(new ProjectRecord
        {
            Id = ProjectId,
            Name = "Poster",
            HasImage = true,
            ImageW = 320,
            ImageH = 240,
            Version = 3,
        });
        UserSession session = await _store.GetAsync(UserId);
        await _store.SaveAsync(session with
        {
            Connections = [new ServerConnectionInfo { Url = Server, Token = "tok", VerifyTls = true }],
        });
        await Send("/fetch Poster");
    }

    protected IEnumerable<(string Id, string Kind, byte[] Data, string Ext, int W, int H)> ChatPuts =>
        ServerClient.Puts.Where(p => p.Kind == ProjectFileKind.CHAT);
}
