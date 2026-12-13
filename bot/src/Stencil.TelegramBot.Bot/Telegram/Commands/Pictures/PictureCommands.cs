using Microsoft.Extensions.Logging;
using Stencil.TelegramBot.Application.Llm.Pictures;
using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands.Results;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Pictures;

// A reply's pictures in the chat (llm-chat.md §14.5): each a photo under the reply text with its own
// keyboard — a media group cannot carry one, so several go as one group, then a keyboard per picture;
// a clip (§14.6) goes alone as it came — and the taps on those keyboards, `pic:<act>:<id>:<n>[:<server>]`.
public sealed class PictureCommands
{
    public const string TOKEN_PREFIX = "pic:";

    private readonly PictureService _pictures;
    private readonly ITelegramBotClient _bot;
    private readonly ResultSender _results;
    private readonly ILogger _logger;

    public PictureCommands(PictureService pictures, ITelegramBotClient bot, ResultSender results, ILogger logger)
    {
        _pictures = pictures;
        _bot = bot;
        _results = results;
        _logger = logger;
    }

    public async Task SendAsync(long userId, long chatId, IReadOnlyList<ReplyPicture> pictures, CancellationToken ct)
    {
        if (pictures.Count == 0)
        {
            return;
        }
        ReplyPictureStore.Entry entry = await _pictures.RememberAsync(userId, pictures, ct);
        bool clips = pictures.Any(static p => p.IsClip);
        await _bot.SendChatAction(chatId, clips ? ChatAction.UPLOAD_VIDEO : ChatAction.UPLOAD_PHOTO, cancellationToken: ct);
        if (pictures.Count > 1 && !clips && await trySendGroupAsync(chatId, entry, ct))
        {
            for (int i = 0; i < pictures.Count; i++)
            {
                await _bot.SendMessage(chatId, Replies.PictureCaption(i + 1, pictures.Count),
                    replyMarkup: Keyboards.PictureMenu(entry.Id, i + 1), cancellationToken: ct);
            }
            return;
        }
        // A file Telegram refuses is counted, not thrown: the turn's results and save-back follow this.
        int refused = 0;
        for (int i = 0; i < pictures.Count; i++)
        {
            try
            {
                await sendOneAsync(chatId, entry, i, pictures.Count == 1 ? null : Replies.PictureCaption(i + 1, pictures.Count), ct);
            }
            catch (ApiRequestException ex)
            {
                _logger.LogWarning(ex, "Telegram refused reply picture {Index} of {Count}", i + 1, pictures.Count);
                refused++;
            }
        }
        if (refused > 0)
        {
            await _bot.SendMessage(chatId, Replies.Tag(Replies.Tone.WARNING, PictureNames.DroppedNote(refused)), cancellationToken: ct);
        }
    }

    // A GIF as an animation, an MP4 as a video, a WebM (which Telegram's clients do not play) as a document.
    private async Task sendOneAsync(long chatId, ReplyPictureStore.Entry entry, int i, string? caption, CancellationToken ct)
    {
        using MemoryStream stream = new(entry.Pictures[i].Bytes);
        InputFile file = InputFile.FromStream(stream, fileName(entry, i));
        InlineKeyboardMarkup menu = Keyboards.PictureMenu(entry.Id, i + 1);
        await (entry.Pictures[i].MediaType switch
        {
            "image/gif" => _bot.SendAnimation(chatId, file, caption, menu, ct),
            "video/mp4" => _bot.SendVideo(chatId, file, caption, menu, ct),
            "video/webm" => _bot.SendDocument(chatId, file, caption, menu, ct),
            _ => _bot.SendPhoto(chatId, file, caption, menu, ct),
        });
    }

    private async Task<bool> trySendGroupAsync(long chatId, ReplyPictureStore.Entry entry, CancellationToken ct)
    {
        List<MemoryStream> streams = [.. entry.Pictures.Select(static p => new MemoryStream(p.Bytes))];
        try
        {
            await _bot.SendMediaGroup(chatId, streams.Select((s, i) => new InputMediaPhoto(
                InputFile.FromStream(s, fileName(entry, i))) { Caption = Replies.PictureCaption(i + 1, streams.Count) }),
                cancellationToken: ct);
            return true;
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            _logger.LogWarning(ex, "Picture media-group send failed; falling back to single photos");
            return false;
        }
        finally
        {
            streams.ForEach(static s => s.Dispose());
        }
    }

