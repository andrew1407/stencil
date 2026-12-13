using System.Net;
using System.Text.Json;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Tests.Doubles;

namespace Stencil.TelegramBot.Tests.Telegram.Api;

/// <summary>The JSON methods on the wire: the method URL, the snake_case body, the reply envelope and its errors.</summary>
public sealed class BotApiWireTests : IDisposable
{
    private readonly BotApiRig _rig = new();

    public void Dispose() => _rig.Dispose();

    private static string normalized(string json) => JsonSerializer.Serialize(JsonDocument.Parse(json).RootElement);

    [Fact]
    public async Task Should_Post_A_Message_As_Snake_Case_Json_To_Its_Method()
    {
        _rig.ReplyOk("""{"message_id":7,"chat":{"id":42,"type":"private"},"date":1,"text":"hi"}""");
        InlineKeyboardMarkup markup = new([[InlineKeyboardButton.WithCallbackData("A", "a")]]);

        Message sent = await _rig.Client.SendMessage(42, "hi", replyMarkup: markup);

        BotApiRig.SeenRequest seen = Assert.Single(_rig.Seen);
        Assert.Equal(HttpMethod.Post, seen.Method);
        Assert.Equal($"/bot{BotApiRig.TOKEN}/sendMessage", seen.Path);
        Assert.Equal("application/json", seen.ContentType!.MediaType);
        Assert.Equal(
            normalized("""{"chat_id":42,"text":"hi","reply_markup":{"inline_keyboard":[[{"text":"A","callback_data":"a"}]]}}"""),
            normalized(seen.Text));
        Assert.Equal(7, sent.MessageId);
        Assert.Equal(42, sent.Chat.Id);
    }

    [Fact]
    public async Task Should_Leave_Out_Absent_Fields()
    {
        await _rig.Client.SendMessage(-1001, "plain");
        await _rig.Client.EditMessageReplyMarkup(5, 9);
        await _rig.Client.AnswerCallbackQuery("q1");

        Assert.Equal(normalized("""{"chat_id":-1001,"text":"plain"}"""), normalized(_rig.Seen[0].Text));
        Assert.Equal(normalized("""{"chat_id":5,"message_id":9}"""), normalized(_rig.Seen[1].Text));
        Assert.Equal(normalized("""{"callback_query_id":"q1"}"""), normalized(_rig.Seen[2].Text));
    }

    [Fact]
    public async Task Should_Name_Every_Method_And_Its_Fields_As_The_Bot_Api_Does()
    {
        await _rig.Client.SendChatAction(1, ChatAction.UPLOAD_PHOTO);
        await _rig.Client.SendChatAction(1, ChatAction.TYPING);
        await _rig.Client.EditMessageText(1, 2, "t");
        await _rig.Client.DeleteMessage(1, 2);
        await _rig.Client.SetMyCommands([new MenuCommand("crop", "Crop the image")]);

        Assert.Equal(
            ["sendChatAction", "sendChatAction", "editMessageText", "deleteMessage", "setMyCommands"],
            _rig.Seen.Select(s => s.Path[(s.Path.LastIndexOf('/') + 1)..]));
        Assert.Equal(normalized("""{"chat_id":1,"action":"upload_photo"}"""), normalized(_rig.Seen[0].Text));
        Assert.Equal(normalized("""{"chat_id":1,"action":"typing"}"""), normalized(_rig.Seen[1].Text));
        Assert.Equal(normalized("""{"chat_id":1,"message_id":2,"text":"t"}"""), normalized(_rig.Seen[2].Text));
        Assert.Equal(normalized("""{"chat_id":1,"message_id":2}"""), normalized(_rig.Seen[3].Text));
        Assert.Equal(
            normalized("""{"commands":[{"command":"crop","description":"Crop the image"}]}"""), normalized(_rig.Seen[4].Text));
    }

    [Fact]
    public async Task Should_Read_The_Bot_Itself()
    {
        _rig.ReplyOk("""{"id":123456,"is_bot":true,"first_name":"Stencil","username":"stencil_bot","can_join_groups":true}""");

        User me = await _rig.Client.GetMe();

        Assert.Equal(123456, me.Id);
        Assert.Equal("stencil_bot", me.Username);
        Assert.Equal($"/bot{BotApiRig.TOKEN}/getMe", _rig.Seen[0].Path);
    }

    [Fact]
    public async Task Should_Throw_The_Description_And_Code_Of_A_Refusal()
    {
        _rig.Reply("""{"ok":false,"error_code":400,"description":"Bad Request: message text is empty"}""", HttpStatusCode.BadRequest);

        ApiRequestException ex = await Assert.ThrowsAsync<ApiRequestException>(() => _rig.Client.SendMessage(1, ""));

        Assert.Equal(400, ex.ErrorCode);
        Assert.Equal("Bad Request: message text is empty", ex.Message);
    }

    [Fact]
    public async Task Should_Refuse_An_Unreadable_Reply_Without_Echoing_The_Token()
    {
        _rig.Reply(() => new HttpResponseMessage(HttpStatusCode.BadGateway) { Content = new StringContent("<html>502</html>") });

        ApiRequestException ex = await Assert.ThrowsAsync<ApiRequestException>(() => _rig.Client.SendMessage(1, "x"));

        Assert.Equal(502, ex.ErrorCode);
        Assert.DoesNotContain("SECRET", ex.ToString());
    }

    [Fact]
    public async Task Should_Refuse_A_Reply_Past_The_Cap_Unread()
    {
        _rig.Reply(() =>
        {
            HttpResponseMessage reply = BotApiRig.Ok("true");
            reply.Content.Headers.ContentLength = TelegramBotClient.MAX_REPLY_BYTES + 1;
            return reply;
        });

        await Assert.ThrowsAsync<ApiRequestException>(() => _rig.Client.SendMessage(1, "x"));
    }

