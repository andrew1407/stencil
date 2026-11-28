using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Application.Llm;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Tests.Llm.Prompt;

/// <summary>The <c>/prompt</c> (and <c>/p</c>) main path: both verbs, the usage hint, reply + photo, the media group for variants, warning surfacing, LLM failures as chat text, and every render deleted once sent.</summary>
public sealed class PromptHandlerTests : PromptHandlerTestBase
{
    [Fact]
    public async Task Should_Send_The_Usage_Hint_And_Never_Call_The_Llm_On_A_Bare_Prompt()
    {
        await Dispatch("/prompt");

        SendMessageRequest usage = Assert.Single(_bot.Requests.OfType<SendMessageRequest>());
        Assert.Contains("Usage: /prompt", usage.Text);
        Assert.Empty(_llm.Requests);
    }

    [Fact]
    public async Task Should_Send_The_Reply_Then_The_Photo_For_A_Prompt_With_An_Action_Plan()
    {
        await Dispatch("/blank");
        _llm.CannedReplies.Enqueue(new LlmReply(
            """{"reply":"Made it black & white.","actions":[{"op":"filter","mode":"bw"}]}"""));

        await Dispatch("/prompt make it black and white");

        SendMessageRequest reply = _bot.Requests.OfType<SendMessageRequest>().Last();
        Assert.Equal("Made it black & white.", reply.Text);
        // /blank sent one photo; the prompt result is the second.
        Assert.Equal(2, _bot.Requests.OfType<SendPhotoRequest>().Count());
        Assert.Equal("bw", _cli.LastRequest!.Filter);
        // The working image (a rendered .png) rode along as the vision attachment.
        LlmChatRequest request = Assert.Single(_llm.Requests);
        Assert.Equal("image/png", Assert.Single(request.Messages[^1].Images).MediaType);
    }

    [Fact]
    public async Task Should_Dispatch_On_The_Short_Alias_P_Too()
    {
        await Dispatch("/blank");
        _llm.CannedReplies.Enqueue(new LlmReply("Just chatting."));

        await Dispatch("/p hello there");

        Assert.Single(_llm.Requests);
        SendMessageRequest reply = _bot.Requests.OfType<SendMessageRequest>().Last();
        Assert.Equal("Just chatting.", reply.Text);
        // Chat-only: no photo beyond the /blank render.
        Assert.Single(_bot.Requests.OfType<SendPhotoRequest>());
    }

    [Fact]
    public async Task Should_Send_Variants_As_One_Media_Group()
    {
        await Dispatch("/blank");
        _llm.CannedReplies.Enqueue(new LlmReply(
            """
            {"reply":"Two takes.","actions":[],"variants":[
              {"label":"rotated","actions":[{"op":"rotate","dir":"left"}]},
              {"label":"sepia","actions":[{"op":"filter","mode":"sepia"}]}]}
            """));

        await Dispatch("/prompt two variants please");

        SendMediaGroupRequest album = Assert.Single(_bot.Requests.OfType<SendMediaGroupRequest>());
        Assert.Equal(2, album.Media.Count());
        await assertOnlyTheOriginalRemains();
    }

    [Fact]
    public async Task Should_Delete_A_Lone_Variant_Once_It_Is_Sent()
    {
        await Dispatch("/blank");
        _llm.CannedReplies.Enqueue(new LlmReply(
            "{\"reply\":\"bw + one rotated variant\",\"actions\":[{\"op\":\"filter\",\"mode\":\"bw\"}],\n"
            + " \"variants\":[{\"label\":\"turned\",\"actions\":[{\"op\":\"rotate\",\"dir\":\"right\",\"times\":2}]}]}"));

        await Dispatch("/prompt bw and a turned take");

        Assert.Equal(3, _bot.Requests.OfType<SendPhotoRequest>().Count()); // blank, result, variant
        await assertOnlyTheOriginalRemains();
    }

    [Fact]
    public async Task Should_Buffer_Only_The_Last_Render_And_Delete_The_Superseded_One_Under_A_Capture()
    {
        await Dispatch("/blank");
        List<PromptRender> captured = new();

        using (_handlers.BeginRenderCapture(UserId, captured))
        {
            await _handlers.RenderAndSendAsync(UserId, ChatId, CancellationToken.None);
            await _handlers.RenderAndSendAsync(UserId, ChatId, CancellationToken.None);
        }

        Assert.True(File.Exists(Assert.Single(captured).Result.Path));
        Assert.False(File.Exists(_cli.Requests[^2].Output));
    }

    // A sent render is spent; only the working image may outlive the turn.
    private async Task assertOnlyTheOriginalRemains()
    {
        string? original = (await _store.GetAsync(UserId)).OriginalImagePath;
        Assert.All(_cli.Requests.Where(r => r.Output != original), r => Assert.False(File.Exists(r.Output), r.Output));
    }

    [Fact]
    public async Task Should_Append_The_Unknown_Op_Warning_To_The_Reply()
    {
        await Dispatch("/blank");
        _llm.CannedReplies.Enqueue(new LlmReply(
            """{"reply":"Done.","actions":[{"op":"sharpen"},{"op":"filter","mode":"bw"}]}"""));

        await Dispatch("/prompt sharpen and bw");

        SendMessageRequest reply = _bot.Requests.OfType<SendMessageRequest>().Last();
        Assert.Contains("Done.", reply.Text);
        Assert.Contains("sharpen", reply.Text);
        Assert.Contains("🟡", reply.Text);
    }

    [Fact]
    public async Task Should_Show_Llm_Failures_As_Chat_Text_Not_Crashes()
    {
        await Dispatch("/blank");
        _llm.Throw = new LlmException("The AI response was cut off at the token limit — try a shorter or simpler request.", LlmFailure.TRUNCATED);

        await Dispatch("/prompt do everything");

        SendMessageRequest reply = _bot.Requests.OfType<SendMessageRequest>().Last();
        Assert.Contains("cut off at the token limit", reply.Text);
        // No render was attempted beyond the /blank one.
        Assert.Single(_bot.Requests.OfType<SendPhotoRequest>());
    }
}
