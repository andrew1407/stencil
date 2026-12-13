using Microsoft.Extensions.Logging;
using Stencil.TelegramBot.Bot;
using Stencil.TelegramBot.Bot.Telegram;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Infrastructure.Sessions;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Configuration;

/// <summary>The fail-closed <c>STENCIL_BOT_ALLOWED_USERS</c> allowlist through the real <see cref="UpdateIntake"/> and <see cref="UpdateRouter"/>: an unlisted user gets <c>/start</c> and <c>/help</c> and nothing else, and an empty list turns the bot off for everyone.</summary>
public sealed class AllowlistTests : IDisposable
{
    private const long _allowed = 55;
    private const long _stranger = 999;
    private const long _chatId = 66;

    private readonly MockStencilCli _cli = new();
    private readonly MockBotClient _bot = new();
    private readonly MockLlmClient _llm = new();
    private readonly MockLogger<UpdateRouter> _log = new();
    private readonly InMemorySessionStore _store = new();
    private HandlerRig? _rig;

    public void Dispose() => _rig?.Dispose();

    // One per test: each names its own allowlist.
    private UpdateRouter routerFor(params long[] allowed)
    {
        _rig = new HandlerRig("bot-allowlist", options: new BotOptions { AllowedUsers = new HashSet<long>(allowed) },
            store: _store, cli: _cli, bot: _bot, llm: _llm);
        return _rig.NewRouter(logger: _log);
    }

    // Through the real intake and pump, so the admission under test is production's own.
    private static async Task deliverAsync(UpdateRouter router, Update update)
    {
        await using UpdatePump pump = new(new MockLogger<AllowlistTests>(), new BotOptions());
        await new UpdateIntake(pump, router, CancellationToken.None).OnReceivedAsync(update);
    }

    private static Task deliverAsync(UpdateRouter router, Message message) =>
        deliverAsync(router, new Update { Message = message });

    private static Message textFrom(long userId, string text) =>
        new() { Chat = new Chat { Id = _chatId }, From = new User { Id = userId }, Text = text };

    private static Message photoFrom(long userId) =>
        new()
        {
            MessageId = 1,
            Chat = new Chat { Id = _chatId },
            From = new User { Id = userId },
            Photo = [new PhotoSize { FileId = "f1" }],
        };

    private static string lastText(MockBotClient bot) =>
        bot.Requests.OfType<SendMessageRequest>().Last().Text;

    // Nothing operator-shaped reaches the chat: no env var, no configuration recipe, no id.
    private void assertRefused(long userId)
    {
        string text = lastText(_bot);
        Assert.Equal("🔴 This bot isn't enabled for your account.", text);
        Assert.DoesNotContain("STENCIL_", text);
        Assert.DoesNotContain(userId.ToString(), text);
        Assert.DoesNotContain("operator", text, StringComparison.OrdinalIgnoreCase);
    }

    [Theory]
    [InlineData("/url https://93.184.216.34/cat.png")]
    [InlineData("/sourcesite https://93.184.216.34/gallery")]
    [InlineData("/connect http://93.184.216.34:8090")]
    [InlineData("/blank a4 pink")]
    [InlineData("/crop x1=10% x2=90%")]
    [InlineData("/prompt make it sepia")]
    public async Task Should_Refuse_Every_Command_For_An_Unlisted_User(string command)
    {
        UpdateRouter router = routerFor(_allowed);

        await deliverAsync(router, textFrom(_stranger, command));

        assertRefused(_stranger);
        Assert.Equal(0, _cli.EditCalls);
        Assert.Equal(0, _cli.ScrapeCalls);
        Assert.Empty(_llm.Requests);
        Assert.False((await _store.GetAsync(_stranger, CancellationToken.None)).HasImage);
    }

