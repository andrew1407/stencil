using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.PageFit;

// /pagefit [mode] [anchor] or /pagefit <anchor>; the page-fit menu's pf:<name> taps arrive here as
// the same command, so every value, typed or tapped, is checked against PageFits.
public sealed class PageFitCommands
{
    private readonly ISessionStore _store;
    private readonly ITelegramBotClient _bot;
    private readonly EditingService _editing;

    public PageFitCommands(ISessionStore store, ITelegramBotClient bot, EditingService editing)
    {
        _store = store;
        _bot = bot;
        _editing = editing;
    }

    public async Task PageFitAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        if (cmd.Args.Count == 0)
        {
            await sendPageFitAsync(chatId, Replies.PageFitCurrent(session.Edits), session.Edits, ct);
            return;
        }
        string? mode = null;
        string? anchor = null;
        foreach (string arg in cmd.Args)
        {
            if (mode is null && anchor is null && PageFits.TryMode(arg, out string m))
            {
                mode = m;
            }
            else if (anchor is null && PageFits.TryAnchor(arg, out string a))
            {
                anchor = a;
            }
            else
            {
                await _bot.SendMessage(chatId, Replies.PageFitUnknown(arg), cancellationToken: ct);
                return;
            }
        }
        string effective = mode ?? session.Edits.PageFit ?? PageFits.DefaultMode;
        if (anchor is not null && !PageFits.IsPlace(effective))
        {
            await _bot.SendMessage(chatId, Replies.PageFitAnchorNeedsPlace(), cancellationToken: ct);
            return;
        }
        session = await _editing.SetPageFitAsync(userId, effective, anchor, ct: ct);
        await sendPageFitAsync(chatId, Replies.PageFitSet(session.Edits), session.Edits, ct);
    }

    private Task sendPageFitAsync(long chatId, string text, EditState edits, CancellationToken ct) =>
        _bot.SendMessage(
            chatId,
            text,
            replyMarkup: Keyboards.PageFitSubmenu(edits.PageFit, edits.PageAnchor),
            cancellationToken: ct);
}
