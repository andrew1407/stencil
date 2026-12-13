using Stencil.TelegramBot.Infrastructure.Sessions;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Commands;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Llm.Prompt;

/// <summary>The shared rig for the <c>/prompt</c> suites: the real <see cref="CommandHandlers"/> + <see cref="PromptService"/> + <see cref="EditingService"/> with the LLM, CLI and Telegram mocked, plus a tap that rides the same callback path the buttons do.</summary>
public abstract class PromptHandlerTestBase : IDisposable
{
    protected const long UserId = 55;
    protected const long ChatId = 66;

    protected readonly MockStencilCli _cli = new();
    protected readonly MockBotClient _bot = new();
    protected readonly MockLlmClient _llm = new();
    protected readonly InMemorySessionStore _store = new();
    protected readonly CommandHandlers _handlers;
    protected readonly CallbackAction _callbacks;
    private readonly HandlerRig _rig;

    protected PromptHandlerTestBase()
    {
        _rig = new HandlerRig("bot-promptcmd", UserId, ChatId, store: _store, cli: _cli, bot: _bot, llm: _llm);
        _handlers = _rig.Handlers;
        _callbacks = _rig.Callbacks;
    }

    public void Dispose()
    {
        _rig.Dispose();
        GC.SuppressFinalize(this);
    }

    protected Task Dispatch(string text) => _rig.Dispatch(text);

    protected Task Tap(string data) => _rig.Tap(data);
}
