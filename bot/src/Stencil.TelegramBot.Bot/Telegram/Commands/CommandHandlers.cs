using Microsoft.Extensions.Logging;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Application.Llm;
using Stencil.TelegramBot.Application.Llm.Pictures;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Configuration;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Infrastructure.Links;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Access;
using Stencil.TelegramBot.Bot.Telegram.Sync;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Bot.Telegram.Commands.Assistant;
using Stencil.TelegramBot.Bot.Telegram.Commands.Draw;
using Stencil.TelegramBot.Bot.Telegram.Commands.Edits;
using Stencil.TelegramBot.Bot.Telegram.Commands.Exports;
using Stencil.TelegramBot.Bot.Telegram.Commands.PageFit;
using Stencil.TelegramBot.Bot.Telegram.Commands.Pictures;
using Stencil.TelegramBot.Bot.Telegram.Commands.Projects;
using Stencil.TelegramBot.Bot.Telegram.Commands.Results;
using Stencil.TelegramBot.Bot.Telegram.Commands.Script;
using Stencil.TelegramBot.Bot.Telegram.Commands.Sources;

namespace Stencil.TelegramBot.Bot.Telegram.Commands;

// The command mediator: a verb is routed to the feature object that owns it, each folding through
// the same Application services the callback buttons use.
public sealed class CommandHandlers
{
    private readonly ISessionStore _store;
    private readonly ITelegramBotClient _bot;
    private readonly ResultSender _results;
    private readonly PromptCommands _prompt;
    private readonly ChatCommands _chat;
    private readonly ConnectionCommands _connections;
    private readonly ProjectCommands _projects;
    private readonly ProjectMetaCommands _meta;
    private readonly DrawCommands _draw;
    private readonly EditCommands _edits;
    private readonly TurnCommands _turns;
    private readonly HistoryCommands _history;
    private readonly PageFitCommands _pageFit;
    private readonly ScriptCommands _script;
    private readonly ExportCommands _exports;
    private readonly SourceCommands _sources;
    private readonly PictureCommands _pictures;

    public CommandHandlers(
        EditingService editing,
        IServerService servers,
        ISessionStore store,
        ITelegramBotClient bot,
        IBotPolicy options,
        SyncRegistry sync,
        LayoutFetcher layoutFetcher,
        PromptService prompts,
        ScriptService script,
        LlmAttachmentLoader attachments,
        PromptCancellations cancellations,
        ILogger<CommandHandlers> logger)
    {
        _store = store;
        _bot = bot;
        _results = new ResultSender(editing, servers, store, bot, logger);
        ChatPersistence chats = new(store, prompts, servers, bot, logger);
        _pictures = new PictureCommands(new PictureService(editing, servers, store), bot, _results, logger);
        _prompt = new PromptCommands(store, bot, options, prompts, attachments, cancellations, logger, _results, chats, _pictures);
        _chat = new ChatCommands(options, store, bot, prompts, servers, logger);
        _connections = new ConnectionCommands(store, servers, bot, options, _results);
        _projects = new ProjectCommands(store, servers, bot, sync, _results, chats);
        _meta = new ProjectMetaCommands(store, servers, bot, sync);
        _draw = new DrawCommands(store, bot, editing, _results);
        _edits = new EditCommands(store, bot, editing, options, layoutFetcher, _results);
        _turns = new TurnCommands(bot, editing, _results);
        _history = new HistoryCommands(store, bot, editing, prompts, _results);
        _pageFit = new PageFitCommands(store, bot, editing);
        _script = new ScriptCommands(store, bot, options, script, logger, _results);
        _exports = new ExportCommands(store, bot, editing);
        _sources = new SourceCommands(editing, bot, options, (u, c, ct) => RenderAndSendAsync(u, c, ct));
    }

