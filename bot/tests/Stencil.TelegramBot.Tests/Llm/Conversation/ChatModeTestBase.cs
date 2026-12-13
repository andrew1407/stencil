using Stencil.TelegramBot.Bot.Telegram;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Infrastructure.Sessions;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Llm.Conversation;

/// <summary>The shared rig for the chat-mode suites: the real <see cref="UpdateRouter"/> + <see cref="CommandHandlers"/> + <see cref="PromptService"/> over mocked LLM, CLI and Telegram.</summary>
public abstract class ChatModeTestBase : IDisposable
{
    protected const long UserId = 91;
    protected const long ChatId = 92;

    protected readonly MockStencilCli _cli = new();
    protected readonly MockBotClient _bot = new();
    protected readonly MockLlmClient _llm = new();
    protected readonly InMemorySessionStore _store = new();
    private readonly HandlerRig _rig;

    protected ChatModeTestBase() =>
        _rig = new HandlerRig("bot-chatmode", UserId, ChatId, new BotOptions { AllowedUsers = AnyUser.Instance },
            _store, _cli, _bot, _llm);

    public void Dispose()
    {
        _rig.Dispose();
        GC.SuppressFinalize(this);
    }

    /// <summary>Route a plain Telegram text message (command or not) exactly as the poller would.</summary>
    protected Task Send(string text) => _rig.Send(text);

    /// <summary>Tap an inline button (the 💬 Chat / 🚪 Chat off tokens).</summary>
    protected Task Tap(string data) => _rig.Tap(data);

    protected IEnumerable<SendMessageRequest> Messages => _rig.Messages;
}
