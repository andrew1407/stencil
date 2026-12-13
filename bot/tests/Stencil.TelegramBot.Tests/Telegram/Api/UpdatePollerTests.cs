using System.Text;
using System.Text.Json;
using Stencil.TelegramBot.Bot;
using Stencil.TelegramBot.Bot.Telegram;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Tests.Telegram.Access;

namespace Stencil.TelegramBot.Tests.Telegram.Api;

/// <summary>The long poll: updates handed over in order with the offset advanced past each, a failed poll backed off, a throwing handler reported, shutdown confirming the last page; and the wire shape of an update.</summary>
public sealed class UpdatePollerTests
{
    private static Update update(int id, string text) =>
        new() { Id = id, Message = new Message { MessageId = id, Chat = new Chat { Id = 1 }, From = new User { Id = 1 }, Text = text } };

    [Fact]
    public async Task Should_Hand_Over_Updates_In_Order_And_Confirm_Them_On_Shutdown()
    {
        using CancellationTokenSource stop = new();
        PagedBot bot = new(stop, [update(10, "a"), update(11, "b")], [update(12, "c")]);
        List<string?> handled = [];

        await new UpdatePoller(bot).RunAsync(u => { handled.Add(u.Message!.Text); return Task.CompletedTask; }, (_, _) => { }, stop.Token);

        Assert.Equal(["a", "b", "c"], handled);
        Assert.Equal([null, 12, 13, 13], bot.Polls.Select(p => p.Offset));
        Assert.All(bot.Polls.Take(3), p => Assert.Equal(UpdatePoller.AllowedUpdates, p.AllowedUpdates));
        Assert.Equal(UpdatePoller.POLL_SECONDS, bot.Polls[0].Timeout);
        Assert.Equal(0, bot.Polls[^1].Timeout); // the shutdown confirmation does not wait
    }

    [Fact]
    public async Task Should_Report_A_Throwing_Handler_And_Go_On()
    {
        using CancellationTokenSource stop = new();
        PagedBot bot = new(stop, [update(1, "boom"), update(2, "fine")]);
        List<string?> handled = [];
        List<PollErrorSource> errors = [];

        await new UpdatePoller(bot).RunAsync(u =>
        {
            handled.Add(u.Message!.Text);
            return u.Message.Text == "boom" ? throw new InvalidOperationException("x") : Task.CompletedTask;
        }, (_, source) => errors.Add(source), stop.Token);

        Assert.Equal(["boom", "fine"], handled);
        Assert.Equal([PollErrorSource.HANDLE_UPDATE_ERROR], errors);
    }

    [Fact]
    public async Task Should_Back_Off_A_Failing_Poll_Doubling_To_The_Cap()
    {
        using CancellationTokenSource stop = new();
        FailingBot bot = new();
        List<TimeSpan> waits = [];
        List<PollErrorSource> errors = [];

        await new UpdatePoller(bot, (wait, _) =>
        {
            waits.Add(wait);
            if (waits.Count == 7)
            {
                stop.Cancel();
            }
            return Task.CompletedTask;
        }).RunAsync(_ => Task.CompletedTask, (_, source) => errors.Add(source), stop.Token);

        Assert.Equal([1, 2, 4, 8, 16, 30, 30], waits.Select(w => (int)w.TotalSeconds));
        Assert.All(errors, e => Assert.Equal(PollErrorSource.POLLING_ERROR, e));
    }

    [Fact]
    public async Task Should_Abandon_A_Poll_That_Outlives_Its_Deadline_And_Poll_Again()
    {
        using CancellationTokenSource stop = new();
        HangingThenPagedBot bot = new(stop, update(5, "after the hang"));
        List<string?> handled = [];
        List<Exception> errors = [];

        await new UpdatePoller(bot, pollDeadline: TimeSpan.FromMilliseconds(200))
            .RunAsync(u => { handled.Add(u.Message!.Text); return Task.CompletedTask; }, (ex, _) => errors.Add(ex), stop.Token)
            .WaitAsync(TimeSpan.FromSeconds(10));

        Assert.Equal(["after the hang"], handled);
        Assert.IsType<TimeoutException>(Assert.Single(errors));
    }

    [Fact]
    public async Task Should_Route_A_Message_And_Never_Ask_For_An_Edited_One()
    {
        MockBotClient bot = new();
        MockStencilCli cli = new();
        using HandlerRig rig = AccessAdmissionTests.AdmittingOnly([1], "bot-received", bot, cli: cli);
        UpdateRouter router = rig.Router;
        UpdatePump pump = new(new MockLogger<UpdatePollerTests>(), new BotOptions());
        UpdateIntake intake = new(pump, router, CancellationToken.None);

        Assert.DoesNotContain("edited_message", UpdatePoller.AllowedUpdates);
        await intake.OnReceivedAsync(new Update { Id = 2, Message = AccessAdmissionTests.TextFrom(1, "/blank a4 pink") });
        await pump.DisposeAsync();
        Assert.True(cli.EditCalls > 0);
    }

