using System.Text;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Exports;

// /json and /project: the working image's layout and its .stencil bundle, sent as documents.
public sealed class ExportCommands
{
    private readonly ISessionStore _store;
    private readonly ITelegramBotClient _bot;
    private readonly EditingService _editing;

    public ExportCommands(ISessionStore store, ITelegramBotClient bot, EditingService editing)
    {
        _store = store;
        _bot = bot;
        _editing = editing;
    }

    public async Task JsonAsync(long userId, long chatId, CancellationToken ct)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        if (!session.HasImage)
        {
            await _bot.SendMessage(chatId, Replies.NoImage(), cancellationToken: ct);
            return;
        }
        string json = _editing.ExportLayoutJson(session);
        byte[] bytes = Encoding.UTF8.GetBytes(json);
        string fileName = $"{safeLabel(session.ImageLabel)}.json";
        using MemoryStream stream = new(bytes);
        InputFile document = InputFile.FromStream(stream, fileName);
        await _bot.SendDocument(chatId, document, caption: Replies.ExportLayoutCaption(), cancellationToken: ct);
    }

    public async Task ProjectAsync(long userId, long chatId, CancellationToken ct)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        if (!session.HasImage)
        {
            await _bot.SendMessage(chatId, Replies.NoImage(), cancellationToken: ct);
            return;
        }
        byte[] bytes = await _editing.ExportProjectFileAsync(userId, ct);
        string fileName = $"{safeLabel(session.ImageLabel)}.stencil";
        using MemoryStream stream = new(bytes);
        InputFile document = InputFile.FromStream(stream, fileName);
        await _bot.SendDocument(chatId, document, caption: Replies.ExportProjectCaption(), cancellationToken: ct);
    }

    private static string safeLabel(string? label)
    {
        if (string.IsNullOrWhiteSpace(label))
        {
            return "layout";
        }
        StringBuilder sb = new();
        foreach (char c in label)
        {
            sb.Append(char.IsLetterOrDigit(c) || c is '-' or '_' ? c : '_');
        }
        string cleaned = sb.ToString().Trim('_');
        return cleaned.Length == 0 ? "layout" : cleaned;
    }
}