    // A photo is the one intake that costs disk before any command runs, so it is gated too.
    [Fact]
    public async Task Should_Refuse_A_Photo_Upload_From_An_Unlisted_User()
    {
        UpdateRouter router = routerFor(_allowed);

        await deliverAsync(router, photoFrom(_stranger));

        assertRefused(_stranger);
        Assert.Empty(_bot.Requests.OfType<GetFileRequest>());
        Assert.False((await _store.GetAsync(_stranger, CancellationToken.None)).HasImage);
    }

    // A media group buffers before routing, so the gate has to run ahead of the collector.
    [Fact]
    public async Task Should_Refuse_An_Album_Upload_From_An_Unlisted_User()
    {
        UpdateRouter router = routerFor(_allowed);
        Message member = photoFrom(_stranger);
        member.MediaGroupId = "album-1";

        await deliverAsync(router, member);

        assertRefused(_stranger);
        Assert.Empty(_bot.Requests.OfType<GetFileRequest>());
    }

    [Fact]
    public async Task Should_Do_Nothing_On_A_Button_Tap_From_An_Unlisted_User()
    {
        UpdateRouter router = routerFor(_allowed);
        Update update = new()
        {
            CallbackQuery = new CallbackQuery
            {
                Id = "q1",
                From = new User { Id = _stranger },
                Data = "bw",
                Message = new Message { MessageId = 2, Chat = new Chat { Id = _chatId } },
            },
        };

        await deliverAsync(router, update);

        assertRefused(_stranger);
        Assert.Equal(0, _cli.EditCalls);
    }

    [Fact]
    public async Task Should_Refuse_Everyone_When_The_List_Is_Empty()
    {
        // A HashSet with no entries — NOT the tests' allow-everyone default.
        UpdateRouter router = routerFor();

        await deliverAsync(router, textFrom(_allowed, "/crop x1=10%"));

        Assert.Equal("🔴 This bot isn't accepting requests.", lastText(_bot));
        Assert.Equal(0, _cli.EditCalls);
    }

    [Theory]
    [InlineData("/start")]
    [InlineData("/help")]
    public async Task Should_Still_Answer_An_Unlisted_User_For_Start_And_Help(string command)
    {
        UpdateRouter router = routerFor(_allowed);

        await deliverAsync(router, textFrom(_stranger, command));

        Assert.DoesNotContain("isn't enabled", lastText(_bot));
        Assert.Empty(_log.Entries);
    }

    // /start with a payload is a deep link: it connects out and fetches a project, so it is gated.
    [Fact]
    public async Task Should_Gate_A_Deep_Linked_Start()
    {
        UpdateRouter router = routerFor(_allowed);

        await deliverAsync(router, textFrom(_stranger, "/start c19hdHRw"));

        assertRefused(_stranger);
    }

    [Fact]
    public async Task Should_Leave_A_Listed_User_Unaffected()
    {
        UpdateRouter router = routerFor(_allowed, _stranger);

        await deliverAsync(router, textFrom(_allowed, "/blank a4 pink"));

        Assert.True(_cli.EditCalls > 0);
        Assert.False(File.Exists(_cli.LastRequest!.Output)); // the sent render is deleted, not left to the janitor
        Assert.Empty(_log.Entries);
        Assert.DoesNotContain(_bot.Requests.OfType<SendMessageRequest>(), m => m.Text.Contains("isn't enabled"));
    }

    // The operator still learns how to open the gate — from the log, not the chat, once per id.
    [Fact]
    public async Task Should_Log_The_Operator_Hint_Once_Per_User()
    {
        UpdateRouter router = routerFor(_allowed);

        for (int i = 0; i < 3; i++)
        {
            await deliverAsync(router, textFrom(_stranger, "/crop x1=10%"));
        }
        await deliverAsync(router, textFrom(12345, "/crop x1=10%"));

        Assert.Equal(2, _log.Entries.Count);
        Assert.All(_log.Entries, e => Assert.Equal(LogLevel.Warning, e.Level));
        Assert.Contains(_log.Messages, m => m.Contains("STENCIL_BOT_ALLOWED_USERS") && m.Contains(_stranger.ToString()));
        Assert.Contains(_log.Messages, m => m.Contains("12345"));
    }
}