    /// <summary>One update the types cannot bind must not hold the page back for good: it keeps its id, so the offset passes it, and its neighbours are read. Without an id nothing can be confirmed, so the page is unreadable.</summary>
    [Fact]
    public void Should_Read_A_Page_Past_An_Update_That_Does_Not_Bind()
    {
        const string page = """
            {"ok":true,"result":[{"update_id":7,"message":{"message_id":1,"chat":{"id":5},"text":"a"}},
             {"update_id":8,"message":{"message_id":"oops","chat":{"id":5}}},
             {"update_id":9,"message":{"message_id":2,"chat":{"id":5},"text":"b"}}]}
            """;

        Update[] updates = ApiJson.ReadReply<Update[]>(Encoding.UTF8.GetBytes(page), 200);

        Assert.Equal([7, 8, 9], updates.Select(u => u.Id));
        Assert.Equal(["a", null, "b"], updates.Select(u => u.Message?.Text));
        Assert.Null(updates[1].CallbackQuery);
        Assert.Throws<ApiRequestException>(() => ApiJson.ReadReply<Update[]>(
            Encoding.UTF8.GetBytes("""{"ok":true,"result":[{"message":{"message_id":"oops"}}]}"""), 200));
        Assert.Throws<ApiRequestException>(() => ApiJson.ReadReply<Update[]>(Encoding.UTF8.GetBytes("""{"ok":true,"result":[null]}"""), 200));
        Assert.Throws<ApiRequestException>(() => ApiJson.ReadReply<Update[]>(Encoding.UTF8.GetBytes("""{"ok":true,"result":{}}"""), 200));
    }

    [Fact]
    public void Should_Read_An_Update_As_Telegram_Sends_It()
    {
        const string json = """
            {"update_id":900,"message":{"message_id":55,"from":{"id":7,"is_bot":false,"first_name":"A","language_code":"en"},
             "chat":{"id":7,"type":"private","first_name":"A"},"date":1700000000,"media_group_id":"g1","caption":"/bw",
             "photo":[{"file_id":"s","file_unique_id":"us","file_size":900,"width":90,"height":60},
                      {"file_id":"b","file_unique_id":"ub","file_size":90000,"width":1280,"height":853}],
             "reply_to_message":{"message_id":54,"chat":{"id":7,"type":"private"},"date":1,"text":"earlier"},
             "document":{"file_id":"d","file_unique_id":"ud","file_name":"x.stc","mime_type":"text/plain","file_size":12},
             "video":{"file_id":"v","file_unique_id":"uv","width":640,"height":360,"duration":3,"file_name":"clip.mp4","mime_type":"video/mp4"}},
             "callback_query":{"id":"cq","from":{"id":7,"is_bot":false,"first_name":"A"},"chat_instance":"ci","data":"bw",
             "message":{"message_id":3,"chat":{"id":7,"type":"private"},"date":0}}}
            """;

        Update u = JsonSerializer.Deserialize<Update>(json, ApiJson.Options)!;

        Assert.Equal(900, u.Id);
        Message m = u.Message!;
        Assert.Equal((55, 7L, 7L), (m.MessageId, m.From!.Id, m.Chat.Id));
        Assert.Equal(("g1", "/bw"), (m.MediaGroupId, m.Caption));
        Assert.Equal("b", m.Photo![^1].FileId);
        Assert.Equal("earlier", m.ReplyToMessage!.Text);
        Assert.Equal(("d", "x.stc", "text/plain"), (m.Document!.FileId, m.Document.FileName, m.Document.MimeType));
        Assert.Equal(("v", "clip.mp4"), (m.Video!.FileId, m.Video.FileName));
        Assert.Equal(("cq", 7L, "bw", 3), (u.CallbackQuery!.Id, u.CallbackQuery.From.Id, u.CallbackQuery.Data, u.CallbackQuery.Message!.MessageId));
    }

    /// <summary>Serves the given pages, then cancels the poll that comes after them.</summary>
    private sealed class PagedBot(CancellationTokenSource stop, params Update[][] pages) : MockBotClient
    {
        private int _page;

        public List<GetUpdatesRequest> Polls { get; } = [];

        public override Task<TResponse> SendRequest<TResponse>(RequestBase<TResponse> request, CancellationToken cancellationToken = default)
        {
            if (request is not GetUpdatesRequest poll)
            {
                return base.SendRequest(request, cancellationToken);
            }
            Polls.Add(poll);
            if (poll.Timeout == 0 || _page < pages.Length)
            {
                return Task.FromResult((TResponse)(object)(poll.Timeout == 0 ? [] : pages[_page++]));
            }
            stop.Cancel();
            return Task.FromCanceled<TResponse>(cancellationToken);
        }
    }

    /// <summary>The first poll never answers until its token cancels; the second serves one update; the third stops the run.</summary>
    private sealed class HangingThenPagedBot(CancellationTokenSource stop, Update next) : MockBotClient
    {
        private int _polls;

        public override async Task<TResponse> SendRequest<TResponse>(RequestBase<TResponse> request, CancellationToken cancellationToken = default)
        {
            if (request is not GetUpdatesRequest { Timeout: > 0 })
            {
                return await base.SendRequest(request, cancellationToken);
            }
            switch (++_polls)
            {
                case 1:
                    await Task.Delay(Timeout.Infinite, cancellationToken);
                    break;
                case 2:
                    return (TResponse)(object)new[] { next };
            }
            stop.Cancel();
            throw new OperationCanceledException(stop.Token);
        }
    }

    private sealed class FailingBot : MockBotClient
    {
        public override Task<TResponse> SendRequest<TResponse>(RequestBase<TResponse> request, CancellationToken cancellationToken = default) =>
            throw new HttpRequestException("network down");
    }
}
