using Stencil.TelegramBot.Bot.Telegram;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Access;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Domain.Llm.Wire;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Llm.Prompt;

/// <summary>The ⏹ Stop button through the real <see cref="UpdateRouter"/>, so the gate bypass is exercised: a running turn holds the user's <see cref="UserGate"/>, so a stop tap routed the normal way would queue behind the very turn it cancels.</summary>
public sealed class PromptStopTests : IDisposable
{
    private const long _userId = 77;
    private const long _chatId = 88;

    private readonly HandlerRig _rig = new("bot-stop", _userId, _chatId, new BotOptions { AllowedUsers = AnyUser.Instance });

    public void Dispose() => _rig.Dispose();

    [Fact]
    public async Task Should_Carry_A_Stop_Button_On_The_Working_Notice()
    {
        await _rig.Dispatch("/blank");
        _rig.Llm.CannedReplies.Enqueue(new LlmReply("""{"reply":"ok","actions":[]}"""));

        await _rig.Dispatch("/prompt anything");

        SendMessageRequest notice = _rig.Messages.First(m => m.Text.Contains("Working on your request"));
        InlineKeyboardMarkup keyboard = Assert.IsType<InlineKeyboardMarkup>(notice.ReplyMarkup);
        Assert.Equal(CallbackAction.STOP_TOKEN, keyboard.InlineKeyboard.Single().Single().CallbackData);
    }

    [Fact]
    public async Task Should_End_The_Running_Turn_As_Plain_Info_On_Stop()
    {
        await _rig.Dispatch("/blank");
        _rig.Llm.BlockUntilCancelled = true;
        Task turn = _rig.Dispatch("/prompt take your time");
        await _rig.Llm.InFlight.Task.WaitAsync(TimeSpan.FromSeconds(10));

        // The tap lands WHILE the turn holds the user's gate — it must not block on it.
        await _rig.TapThroughRouter(CallbackAction.STOP_TOKEN).WaitAsync(TimeSpan.FromSeconds(10));
        await turn.WaitAsync(TimeSpan.FromSeconds(10));

        // The tap's line always reads before the turn's own, whichever thread gets there first.
        SendMessageRequest[] sent = [.. _rig.Messages];
        Assert.Contains("Stopping", sent[^2].Text);
        SendMessageRequest stopped = sent[^1];
        Assert.Contains("Stopped", stopped.Text);
        // A stop is what the user asked for: info, no error glyph…
        Assert.DoesNotContain("🔴", stopped.Text);
        // …and the line names the button under it — a bubble is laid out at its keyboard's
        // width, so a bare "Stopped." would sit in a wide empty box.
        Assert.Contains("Retry", stopped.Text);
        // …but the request went unanswered, so it carries the same Retry button a failure does,
        // and the prompt is parked for that button to re-run.
        InlineKeyboardMarkup retry = Assert.IsType<InlineKeyboardMarkup>(stopped.ReplyMarkup);
        Assert.Equal("retry:prompt", retry.InlineKeyboard.Single().Single().CallbackData);
        Assert.Equal("take your time", (await _rig.Store.GetAsync(_userId)).LastRetryablePrompt);
        // The turn was cancelled before it could plan anything, so the image is untouched.
        Assert.Single(_rig.Bot.Requests.OfType<SendPhotoRequest>());
    }

    [Fact]
    public async Task Should_Re_Run_The_Same_Prompt_On_Retry_After_A_Stop()
    {
        await _rig.Dispatch("/blank");
        _rig.Llm.BlockUntilCancelled = true;
        Task turn = _rig.Dispatch("/prompt take your time");
        await _rig.Llm.InFlight.Task.WaitAsync(TimeSpan.FromSeconds(10));
        await _rig.TapThroughRouter(CallbackAction.STOP_TOKEN).WaitAsync(TimeSpan.FromSeconds(10));
        await turn.WaitAsync(TimeSpan.FromSeconds(10));

        // Second time round the model answers, so the retried turn lands like any other.
        _rig.Llm.BlockUntilCancelled = false;
        _rig.Llm.CannedReplies.Enqueue(new LlmReply("""{"reply":"done now","actions":[]}"""));
        await _rig.TapThroughRouter("retry:prompt").WaitAsync(TimeSpan.FromSeconds(10));

        Assert.Equal(2, _rig.Llm.Requests.Count);
        Assert.Contains("take your time", _rig.Llm.Requests[^1].Messages[^1].Text);
        Assert.Contains(_rig.Messages, m => m.Text.Contains("done now"));
        // The turn landed, so the button has nothing left to re-run.
        Assert.Null((await _rig.Store.GetAsync(_userId)).LastRetryablePrompt);
    }

    [Fact]
    public void Should_Queue_A_Stop_Tap_In_No_Lane_And_Everything_Else_In_Its_Users()
    {
        CallbackQuery stop = new() { Id = "a", From = new User { Id = _userId }, Data = CallbackAction.STOP_TOKEN };
        CallbackQuery other = new() { Id = "b", From = new User { Id = _userId }, Data = "retry:prompt" };
        Message sent = new() { From = new User { Id = _userId }, Chat = new Chat { Id = _chatId } };
        Message unsigned = new() { Chat = new Chat { Id = _chatId } };

        // The pump would otherwise queue the stop behind the very turn it cancels.
        Assert.Null(UpdateRouter.LaneOf(stop));
        Assert.Equal(_userId, UpdateRouter.LaneOf(other));
        Assert.Equal(_userId, UpdateRouter.LaneOf(sent));
        Assert.Equal(_chatId, UpdateRouter.LaneOf(unsigned));
    }

    [Fact]
    public async Task Should_Say_So_On_Stop_With_Nothing_Running()
    {
        await _rig.Dispatch("/blank");

        await _rig.TapThroughRouter(CallbackAction.STOP_TOKEN);

        Assert.Contains("already finished", _rig.Messages.Last().Text);
    }
}