    // Aliases live in botCommands.json (BotCommands.Canonical); a verb with no arm falls back to a
    // /help hint.
    private static readonly Dictionary<string, Route> _routes = new(StringComparer.Ordinal)
    {
        ["start"] = (h, u, c, cmd, ct) => h._connections.StartAsync(u, c, cmd, ct),
        ["help"] = (h, u, c, cmd, ct) => h.helpAsync(c, ct),
        ["prompt"] = (h, u, c, cmd, ct) => h._prompt.PromptAsync(u, c, cmd, ct),
        ["script"] = (h, u, c, cmd, ct) => h._script.ScriptAsync(u, c, cmd, ct),
        ["chat"] = (h, u, c, cmd, ct) => h._chat.ChatAsync(u, c, cmd, ct),
        ["chatapi"] = (h, u, c, cmd, ct) => h._chat.ChatApiAsync(u, c, cmd, ct),
        ["connect"] = (h, u, c, cmd, ct) => h._connections.ConnectAsync(u, c, cmd, ct),
        ["disconnect"] = (h, u, c, cmd, ct) => h._connections.DisconnectAsync(u, c, cmd, ct),
        ["connections"] = (h, u, c, cmd, ct) => h._connections.ConnectionsAsync(u, c, cmd, ct),
        ["projects"] = (h, u, c, cmd, ct) => h._projects.ProjectsAsync(u, c, cmd, ct),
        ["fetch"] = (h, u, c, cmd, ct) => h._projects.FetchAsync(u, c, cmd, ct),
        ["create"] = (h, u, c, cmd, ct) => h._projects.CreateAsync(u, c, cmd, ct),
        ["save"] = (h, u, c, cmd, ct) => h._projects.SaveAsync(u, c, ct),
        ["sync"] = (h, u, c, cmd, ct) => h._projects.SyncAsync(u, c, cmd, ct),
        ["link"] = (h, u, c, cmd, ct) => h._connections.LinkAsync(u, c, ct),
        ["projectcolor"] = (h, u, c, cmd, ct) => h._meta.ProjectColorAsync(u, c, cmd, ct),
        ["projectname"] = (h, u, c, cmd, ct) => h._meta.ProjectNameAsync(u, c, cmd, ct),
        ["projectdescription"] = (h, u, c, cmd, ct) => h._meta.ProjectDescriptionAsync(u, c, cmd, ct),
        ["blankcolor"] = (h, u, c, cmd, ct) => h._meta.BlankColorAsync(u, c, cmd, ct),
        ["expire"] = (h, u, c, cmd, ct) => h._meta.ExpireAsync(u, c, cmd, ct),
        ["delete"] = (h, u, c, cmd, ct) => h._meta.DeleteProjectAsync(u, c, cmd, ct),
        ["blank"] = (h, u, c, cmd, ct) => h._edits.BlankAsync(u, c, cmd, ct),
        ["format"] = (h, u, c, cmd, ct) => h._edits.FormatAsync(u, c, cmd, ct),
        ["pagefit"] = (h, u, c, cmd, ct) => h._pageFit.PageFitAsync(u, c, cmd, ct),
        ["url"] = (h, u, c, cmd, ct) => h._sources.UrlAsync(u, c, cmd, ct),
        ["sourcesite"] = (h, u, c, cmd, ct) => h._sources.SourceSiteAsync(u, c, cmd, ct),
        ["sourceupload"] = (h, u, c, cmd, ct) => h._sources.SourceUploadAsync(u, c, cmd, ct),
        ["frame"] = (h, u, c, cmd, ct) => h._edits.FrameAsync(u, c, cmd, ct),
        ["crop"] = (h, u, c, cmd, ct) => h._edits.CropAsync(u, c, cmd, ct),
        ["rotate"] = (h, u, c, cmd, ct) => h._turns.RotateAsync(u, c, cmd, ct),
        ["tilt"] = (h, u, c, cmd, ct) => h._turns.TiltAsync(u, c, cmd, ct),
        ["rotateline"] = (h, u, c, cmd, ct) => h._turns.RotateLineAsync(u, c, cmd, ct),
        ["flip"] = (h, u, c, _, ct) => h._turns.FlipAsync(u, c, ct),
        ["filter"] = (h, u, c, cmd, ct) => h._edits.FilterAsync(u, c, cmd, ct),
        ["draw"] = (h, u, c, cmd, ct) => h._draw.DrawAsync(u, c, cmd, ct),
        ["line"] = (h, u, c, cmd, ct) => h._draw.DrawShapeAsync(u, c, "line", cmd.Args, ct),
        ["rect"] = (h, u, c, cmd, ct) => h._draw.DrawShapeAsync(u, c, "rect", cmd.Args, ct),
        ["poly"] = (h, u, c, cmd, ct) => h._draw.DrawShapeAsync(u, c, "poly", cmd.Args, ct),
        ["color"] = (h, u, c, cmd, ct) => h._draw.PenColorAsync(u, c, cmd, ct),
        ["thickness"] = (h, u, c, cmd, ct) => h._draw.PenThicknessAsync(u, c, cmd, ct),
        ["points"] = (h, u, c, cmd, ct) => h._draw.PenPointsAsync(u, c, cmd, ct),
        ["style"] = (h, u, c, cmd, ct) => h._draw.PenStyleAsync(u, c, cmd, ct),
        ["fill"] = (h, u, c, cmd, ct) => h._draw.PenFillAsync(u, c, cmd, ct),
        ["pen"] = (h, u, c, cmd, ct) => h._draw.PenAsync(u, c, ct),
        ["undo"] = (h, u, c, cmd, ct) => h._history.UndoAsync(u, c, ct),
        ["redo"] = (h, u, c, cmd, ct) => h._history.RedoAsync(u, c, ct),
        ["undoline"] = (h, u, c, cmd, ct) => h._history.UndoLineAsync(u, c, ct),
        ["clearlines"] = (h, u, c, cmd, ct) => h._history.ClearLinesAsync(u, c, ct),
        ["reset"] = (h, u, c, cmd, ct) => h._history.ResetAsync(u, c, ct),
        ["drop"] = (h, u, c, cmd, ct) => h._history.DropAsync(u, c, ct),
        ["image"] = (h, u, c, cmd, ct) => h._history.ImageAsync(u, c, ct),
        ["layout"] = (h, u, c, cmd, ct) => h._edits.LayoutAsync(u, c, cmd, ct),
        ["json"] = (h, u, c, cmd, ct) => h._exports.JsonAsync(u, c, ct),
        ["project"] = (h, u, c, cmd, ct) => h._exports.ProjectAsync(u, c, ct),
        ["status"] = (h, u, c, cmd, ct) => h.statusAsync(u, c, ct),
        ["cancel"] = (h, u, c, cmd, ct) => h.cancelAsync(c, ct),
    };

