using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands.Assistant;
using Stencil.TelegramBot.Bot.Telegram.Commands.Results;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Bot.Telegram.Sync;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Projects;

// /projects, /fetch, /create, /save and /sync: the active server project's lifecycle.
public sealed class ProjectCommands
{
    private readonly ISessionStore _store;
    private readonly IServerService _servers;
    private readonly ITelegramBotClient _bot;
    private readonly SyncRegistry _sync;
    private readonly ResultSender _results;
    private readonly ChatPersistence _chats;

    public ProjectCommands(ISessionStore store, IServerService servers, ITelegramBotClient bot,
        SyncRegistry sync, ResultSender results, ChatPersistence chats)
    {
        _store = store;
        _servers = servers;
        _bot = bot;
        _sync = sync;
        _results = results;
        _chats = chats;
    }

    public async Task ProjectsAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        string? url = cmd.Args.Count == 0 ? null : cmd.Args[0];
        IReadOnlyList<ServerProjectInfo> projects = await _servers.ListProjectsAsync(userId, url, ct);
        if (projects.Count == 0)
        {
            await _bot.SendMessage(chatId, Replies.ProjectsText(projects), cancellationToken: ct);
            return;
        }
        await _bot.SendMessage(
            chatId,
            Replies.ProjectsText(projects),
            replyMarkup: Keyboards.ProjectList(projects),
            cancellationToken: ct);
    }

    public async Task FetchAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.ArgumentText.Length == 0)
        {
            IReadOnlyList<ServerProjectInfo> projects = await _servers.ListProjectsAsync(userId, null, ct);
            string text = $"{Replies.ProjectsText(projects)}\n\n{Replies.FetchUsage()}";
            await _bot.SendMessage(
                chatId,
                text,
                replyMarkup: projects.Count == 0 ? null : Keyboards.ProjectList(projects),
                cancellationToken: ct);
            return;
        }
        await openAsync(userId, chatId, cmd.ArgumentText, null, ct);
    }

    // A tapped project row; a server disconnected since the list was sent has no such project.
    public async Task FetchTapAsync(long userId, long chatId, string serverKey, string id, CancellationToken ct)
    {
        string url = (await _store.GetAsync(userId, ct)).Connections.Select(static c => c.Url)
            .FirstOrDefault(u => CallbackTokens.ServerKey(u) == serverKey)
            ?? throw new InvalidOperationException($"Project '{id}' not found");
        await openAsync(userId, chatId, id, url, ct);
    }

    private async Task openAsync(long userId, long chatId, string nameOrId, string? serverUrl, CancellationToken ct)
    {
        UserSession session = await _servers.FetchAsync(userId, nameOrId, serverUrl, ct);
        // §12: with chat saving on, a fetched project brings its persisted chat back (never a model
        // call).
        int restored = await _chats.TryRestoreAsync(userId, session, ct);
        string loaded = Replies.Tag(Replies.Tone.SUCCESS, Replies.ProjectLoaded(session.ActiveProjectName));
        if (restored > 0)
        {
            loaded += "\n" + Replies.ChatRestored(restored);
        }
        await _bot.SendMessage(chatId, loaded, cancellationToken: ct);
        await _results.RenderAndSendAsync(userId, chatId, ct, mutating: false);
    }

    public async Task CreateAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        string? name = cmd.ArgumentText.Length == 0 ? null : cmd.ArgumentText;
        ProjectRecord record = await _servers.CreateProjectAsync(userId, name, null, ct);
        await _bot.SendMessage(
            chatId,
            Replies.Tag(Replies.Tone.SUCCESS, Replies.ProjectCreated(record.Name, record.Id, record.Version)),
            cancellationToken: ct);
    }

    public async Task SaveAsync(long userId, long chatId, CancellationToken ct)
    {
        ProjectRecord record = await _servers.SaveActiveProjectAsync(userId, ct: ct);
        await _bot.SendMessage(
            chatId,
            Replies.Tag(Replies.Tone.SUCCESS, Replies.ProjectSaved(record.Name, record.Version)),
            cancellationToken: ct);
    }

    public async Task SyncAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        bool target = cmd.Args.Count == 0
            ? !session.SyncEnabled
            : cmd.Args[0] is "on" or "true" or "1" or "yes";
        if (target && session.ActiveProjectId is null)
        {
            await _bot.SendMessage(chatId, Replies.SyncNeedsProject(), cancellationToken: ct);
            return;
        }
        await _store.SaveAsync(session with { SyncEnabled = target }, ct);
        if (target)
        {
            _sync.Enable(userId, chatId);
            await _bot.SendMessage(chatId, Replies.SyncOn(), cancellationToken: ct);
        }
        else
        {
            _sync.Disable(userId);
            await _bot.SendMessage(chatId, Replies.SyncOff(), cancellationToken: ct);
        }
    }
}
