using Microsoft.Extensions.Logging;
using Microsoft.Extensions.Logging.Abstractions;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Application.Llm;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Bot.Telegram;
using Stencil.TelegramBot.Bot.Telegram.Access;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands;
using Stencil.TelegramBot.Bot.Telegram.Intake;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Bot.Telegram.Sync;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Domain.Llm.Wire;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Infrastructure.Links;
using Stencil.TelegramBot.Infrastructure.Sessions;
using Stencil.TelegramBot.Infrastructure.Workspace;
using Stencil.TelegramBot.Tests.Doubles;

namespace Stencil.TelegramBot.Tests.Telegram;

/// <summary>The one handler rig every handler suite builds on: the real command handlers, button taps and
/// update router over the mocks and an in-memory store, one user in one chat, and a scratch data directory
/// removed on dispose. A suite passes only what it varies; adding a dependency touches this class alone.</summary>
internal sealed class HandlerRig : IDisposable
{
    private readonly bool _ownsDataDir;
    private UpdateRouter? _router;

    /// <param name="scratch">The scratch directory's tag; unused when <paramref name="options"/> names a data directory, which then stays the caller's.</param>
    /// <param name="servers">Builds the server service over the rig's store and editing service; without it every server call throws.</param>
    public HandlerRig(
        string scratch,
        long userId = 55,
        long chatId = 66,
        BotOptions? options = null,
        InMemorySessionStore? store = null,
        MockStencilCli? cli = null,
        MockBotClient? bot = null,
        MockLlmClient? llm = null,
        Func<HandlerRig, IServerService>? servers = null,
        PromptCancellations? cancellations = null,
        IReadOnlyList<LlmProfile>? profiles = null)
    {
        UserId = userId;
        ChatId = chatId;
        options ??= new BotOptions();
        _ownsDataDir = string.IsNullOrEmpty(options.DataDir);
        Options = _ownsDataDir ? options with { DataDir = TempDirs.New(scratch) } : options;
        Store = store ?? new InMemorySessionStore();
        Cli = cli ?? new MockStencilCli();
        Bot = bot ?? new MockBotClient();
        Llm = llm ?? new MockLlmClient();
        Cancellations = cancellations ?? new PromptCancellations();
        UserWorkspace workspace = new(Options);
        Editing = new EditingService(Cli, workspace, Store);
        PromptService prompts = new(Llm, Cli, Editing, Store, new LlmOptions(), new MockServerClientFactory(), profiles: profiles);
        Handlers = new CommandHandlers(
            Editing,
            servers?.Invoke(this) ?? new ThrowingServerService(),
            Store,
            Bot,
            Options,
            new SyncRegistry(),
            new LayoutFetcher(Options, isBlockedAddress: RemoteImageUrl.IsBlockedAddress),
            prompts,
            new ScriptService(Cli, workspace, Store, Editing, prompts),
            new LlmAttachmentLoader(new MockImageDownscaler()),
            Cancellations,
            NullLogger<CommandHandlers>.Instance);
        Callbacks = new CallbackAction(Handlers, Bot, Store, Cancellations);
    }

    public long UserId { get; }
    public long ChatId { get; }
    public BotOptions Options { get; }
    public string DataDir => Options.DataDir;
    public InMemorySessionStore Store { get; }
    public MockStencilCli Cli { get; }
    public MockBotClient Bot { get; }
    public MockLlmClient Llm { get; }
    public PromptCancellations Cancellations { get; }
    public EditingService Editing { get; }
    public CommandHandlers Handlers { get; }
    public CallbackAction Callbacks { get; }

    /// <summary>The router over the rig's handlers and options, built on first use.</summary>
    public UpdateRouter Router => _router ??= NewRouter();

    /// <summary>Another router over the same handlers, for a suite that varies the gate, logger, album buffer, clock or sync registry.</summary>
    public UpdateRouter NewRouter(
        UserGate? gate = null,
        ILogger<UpdateRouter>? logger = null,
        AlbumCollector? albums = null,
        TimeProvider? clock = null,
        SyncRegistry? sync = null) =>
        new(Handlers, Callbacks, Editing, Store, Bot, gate ?? new UserGate(), Options,
            logger ?? NullLogger<UpdateRouter>.Instance, albums, clock, sync);

    public IEnumerable<SendMessageRequest> Messages => Bot.Requests.OfType<SendMessageRequest>();

    public string LastText => Messages.Last().Text;

    /// <summary>A command straight to the handlers, past the router's gates.</summary>
    public Task Dispatch(string text) =>
        Handlers.DispatchAsync(UserId, ChatId, CommandParser.Parse(text), CancellationToken.None);

    /// <summary>A button tap straight to <see cref="CallbackAction"/>.</summary>
    public Task Tap(string data) => Callbacks.HandleAsync(Tap(UserId, ChatId, data), CancellationToken.None);

    /// <summary>A plain text message (a command or not) through the router, as the poller delivers it.</summary>
    public Task Send(string text) =>
        Router.HandleMessageAsync(
            new Message { Chat = new Chat { Id = ChatId }, From = new User { Id = UserId }, Text = text },
            CancellationToken.None);

    /// <summary>A button tap through the router, gate and all, as the poller delivers it.</summary>
    public Task TapThroughRouter(string data) =>
        Router.HandleUpdateAsync(new Update { CallbackQuery = Tap(UserId, ChatId, data) }, CancellationToken.None);

    /// <summary>A button tap from <paramref name="userId"/> in <paramref name="chatId"/> carrying <paramref name="data"/>.</summary>
    public static CallbackQuery Tap(long userId, long chatId, string data) =>
        new()
        {
            Id = "cb",
            From = new User { Id = userId },
            Message = new Message { Chat = new Chat { Id = chatId } },
            Data = data,
        };

    public void Dispose()
    {
        if (_ownsDataDir)
        {
            TempDirs.Delete(DataDir);
        }
    }
}