    private delegate Task Route(CommandHandlers handlers, long userId, long chatId, BotCommand cmd, CancellationToken ct);

    // The drift test's view of the table.
    public static IReadOnlyCollection<string> HandledVerbs => _routes.Keys;

    public Task DispatchAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct) =>
        _routes.TryGetValue(BotCommands.Canonical(cmd.Verb), out Route? route)
            ? route(this, userId, chatId, cmd, ct)
            : unknownAsync(chatId, ct);

    // Shared by the mutating commands and by UpdateRouter after a fresh upload or layout apply.
    public Task RenderAndSendAsync(long userId, long chatId, CancellationToken ct, bool mutating = true) =>
        _results.RenderAndSendAsync(userId, chatId, ct, mutating);

    public IDisposable BeginRenderCapture(long userId, List<PromptRender> captured) =>
        _results.BeginRenderCapture(userId, captured);

    public Task SendRenderAlbumAsync(long chatId, IReadOnlyList<PromptRender> renders, CancellationToken ct) =>
        _results.SendRenderAlbumAsync(chatId, renders, ct);

    public Task RunScriptAsync(long userId, long chatId, string text, CancellationToken ct) =>
        _script.RunScriptAsync(userId, chatId, text, ct);

    // A tapped ask card's answer (or a retry of one): a prompt whose text the user did not type.
    public Task AskAnswerAsync(long userId, long chatId, string answer, CancellationToken ct) =>
        _prompt.PromptAsync(userId, chatId, CommandParser.Prompt(answer), ct, fromCard: true);

    public Task FetchTapAsync(long userId, long chatId, string serverKey, string id, CancellationToken ct) =>
        _projects.FetchTapAsync(userId, chatId, serverKey, id, ct);

    public Task PictureTapAsync(long userId, long chatId, int messageId, string data, CancellationToken ct) =>
        _pictures.HandleTapAsync(userId, chatId, messageId, data, ct);

    public Task SelectChatApiOrExplainAsync(long userId, long chatId, string name, CancellationToken ct) =>
        _chat.SelectChatApiOrExplainAsync(userId, chatId, name, ct);

    private Task helpAsync(long chatId, CancellationToken ct) =>
        _bot.SendMessage(chatId, Replies.HelpText(), replyMarkup: Keyboards.MainMenu(), cancellationToken: ct);

    private async Task statusAsync(long userId, long chatId, CancellationToken ct)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        await _bot.SendMessage(
            chatId,
            Replies.StatusText(session),
            replyMarkup: Keyboards.StatusMenu(session.ActiveProjectId is not null),
            cancellationToken: ct);
    }

    private Task cancelAsync(long chatId, CancellationToken ct) =>
        _bot.SendMessage(chatId, Replies.Cancelled(), cancellationToken: ct);

    private Task unknownAsync(long chatId, CancellationToken ct) =>
        _bot.SendMessage(chatId, Replies.UnknownCommand(), cancellationToken: ct);
}
