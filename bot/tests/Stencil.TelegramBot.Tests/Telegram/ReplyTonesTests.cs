using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Tests.Telegram;

/// <summary>The reply-tone convention (<see cref="Replies.Tag"/>) as the user meets it: one representative reply per category, driven through the real handlers. The glyph mapping itself lives in <see cref="RepliesTests"/>.</summary>
public sealed class ReplyTonesTests : IDisposable
{
    private const long _userId = 71;
    private const long _chatId = 72;

    private readonly RecordingServerService _servers = new();
    private readonly HandlerRig _rig;

    public ReplyTonesTests() =>
        _rig = new HandlerRig("bot-tones", _userId, _chatId, new BotOptions { AllowedUsers = AnyUser.Instance }, servers: _ => _servers);

    public void Dispose() => _rig.Dispose();

    // The reported case: /connect against a server that rejects the token.
    [Fact]
    public async Task Should_Mark_A_Connection_Failure_As_An_Error()
    {
        _servers.ConnectThrows = new ServerException("unauthorized", "missing or invalid token", 401);

        await _rig.Send("/connect https://stencil.example.com bad-token");

        Assert.StartsWith("🔴 ", _rig.LastText);
        // The wording itself is untouched — only the prefix is new.
        Assert.Contains("missing or invalid token", _rig.LastText);
    }

    [Fact]
    public async Task Should_Mark_A_Cli_Failure_As_An_Error_Too()
    {
        _rig.Cli.FailWhen = _ => true;

        await _rig.Send("/blank");

        Assert.Equal("🔴 canned CLI failure", _rig.LastText);
    }

    [Fact]
    public async Task Should_Mark_An_Assistant_Failure_As_An_Error()
    {
        await _rig.Dispatch("/blank");
        _rig.Llm.Throw = new LlmException("Could not reach the AI service.");

        await _rig.Dispatch("/prompt make it sepia");

        Assert.Equal("🔴 Could not reach the AI service.", _rig.LastText);
    }

    // A plan that half-ran: the reply stays plain, each warning line carries the warning glyph.
    [Fact]
    public async Task Should_Mark_Plan_Warnings_As_Warnings()
    {
        await _rig.Dispatch("/blank");
        _rig.Llm.CannedReplies.Enqueue(new LlmReply(
            """{"reply":"Rotated it.","actions":[{"op":"rotate","dir":"right"},{"op":"save"}]}"""));

        await _rig.Dispatch("/prompt rotate and save it");

        string text = _rig.Bot.Requests.OfType<SendMessageRequest>().Last().Text;
        Assert.StartsWith("Rotated it.", text);
        Assert.Contains("🟡 ", text);
        Assert.DoesNotContain("🟡 🟡", text);
    }

    [Fact]
    public async Task Should_Mark_A_Confirmed_Server_Action_As_Success()
    {
        await _rig.Send("/connect https://stencil.example.com");

        Assert.Equal("✅ Connected to https://stencil.example.com.", _rig.LastText);
    }

    [Fact]
    public async Task Should_Mark_A_Plain_Notice_As_A_Notice()
    {
        // Nothing failed and nothing changed: /disconnect with no matching connection.
        _servers.DisconnectResult = false;

        await _rig.Dispatch("/disconnect https://nowhere.example.com");

        Assert.Equal("ℹ️ No matching connection to disconnect.", _rig.LastText);
    }

    // core refuses an edge outside the image; the bot answers with the crop help and stores nothing.
    [Fact]
    public async Task Should_Answer_A_Crop_Edge_Outside_The_Image_With_The_Crop_Help()
    {
        await _rig.Send("/blank a4 pink");
        int renders = _rig.Cli.EditCalls;

        await _rig.Send("/crop x1=-20 y1=0px y2=10px");

        Assert.Equal(Replies.CropUsage(), _rig.LastText);
        Assert.Equal(renders, _rig.Cli.EditCalls);
        Assert.Null((await _rig.Store.GetAsync(_userId)).Edits.CropSpec);
    }
}
