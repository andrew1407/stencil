using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Configuration;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Infrastructure.Links;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands.Results;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Projects;

// /start (and its deep link), /link, /connect, /disconnect and /connections.
public sealed class ConnectionCommands
{
    private readonly ISessionStore _store;
    private readonly IServerService _servers;
    private readonly ITelegramBotClient _bot;
    private readonly IBotPolicy _options;
    private readonly ResultSender _results;

    public ConnectionCommands(ISessionStore store, IServerService servers, ITelegramBotClient bot,
        IBotPolicy options, ResultSender results)
    {
        _store = store;
        _servers = servers;
        _bot = bot;
        _options = options;
        _results = results;
    }

    // A t.me/<bot>?start=<payload> link from the browser/desktop "Open in…" connects and opens the
    // project.
    public async Task StartAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.ArgumentText.Length > 0
            && DeepLinkCodec.TryDecode(cmd.ArgumentText, out string serverUrl, out string projectId))
        {
            await openDeepLinkedProjectAsync(userId, chatId, serverUrl, projectId, ct);
            return;
        }
        await _bot.SendMessage(
            chatId,
            Replies.Welcome(),
            replyMarkup: Keyboards.MainMenu(),
            cancellationToken: ct);
    }

    // Connect tokenless when no connection exists (no token ever rides the link); failures reply
    // with the manual recipe.
    private async Task openDeepLinkedProjectAsync(long userId, long chatId, string serverUrl,
        string projectId, CancellationToken ct)
    {
        try
        {
            UserSession session = await _store.GetAsync(userId, ct);
            if (session.FindConnection(serverUrl) is null)
            {
                await _servers.ConnectAsync(userId, serverUrl, token: null, !_options.TlsInsecure, ct);
            }
            UserSession updated = await _servers.FetchAsync(userId, projectId, serverUrl, ct);
            await _bot.SendMessage(
                chatId,
                Replies.Tag(Replies.Tone.SUCCESS, Replies.SharedProjectLoaded(updated.ActiveProjectName, serverUrl)),
                cancellationToken: ct);
            await _results.RenderAndSendAsync(userId, chatId, ct, mutating: false);
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            await _bot.SendMessage(
                chatId,
                Replies.Tag(Replies.Tone.ERROR, Replies.SharedProjectFailed(ex.Message, serverUrl, projectId)),
                cancellationToken: ct);
        }
    }

    // Server projects only (a link carries a reference, never image bytes), and no token rides it.
    public async Task LinkAsync(long userId, long chatId, CancellationToken ct)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        if (session.ActiveProjectId is null || session.ActiveServerUrl is null)
        {
            await _bot.SendMessage(chatId, Replies.LinkNeedsProject(), cancellationToken: ct);
            return;
        }
        string? url = DesktopLinkBuilder.TryProjectBounceUrl(
            _options.BrowserAppUrl, session.ActiveServerUrl, session.ActiveProjectId,
            session.ActiveProjectVersion);
        if (url is null)
        {
            await _bot.SendMessage(chatId, Replies.DesktopLinkUnusable(), cancellationToken: ct);
            return;
        }
        await _bot.SendMessage(
            chatId,
            Replies.DesktopLink(
                session.ActiveProjectName ?? session.ActiveProjectId, url,
                DesktopLinkBuilder.IsLoopbackBase(_options.BrowserAppUrl)),
            cancellationToken: ct);
    }

    public async Task ConnectAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.Args.Count == 0)
        {
            await _bot.SendMessage(chatId, Replies.ConnectUsage(), cancellationToken: ct);
            return;
        }
        string url = cmd.Args[0];
        string? token = cmd.Args.Count > 1 ? cmd.Args[1] : null;
        bool verifyTls = !_options.TlsInsecure;
        ServerConnectionInfo info = await _servers.ConnectAsync(userId, url, token, verifyTls, ct);
        await _bot.SendMessage(
            chatId,
            Replies.Tag(Replies.Tone.SUCCESS, Replies.Connected(info.Url)),
            replyMarkup: Keyboards.MainMenu(),
            cancellationToken: ct);
    }

    public async Task DisconnectAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        string? url = cmd.Args.Count == 0 ? null : cmd.Args[0];
        bool removed = await _servers.DisconnectAsync(userId, url, ct);
        string text = removed
            ? Replies.Tag(Replies.Tone.SUCCESS, Replies.Disconnected())
            : Replies.Tag(Replies.Tone.NOTICE, Replies.DisconnectNone());
        await _bot.SendMessage(chatId, text, cancellationToken: ct);
    }

    public async Task ConnectionsAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        string filter = cmd.Args.Count == 0 ? "" : cmd.Args[0].ToLowerInvariant();
        if (filter is not ("" or "admin" or "session"))
        {
            await _bot.SendMessage(chatId, Replies.ConnectionsUsage(), cancellationToken: ct);
            return;
        }
        IReadOnlyList<ServerConnectionInfo> connections = await _servers.ConnectionsAsync(userId, ct);
        if (filter.Length > 0)
        {
            bool wantAdmin = filter == "admin";
            connections = connections
                .Where(c => (c.CredentialKind == CredentialKind.ADMIN) == wantAdmin)
                .ToList();
        }
        await _bot.SendMessage(chatId, Replies.ConnectionsText(connections, filter), cancellationToken: ct);
    }
}
