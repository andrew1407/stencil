using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Application.Llm;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands.Results;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Edits;

// The edit history and the working image: /undo, /redo, /undoline, /clearlines, /reset, /drop,
// /image.
public sealed class HistoryCommands
{
    private readonly ISessionStore _store;
    private readonly ITelegramBotClient _bot;
    private readonly EditingService _editing;
    private readonly PromptService _prompts;
    private readonly ResultSender _results;

    public HistoryCommands(ISessionStore store, ITelegramBotClient bot, EditingService editing,
        PromptService prompts, ResultSender results)
    {
        _store = store;
        _bot = bot;
        _editing = editing;
        _prompts = prompts;
        _results = results;
    }

    public async Task UndoAsync(long userId, long chatId, CancellationToken ct)
    {
        UserSession before = await _store.GetAsync(userId, ct);
        if (!before.HasImage)
        {
            await _bot.SendMessage(chatId, Replies.NoImage(), cancellationToken: ct);
            return;
        }
        if (before.EditHistory.Count == 0)
        {
            await _bot.SendMessage(chatId, Replies.UndoEmpty(), replyMarkup: Keyboards.EditMenu(before.ActiveProjectId is not null), cancellationToken: ct);
            return;
        }
        await _editing.UndoAsync(userId, ct: ct);
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    public async Task RedoAsync(long userId, long chatId, CancellationToken ct)
    {
        UserSession before = await _store.GetAsync(userId, ct);
        if (!before.HasImage)
        {
            await _bot.SendMessage(chatId, Replies.NoImage(), cancellationToken: ct);
            return;
        }
        if (before.EditRedo.Count == 0)
        {
            await _bot.SendMessage(chatId, Replies.RedoEmpty(), replyMarkup: Keyboards.EditMenu(before.ActiveProjectId is not null), cancellationToken: ct);
            return;
        }
        await _editing.RedoAsync(userId, ct: ct);
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    public async Task UndoLineAsync(long userId, long chatId, CancellationToken ct)
    {
        UserSession session = await _editing.RemoveLastLineAsync(userId, ct);
        if (!session.HasImage)
        {
            await _bot.SendMessage(chatId, Replies.NoImage(), cancellationToken: ct);
            return;
        }
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    public async Task ClearLinesAsync(long userId, long chatId, CancellationToken ct)
    {
        UserSession session = await _editing.ClearLinesAsync(userId, ct);
        if (!session.HasImage)
        {
            await _bot.SendMessage(chatId, Replies.NoImage(), cancellationToken: ct);
            return;
        }
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    public async Task ResetAsync(long userId, long chatId, CancellationToken ct)
    {
        await _editing.ResetEditsAsync(userId, ct);
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    // A full "start over": the assistant's conversation (which talks about that image) is forgotten
    // too.
    public async Task DropAsync(long userId, long chatId, CancellationToken ct)
    {
        await _editing.DropImageAsync(userId, ct);
        _prompts.ClearHistory(userId);
        await _bot.SendMessage(
            chatId,
            Replies.ImageDropped(),
            replyMarkup: Keyboards.MainMenu(),
            cancellationToken: ct);
    }

    // Non-mutating — never triggers auto-sync.
    public Task ImageAsync(long userId, long chatId, CancellationToken ct) =>
        _results.RenderAndSendAsync(userId, chatId, ct, mutating: false);
}
