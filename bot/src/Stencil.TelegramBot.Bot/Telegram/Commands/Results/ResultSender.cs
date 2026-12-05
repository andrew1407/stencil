using System.Collections.Concurrent;
using Microsoft.Extensions.Logging;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Application.Llm;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Results;

// Every rendered result a command, a prompt turn, a script or an album sends: the main render with
// its live-sync upload, and the extra takes as one photo or an album.
public sealed class ResultSender
{
    private readonly EditingService _editing;
    private readonly IServerService _servers;
    private readonly ISessionStore _store;
    private readonly ITelegramBotClient _bot;
    private readonly ILogger _logger;
    private readonly ConcurrentDictionary<long, List<PromptRender>> _renderCaptures = new();

    public ResultSender(EditingService editing, IServerService servers, ISessionStore store,
        ITelegramBotClient bot, ILogger logger)
    {
        _editing = editing;
        _servers = servers;
        _store = store;
        _bot = bot;
        _logger = logger;
    }

    public async Task RenderAndSendAsync(long userId, long chatId, CancellationToken ct, bool mutating = true)
    {
        // Album batch: buffer the render for the single media-group reply instead of sending.
        if (_renderCaptures.TryGetValue(userId, out List<PromptRender>? captured))
        {
            RenderResult buffered = await _editing.RenderAsync(userId, ct);
            UserSession current = await _store.GetAsync(userId, ct);
            // Only the last render is the photo's result, so an earlier one is spent.
            captured.ForEach(superseded => _editing.Discard(superseded.Result));
            captured.Clear();
            captured.Add(new PromptRender(current.ImageLabel ?? "image", buffered));
            return;
        }
        await _bot.SendChatAction(chatId, ChatAction.UPLOAD_PHOTO, cancellationToken: ct);
        RenderResult result = await _editing.RenderAsync(userId, ct);
        try
        {
            UserSession session = await _store.GetAsync(userId, ct);
            await sendResultPhotoAsync(chatId, result.Path, buildCaption(session, result),
                Keyboards.EditMenu(session.ActiveProjectId is not null), ct);
            // Live sync: a mutating edit on a synced active project auto-uploads the same render.
            if (mutating && session.SyncEnabled && session.ActiveProjectId is not null)
            {
                await autoSyncAsync(userId, chatId, result, ct);
            }
        }
        finally
        {
            _editing.Discard(result);
        }
    }

    private async Task autoSyncAsync(long userId, long chatId, RenderResult result, CancellationToken ct)
    {
        try
        {
            ProjectRecord record = await _servers.SaveActiveProjectAsync(userId, result, ct);
            await _bot.SendMessage(chatId, Replies.SyncSaved(record.Name, record.Version), cancellationToken: ct);
        }
        catch (ServerException ex)
        {
            await _bot.SendMessage(chatId, Replies.SyncFailed(ex.Message), cancellationToken: ct);
        }
    }

    private static string buildCaption(UserSession session, RenderResult result)
    {
        string label = session.ImageLabel ?? "image";
        string caption = $"{label} — {result.Size}";
        // Show where the image came from (Telegram auto-links the URL, so it's tappable).
        if (session.SourceUrl is string src)
        {
            caption += Replies.CaptionSource(src);
        }
        return caption;
    }

    // Streams the result file as a "result.png" photo.
    private async Task sendResultPhotoAsync(long chatId, string path, string caption,
        InlineKeyboardMarkup? keyboard, CancellationToken ct)
    {
        await using FileStream stream = File.OpenRead(path);
        InputFile photo = InputFile.FromStream(stream, "result.png");
        await _bot.SendPhoto(
            chatId,
            photo,
            caption: caption,
            replyMarkup: keyboard,
            cancellationToken: ct);
    }

    // One EXTRA image (a lone variant / frame pick); a mutating plan's main result goes through
    // RenderAndSendAsync.
    public async Task SendPromptRenderAsync(long chatId, PromptRender render, UserSession session, CancellationToken ct)
    {
        try
        {
            await _bot.SendChatAction(chatId, ChatAction.UPLOAD_PHOTO, cancellationToken: ct);
            await sendResultPhotoAsync(chatId, render.Result.Path, promptCaption(render),
                Keyboards.EditMenu(session.ActiveProjectId is not null), ct);
        }
        finally
        {
            _editing.Discard(render.Result);
        }
    }

    private static string promptCaption(PromptRender render) =>
        $"{render.Label} — {render.Result.Size}";

    // A collapsed album shows only the first caption, so it leads with the batch size.
    private static string albumLeadCaption(IReadOnlyList<PromptRender> renders) =>
        Replies.ResultsCaption(renders.Count, promptCaption(renders[0]));

    // Until disposed, this user's latest RenderAndSendAsync result is buffered instead of sent.
    public IDisposable BeginRenderCapture(long userId, List<PromptRender> captured)
    {
        _renderCaptures[userId] = captured;
        return new RenderCaptureScope(this, userId);
    }

    private sealed class RenderCaptureScope(ResultSender owner, long userId) : IDisposable
    {
        public void Dispose() => owner._renderCaptures.TryRemove(userId, out _);
    }

    public async Task SendRenderAlbumAsync(long chatId, IReadOnlyList<PromptRender> renders, CancellationToken ct)
    {
        if (renders.Count == 0)
        {
            return;
        }
        if (renders.Count > 1)
        {
            await SendPromptAlbumAsync(chatId, renders, ct);
            return;
        }
        try
        {
            await _bot.SendChatAction(chatId, ChatAction.UPLOAD_PHOTO, cancellationToken: ct);
            await sendResultPhotoAsync(chatId, renders[0].Result.Path, promptCaption(renders[0]), keyboard: null, ct);
        }
        finally
        {
            _editing.Discard(renders[0].Result);
        }
    }

    // Falls back to sequential photos when the album send fails (e.g. an API limit).
    public async Task SendPromptAlbumAsync(long chatId, IReadOnlyList<PromptRender> renders, CancellationToken ct)
    {
        try
        {
            if (await trySendMediaGroupAsync(chatId, renders, ct))
            {
                return;
            }
            foreach (PromptRender render in renders)
            {
                await sendResultPhotoAsync(chatId, render.Result.Path, promptCaption(render), keyboard: null, ct);
            }
        }
        finally
        {
            foreach (PromptRender render in renders)
            {
                _editing.Discard(render.Result);
            }
        }
    }

    private async Task<bool> trySendMediaGroupAsync(long chatId, IReadOnlyList<PromptRender> renders, CancellationToken ct)
    {
        await _bot.SendChatAction(chatId, ChatAction.UPLOAD_PHOTO, cancellationToken: ct);
        List<FileStream> streams = new();
        try
        {
            List<InputMediaPhoto> media = new();
            for (int i = 0; i < renders.Count; i++)
            {
                FileStream stream = File.OpenRead(renders[i].Result.Path);
                streams.Add(stream);
                media.Add(new InputMediaPhoto(InputFile.FromStream(stream, $"result-{i + 1}.png"))
                {
                    Caption = i == 0 ? albumLeadCaption(renders) : promptCaption(renders[i]),
                });
            }
            await _bot.SendMediaGroup(chatId, media, cancellationToken: ct);
            return true;
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            _logger.LogWarning(ex, "Media-group send failed; falling back to sequential photos");
            return false;
        }
        finally
        {
            foreach (FileStream stream in streams)
            {
                await stream.DisposeAsync();
            }
        }
    }
}
