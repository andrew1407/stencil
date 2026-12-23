using Microsoft.Extensions.Logging;
using Stencil.TelegramBot.Application.Llm;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Configuration;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Access;
using Stencil.TelegramBot.Bot.Telegram.Commands.Pictures;
using Stencil.TelegramBot.Bot.Telegram.Commands.Results;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Assistant;

// /prompt — and every chat-mode message, which is the same turn: one model round, its results,
// its ask card and the chat save-back.
public sealed class PromptCommands
{
    private readonly ISessionStore _store;
    private readonly ITelegramBotClient _bot;
    private readonly IBotPolicy _options;
    private readonly PromptService _prompts;
    private readonly LlmAttachmentLoader _attachments;
    private readonly PromptCancellations _cancellations;
    private readonly ILogger _logger;
    private readonly ResultSender _results;
    private readonly ChatPersistence _chats;
    private readonly PictureCommands _pictures;

    public PromptCommands(ISessionStore store, ITelegramBotClient bot, IBotPolicy options, PromptService prompts,
        LlmAttachmentLoader attachments, PromptCancellations cancellations, ILogger logger,
        ResultSender results, ChatPersistence chats, PictureCommands pictures)
    {
        _store = store;
        _bot = bot;
        _options = options;
        _prompts = prompts;
        _attachments = attachments;
        _cancellations = cancellations;
        _logger = logger;
        _results = results;
        _chats = chats;
        _pictures = pictures;
    }

    // Re-reads the session first: the turn may have written it (chat history, a partly-applied
    // plan) before it ended.
    private async Task rememberForRetryAsync(long userId, string text, bool fromCard, CancellationToken ct)
    {
        UserSession pending = await _store.GetAsync(userId, ct);
        await _store.SaveAsync(pending with { LastRetryablePrompt = text, LastRetryableFromCard = fromCard }, ct);
    }

