using Microsoft.Extensions.Logging;
using Stencil.TelegramBot.Application.Llm;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Assistant;

// §12.3: the assistant's conversation mirrored into the active server project's chat file, and
// brought back when a project is fetched.
public sealed class ChatPersistence
{
    private readonly ISessionStore _store;
    private readonly PromptService _prompts;
    private readonly IServerService _servers;
    private readonly ITelegramBotClient _bot;
    private readonly ILogger _logger;

    public ChatPersistence(ISessionStore store, PromptService prompts, IServerService servers,
        ITelegramBotClient bot, ILogger logger)
    {
        _store = store;
        _prompts = prompts;
        _servers = servers;
        _bot = bot;
        _logger = logger;
    }

    // A failure never fails the turn: logged, and warned once (ChatSaveWarned, re-armed by the next
    // success).
    public async Task PersistAsync(long userId, long chatId, UserSession session, CancellationToken ct)
    {
        if (!session.SaveChats || session.ActiveProjectId is null)
        {
            return;
        }
        if (_prompts.BuildChatDocument(userId) is not ChatDocument doc || doc.Messages.Count == 0)
        {
            return;
        }
        try
        {
            await _servers.SaveChatAsync(userId, doc.ToJson(), ct);
            if (session.ChatSaveWarned)
            {
                await setChatSaveWarnedAsync(userId, false, ct);
            }
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            _logger.LogWarning(ex, "Chat save-back to the server failed for user {UserId}", userId);
            if (!session.ChatSaveWarned)
            {
                await setChatSaveWarnedAsync(userId, true, ct);
                await _bot.SendMessage(chatId, Replies.ChatSaveFailed(), cancellationToken: ct);
            }
        }
    }

    // Re-fetches before saving: the ask card sent earlier in the turn may have stored state this
    // copy predates.
    private async Task setChatSaveWarnedAsync(long userId, bool warned, CancellationToken ct)
    {
        UserSession latest = await _store.GetAsync(userId, ct);
        await _store.SaveAsync(latest with { ChatSaveWarned = warned }, ct);
    }

    // Only with chat saving on; best-effort. Returns the number of restored messages.
    public async Task<int> TryRestoreAsync(long userId, UserSession session, CancellationToken ct)
    {
        if (!session.SaveChats || session.ActiveProjectId is null)
        {
            return 0;
        }
        try
        {
            string? json = await _servers.LoadChatAsync(userId, ct);
            if (json is null || ChatDocument.TryParse(json) is not ChatDocument doc || doc.Messages.Count == 0)
            {
                return 0;
            }
            return _prompts.SeedHistory(userId, doc);
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            _logger.LogWarning(ex, "Chat restore from the server failed for user {UserId}", userId);
            return 0;
        }
    }
}