    private static string fileName(ReplyPictureStore.Entry entry, int i) => $"picture-{i + 1}.{entry.Pictures[i].Extension}";

    public async Task HandleTapAsync(long userId, long chatId, int messageId, string data, CancellationToken ct)
    {
        string[] parts = data.Split(':');
        if (parts.Length < 4 || !int.TryParse(parts[3], out int n)
            || _pictures.Pictures.Find(userId, parts[2]) is not { } entry || n < 1 || n > entry.Pictures.Count)
        {
            await _bot.SendMessage(chatId, Replies.PictureGone(), cancellationToken: ct);
            return;
        }
        switch (parts[1])
        {
            case "o":
                if (await stillAsync(userId, chatId, entry, n - 1, ct) is not { } still)
                {
                    return;
                }
                string name = await _pictures.OpenAsync(userId, entry, still, ct);
                await _bot.SendMessage(chatId, Replies.PictureOpened(name), cancellationToken: ct);
                await _results.RenderAndSendAsync(userId, chatId, ct, mutating: false);
                return;
            case "c":
                await saveAsync(userId, chatId, entry, n - 1, await _pictures.CopyHomeAsync(userId, entry, ct), ct);
                return;
            case "p":
                await _bot.EditMessageReplyMarkup(chatId, messageId,
                    Keyboards.PictureDestinations(entry.Id, n, await _pictures.ServersAsync(userId, ct)), cancellationToken: ct);
                return;
            case "b":
                await _bot.EditMessageReplyMarkup(chatId, messageId, Keyboards.PictureMenu(entry.Id, n), cancellationToken: ct);
                return;
            case "l":
                await saveAsync(userId, chatId, entry, n - 1, null, ct);
                return;
            case "s":
                string? server = parts.Length < 5 ? null
                    : (await _pictures.ServersAsync(userId, ct)).FirstOrDefault(s => CallbackTokens.ServerKey(s) == parts[4]);
                if (server is null)
                {
                    await _bot.SendMessage(chatId, Replies.PictureServerGone(), cancellationToken: ct);
                    return;
                }
                await saveAsync(userId, chatId, entry, n - 1, server, ct);
                return;
        }
        await _bot.SendMessage(chatId, Replies.PictureGone(), cancellationToken: ct);
    }

    // The picture, or a clip's first frame; null after telling the chat why a clip has none.
    private async Task<ReplyPicture?> stillAsync(long userId, long chatId, ReplyPictureStore.Entry entry, int i, CancellationToken ct)
    {
        ReplyPicture? still = await _pictures.StillAsync(userId, entry, i, ct);
        if (still is null)
        {
            await _bot.SendMessage(chatId, Replies.ClipNoFrame(entry.Pictures[i].MediaType), cancellationToken: ct);
        }
        return still;
    }

    // `server` null is the bot's local store: the .stencil bundle into this chat.
    private async Task saveAsync(long userId, long chatId, ReplyPictureStore.Entry entry, int i, string? server, CancellationToken ct)
    {
        if (await stillAsync(userId, chatId, entry, i, ct) is not { } still)
        {
            return;
        }
        if (server is null)
        {
            PictureFile file = _pictures.SaveLocal(entry, still);
            using MemoryStream stream = new(file.Bytes);
            await _bot.SendDocument(chatId, InputFile.FromStream(stream, file.FileName),
                caption: Replies.PictureSavedLocal(file.Name, file.Description), cancellationToken: ct);
            return;
        }
        try
        {
            ProjectRecord record = await _pictures.SaveToServerAsync(userId, entry, still, server, ct);
            await _bot.SendMessage(chatId, Replies.PictureSavedServer(record.Name, server), cancellationToken: ct);
        }
        catch (Exception ex) when (ex is ServerException or InvalidOperationException)
        {
            await _bot.SendMessage(chatId, Replies.PictureSaveFailed(ex.Message), cancellationToken: ct);
        }
    }
}