    // `fromCard`: the text is a tapped ask card's labels, which the §10 echo guard must not read as
    // the user's own words — on this turn, a retry of it, or any later one.
    public async Task PromptAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct, bool fromCard = false)
    {
        string text = cmd.ArgumentText.Trim();
        if (text.Length == 0)
        {
            await _bot.SendMessage(chatId, Replies.PromptUsage(), cancellationToken: ct);
            return;
        }
        UserSession session = await _store.GetAsync(userId, ct);
        // Null when there is no image or its format isn't in the accepted set — the turn is then
        // text-only.
        LlmImage? image = await _attachments.LoadAsync(session.OriginalImagePath, ct);
        // Telegram's chat action fades after ~5 s; the turn runs under its own token so the Stop
        // button can end it.
        using PromptCancellations.Registration turn = _cancellations.Begin(userId, ct);
        ProgressNotice working = await ProgressNotice.StartAsync(
            _bot, chatId, Replies.PromptWorking(), ChatAction.TYPING, _options.ProgressTick, ct,
            Keyboards.StopPrompt());
        PromptOutcome outcome;
        try
        {
            outcome = await _prompts.PromptAsync(userId, text, image, turn.Token, typed: !fromCard);
        }
        catch (OperationCanceledException) when (turn.Token.IsCancellationRequested && !ct.IsCancellationRequested)
        {
            // Stopped by the user: plain info, and it keeps the same Retry button a failure gets.
            await working.StopAsync();
            await rememberForRetryAsync(userId, text, fromCard, ct);
            await turn.StopAnnounced.WaitAsync(ct); // "Stopping…" reads first
            await _bot.SendMessage(
                chatId, Replies.PromptStopped(), replyMarkup: Keyboards.RetryPrompt(), cancellationToken: ct);
            return;
        }
        catch (LlmException ex)
        {
            // Never parsed as plans; deployment detail (endpoints, env vars) rides the log instead
            // of the reply.
            if (ex.OperatorDetail is string detail)
            {
                _logger.LogError("Assistant unavailable for user {UserId}: {Detail}", userId, detail);
            }
            await working.StopAsync(); // the notice goes before the failure it was covering
            // A refusal is the model's answer, not a failed call — re-sending it verbatim would
            // just repeat it.
            bool retryable = ex.Failure != LlmFailure.REFUSAL;
            if (retryable)
            {
                await rememberForRetryAsync(userId, text, fromCard, ct);
            }
            await _bot.SendMessage(
                chatId,
                Replies.Tag(Replies.Tone.ERROR, ex.Message),
                replyMarkup: retryable ? Keyboards.RetryPrompt() : null,
                cancellationToken: ct);
            return;
        }
        finally
        {
            await working.StopAsync();
        }
        // The turn landed, so an older Retry button has nothing left to re-run.
        if (session.LastRetryablePrompt is not null)
        {
            UserSession answered = await _store.GetAsync(userId, ct);
            await _store.SaveAsync(answered with { LastRetryablePrompt = null, LastRetryableFromCard = false }, ct);
        }
        await sendReplyAsync(userId, chatId, outcome, ct);
        // The SAME render-and-send path every slash command uses, so a synced project auto-uploads.
        if (outcome.Mutated)
        {
            await _results.RenderAndSendAsync(userId, chatId, ct);
            // The executed plan updated the stored session; fetched once here rather than once per
            // helper.
            session = await _store.GetAsync(userId, ct);
        }
        // Extra images (variant takes / extra frame picks) follow, as one album when several.
        if (outcome.Renders.Count == 1)
        {
            await _results.SendPromptRenderAsync(chatId, outcome.Renders[0], session, ct);
        }
        else if (outcome.Renders.Count > 1)
        {
            await _results.SendPromptAlbumAsync(chatId, outcome.Renders, ct);
        }
        // §10 export: one document per action, into the user's own chat.
        foreach (PromptExport export in outcome.Exports)
        {
            using MemoryStream stream = new(export.Bytes);
            await _bot.SendDocument(chatId, InputFile.FromStream(stream, export.FileName),
                caption: export.Caption, cancellationToken: ct);
        }
        // §11: the card goes out after the edits as its own message; a tap composes the user's next
        // turn.
        if (outcome.Ask is AskCard ask)
        {
            await sendAskCardAsync(chatId, ask, session, ct);
        }
        // §12.3: best-effort and last, so a failure can never swallow the reply or the results
        // above.
        await _chats.PersistAsync(userId, chatId, session, ct);
        // §10 clearChat, deferred to the END of the turn: nothing is cleared here, the Yes button
        // rides /chat clear.
        if (outcome.ClearChatRequested)
        {
            await _bot.SendMessage(
                chatId,
                Replies.ClearChatConfirm(),
                replyMarkup: Keyboards.ClearChatConfirmMenu(),
                cancellationToken: ct);
        }
    }

    // §14.5: a reply of pictures alone sends no empty text; the pictures go under the text.
    private async Task sendReplyAsync(long userId, long chatId, PromptOutcome outcome, CancellationToken ct)
    {
        string reply = outcome.Reply;
        if (outcome.Warnings.Count > 0)
        {
            reply += (reply.Length > 0 ? "\n\n" : "") + string.Join("\n",
                outcome.Warnings.Select(w => Replies.Tag(Replies.Tone.WARNING, w)));
        }
        if (reply.Length > 0)
        {
            await _bot.SendMessage(chatId, reply, cancellationToken: ct);
        }
        await _pictures.SendAsync(userId, chatId, outcome.Pictures, ct);
    }

    // §11.4: labels only — nothing here fetches on the model's behalf — stored on the session.
    private async Task sendAskCardAsync(long chatId, AskCard ask, UserSession session, CancellationToken ct)
    {
        IReadOnlyList<string> labels = ask.Options.Select(static o => o.Label).ToList();
        await _store.SaveAsync(session with { AskOptions = labels, AskMulti = ask.Multi, AskPicked = [] }, ct);

        string text = ask.Question;
        if (ask.AllowCustom)
        {
            text += Replies.AskCustomHint(ask.CustomLabel);
        }
        await _bot.SendMessage(
            chatId,
            text,
            replyMarkup: Keyboards.AskCardKeyboard(labels, ask.Multi, [], ask.AllowCustom),
            cancellationToken: ct);
    }
}
