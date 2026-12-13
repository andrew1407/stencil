using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands;
using Stencil.TelegramBot.Application.Llm.Plan;

namespace Stencil.TelegramBot.Bot.Telegram.Messaging;

// A tap only COMPOSES the answer (§11.3); the composed labels go back through the prompt path as the
// model's words, never the user's.
public sealed class AskCardTaps
{
    private readonly CommandHandlers _handlers;
    private readonly ITelegramBotClient _bot;
    private readonly ISessionStore _store;

    public AskCardTaps(CommandHandlers handlers, ITelegramBotClient bot, ISessionStore store)
    {
        _handlers = handlers;
        _bot = bot;
        _store = store;
    }

    // ask:<n> picks (single-select submits at once, multi toggles); ask:send submits; a stale card
    // says so.
    public async Task HandleAsync(long userId, long chatId, CallbackQuery query, string token, CancellationToken ct)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        if (session.AskOptions.Count == 0)
        {
            await _bot.EditMessageText(chatId, query.Message!.MessageId, Replies.AskClosed(), cancellationToken: ct);
            return;
        }
        if (token == "custom")
        {
            await _bot.SendMessage(chatId, Replies.AskTypeAnswer(), cancellationToken: ct);
            return;
        }

        List<int> picked = session.AskPicked.ToList();
        if (token != "send")
        {
            if (!int.TryParse(token, out int index) || index < 0 || index >= session.AskOptions.Count)
            {
                return;   // a button from a card that has since been replaced
            }
            if (!session.AskMulti)
            {
                await submitAsync(userId, chatId, session, [index], ct);
                return;
            }
            if (!picked.Remove(index))
            {
                picked.Add(index);
            }
            await _store.SaveAsync(session with { AskPicked = picked }, ct);
            await _bot.EditMessageReplyMarkup(chatId, query.Message!.MessageId,
                Keyboards.AskCardKeyboard(session.AskOptions, true, picked, allowCustom: false), cancellationToken: ct);
            return;
        }
        if (picked.Count == 0)
        {
            await _bot.SendMessage(
                chatId, Replies.Tag(Replies.Tone.ERROR, Replies.AskPickOne()), cancellationToken: ct);
            return;
        }
        await submitAsync(userId, chatId, session, picked, ct);
    }

    // The prompt path typing them would take, marked as the card's own words (§10's echo guard skips
    // them); the card is retired so it cannot be answered twice.
    private async Task submitAsync(long userId, long chatId, UserSession session, IReadOnlyList<int> picked, CancellationToken ct)
    {
        string answer = OpPlanParser.AskAnswerText(picked.Select(i => session.AskOptions[i]));
        await _store.SaveAsync(session with { AskOptions = [], AskMulti = false, AskPicked = [] }, ct);
        if (answer.Length == 0)
        {
            return;
        }
        await _handlers.AskAnswerAsync(userId, chatId, answer, ct);
    }
}