    [Fact]
    public async Task Should_Retry_A_Short_Flood_Wait_And_Give_Up_On_A_Long_One()
    {
        const string flood = """{"ok":false,"error_code":429,"description":"Too Many Requests: retry after 0","parameters":{"retry_after":0}}""";
        _rig.Reply(flood, HttpStatusCode.TooManyRequests).ReplyOk("""{"message_id":1,"chat":{"id":1}}""");

        Message sent = await _rig.Client.SendMessage(1, "x");

        Assert.Equal(1, sent.MessageId);
        Assert.Equal(2, _rig.Seen.Count);

        _rig.Reply("""{"ok":false,"error_code":429,"description":"Too Many Requests: retry after 600","parameters":{"retry_after":600}}""",
            HttpStatusCode.TooManyRequests);
        ApiRequestException ex = await Assert.ThrowsAsync<ApiRequestException>(() => _rig.Client.SendMessage(1, "y"));
        Assert.Equal(600, ex.RetryAfter);
        Assert.Equal(3, _rig.Seen.Count);
    }

    /// <summary>A typing indicator or a spinner dismissal is sent once: a flood wait on it would hold back the reply it announces, and a refused indicator fails nothing.</summary>
    [Fact]
    public async Task Should_Not_Wait_Out_A_Flood_Limit_For_An_Indicator_Or_A_Tap_Answer()
    {
        const string flood = """{"ok":false,"error_code":429,"description":"Too Many Requests","parameters":{"retry_after":0}}""";
        _rig.Reply(flood, HttpStatusCode.TooManyRequests);

        Assert.False(await _rig.Client.SendChatAction(1, ChatAction.TYPING));

        Assert.Single(_rig.Seen);
        _rig.Reply(flood, HttpStatusCode.TooManyRequests);
        await Assert.ThrowsAsync<ApiRequestException>(() => _rig.Client.AnswerCallbackQuery("q"));
        Assert.Equal(2, _rig.Seen.Count);
    }

    [Fact]
    public async Task Should_Stop_Sending_After_The_Attempt_Count()
    {
        const string flood = """{"ok":false,"error_code":429,"description":"Too Many Requests","parameters":{"retry_after":0}}""";
        for (int i = 0; i < TelegramBotClient.MAX_ATTEMPTS; i++)
        {
            _rig.Reply(flood, HttpStatusCode.TooManyRequests);
        }

        await Assert.ThrowsAsync<ApiRequestException>(() => _rig.Client.SendMessage(1, "x"));

        Assert.Equal(TelegramBotClient.MAX_ATTEMPTS, _rig.Seen.Count);
    }

    [Theory]
    [InlineData("")]
    [InlineData("no-colon")]
    [InlineData("abc:def")]
    [InlineData("123:")]
    [InlineData("123:a/b")]
    public void Should_Refuse_A_Malformed_Token_At_Construction(string token)
    {
        ArgumentException ex = Assert.Throws<ArgumentException>(() => new TelegramBotClient(token));
        if (token.Length > 0)
        {
            Assert.DoesNotContain(token, ex.Message);
        }
    }

    [Fact]
    public async Task Should_Report_A_Silent_Telegram_As_A_Timeout_Not_A_Cancellation()
    {
        using CannedHttpMessageHandler silent = new((_, _) => BotApiRig.Ok("true")) { Hang = true };
        using TelegramBotClient client = new(BotApiRig.TOKEN, silent) { Timeout = TimeSpan.FromMilliseconds(100) };

        TimeoutException ex = await Assert.ThrowsAsync<TimeoutException>(() => client.SendMessage(1, "x"));
        await Assert.ThrowsAsync<TimeoutException>(() => client.DownloadFile("photos/a.jpg", new MemoryStream()));

        Assert.DoesNotContain("SECRET", ex.ToString());
    }

    [Fact]
    public async Task Should_Hold_A_Stalled_Reply_Body_To_The_Same_Timeout()
    {
        _rig.Reply(() => new HttpResponseMessage(HttpStatusCode.OK) { Content = new StreamContent(new BotApiRig.StalledStream()) });
        _rig.Client.Timeout = TimeSpan.FromMilliseconds(100);

        await Assert.ThrowsAsync<TimeoutException>(() => _rig.Client.SendMessage(1, "x"));
    }

    [Fact]
    public async Task Should_Hold_A_Trickling_Download_Body_To_The_Same_Timeout()
    {
        _rig.Reply(() => new HttpResponseMessage(HttpStatusCode.OK) { Content = new StreamContent(new BotApiRig.StalledStream()) });
        _rig.Client.Timeout = TimeSpan.FromMilliseconds(100);

        Task download = _rig.Client.DownloadFile("photos/a.jpg", new MemoryStream());
        Task first = await Task.WhenAny(download, Task.Delay(TimeSpan.FromSeconds(5)));

        Assert.Same(download, first);
        await Assert.ThrowsAsync<TimeoutException>(() => download);
    }

    [Fact]
    public async Task Should_Unwind_The_Callers_Own_Cancellation_As_One()
    {
        using CannedHttpMessageHandler silent = new((_, _) => BotApiRig.Ok("true")) { Hang = true };
        using TelegramBotClient client = new(BotApiRig.TOKEN, silent);
        using CancellationTokenSource caller = new(TimeSpan.FromMilliseconds(100));

        await Assert.ThrowsAnyAsync<OperationCanceledException>(() => client.SendMessage(1, "x", cancellationToken: caller.Token));
    }
}
