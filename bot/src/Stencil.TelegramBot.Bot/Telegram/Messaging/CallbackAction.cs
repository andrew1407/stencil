using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Access;
using Stencil.TelegramBot.Bot.Telegram.Commands;
using Stencil.TelegramBot.Bot.Telegram.Commands.Pictures;

namespace Stencil.TelegramBot.Bot.Telegram.Messaging;

// A tap and the equivalent slash command share one code path (CommandHandlers.DispatchAsync).
public sealed class CallbackAction
{
    // UpdateRouter routes this token AROUND the per-user gate — the turn being stopped is holding
    // it.
    public const string STOP_TOKEN = "stop:prompt";

    private readonly CommandHandlers _handlers;
    private readonly ITelegramBotClient _bot;
    private readonly ISessionStore _store;
    private readonly PromptCancellations _cancellations;
    private readonly AskCardTaps _ask;

    public CallbackAction(
        CommandHandlers handlers,
        ITelegramBotClient bot,
        ISessionStore store,
        PromptCancellations? cancellations = null)
    {
        _handlers = handlers;
        _bot = bot;
        _store = store;
        _cancellations = cancellations ?? new PromptCancellations();
        _ask = new AskCardTaps(handlers, bot, store);
    }

    // The owning user is the tapper; the chat is the message the keyboard is attached to.
    public async Task HandleAsync(CallbackQuery query, CancellationToken ct)
    {
        // Answering only dismisses the spinner; a stale query (past Telegram's ~15 s window)
        // answers 400 and must not fail the tap.
        try
        {
            await _bot.AnswerCallbackQuery(query.Id, cancellationToken: ct);
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
        }
        if (query.Message is null)
        {
            return;
        }
        long userId = query.From.Id;
        long chatId = query.Message.Chat.Id;
        string data = query.Data ?? "";
        if (data == "connect")
        {
            await _bot.SendMessage(chatId, Replies.ConnectUsage(), cancellationToken: ct);
            return;
        }
        if (data == "drawhelp")
        {
            await _bot.SendMessage(chatId, Replies.DrawHelp(), cancellationToken: ct);
            return;
        }
        if (data == "sources")
        {
            await _bot.SendMessage(chatId, Replies.SourcesHelp(), cancellationToken: ct);
            return;
        }
        if (data == "crophelp")
        {
            await _bot.SendMessage(chatId, Replies.CropUsage(), cancellationToken: ct);
            return;
        }
        if (data == "tinthelp")
        {
            await _bot.SendMessage(chatId, Replies.TintHelp(), cancellationToken: ct);
            return;
        }
        // The next plain message is consumed as the name (see UpdateRouter).
        if (data == "name:menu")
        {
            UserSession session = await _store.GetAsync(userId, ct);
            if (!session.HasImage)
            {
                await _bot.SendMessage(
                    chatId,
                    Replies.Tag(Replies.Tone.ERROR, Replies.NoImageToName()),
                    cancellationToken: ct);
                return;
            }
            await _store.SaveAsync(session with { PendingInput = PendingInputs.PROJECT_NAME }, ct);
            string current = session.ActiveProjectName ?? session.ImageLabel ?? Replies.ThisImage();
            await _bot.SendMessage(chatId, Replies.NameAsk(current), cancellationToken: ct);
            return;
        }
        // The next plain message is the description (held locally for an unsaved image, uploaded on
        // /create).
        if (data == "desc:menu")
        {
            UserSession session = await _store.GetAsync(userId, ct);
            if (!session.HasImage)
            {
                await _bot.SendMessage(
                    chatId,
                    Replies.Tag(Replies.Tone.ERROR, Replies.NoImageToDescribe()),
                    cancellationToken: ct);
                return;
            }
            await _store.SaveAsync(session with { PendingInput = PendingInputs.PROJECT_DESCRIPTION }, ct);
            // Echoing the current description doubles as "view it" — the only place it is visible
            // besides /status.
            await _bot.SendMessage(chatId, Replies.DescriptionAsk(session.ActiveProjectDescription), cancellationToken: ct);
            return;
        }
        // Submenu navigation swaps the keyboard in place; the main menu re-reads the session for
        // the project row.
        if (data.StartsWith("m:", StringComparison.Ordinal))
        {
            InlineKeyboardMarkup markup = await submenuAsync(userId, data, ct);
            await _bot.EditMessageReplyMarkup(chatId, query.Message.MessageId, markup, cancellationToken: ct);
            return;
        }
        // The payload is a profile NAME, looked up rather than trusted — a stale card after a
        // config change says so.
        if (data.StartsWith("api:", StringComparison.Ordinal))
        {
            await _handlers.SelectChatApiOrExplainAsync(userId, chatId, data["api:".Length..], ct);
            return;
        }
        // Arrives WHILE the turn runs, so it stays a cancel and one line, sent before the turn's own.
        if (data == STOP_TOKEN)
        {
            if (!await _cancellations.CancelAsync(
                userId, () => _bot.SendMessage(chatId, Replies.PromptStopping(), cancellationToken: ct)))
            {
                await _bot.SendMessage(
                    chatId, Replies.Tag(Replies.Tone.NOTICE, Replies.NothingRunning()), cancellationToken: ct);
            }
            return;
        }
        // The button outlives its message: a prompt since answered (or lost to a restart) says so.
        if (data == "retry:prompt")
        {
            UserSession session = await _store.GetAsync(userId, ct);
            if (session.LastRetryablePrompt is not { Length: > 0 } pending)
            {
                await _bot.SendMessage(chatId, Replies.RetryStale(), cancellationToken: ct);
                return;
            }
            await (session.LastRetryableFromCard
                ? _handlers.AskAnswerAsync(userId, chatId, pending, ct)
                : _handlers.DispatchAsync(userId, chatId, CommandParser.Prompt(pending), ct));
            return;
        }
        // §11: a tap composes the answer, it never applies anything (labels:
        // UserSession.AskOptions).
        if (data.StartsWith("ask:", StringComparison.Ordinal))
        {
            await _ask.HandleAsync(userId, chatId, query, data["ask:".Length..], ct);
            return;
        }
        // §14.5: the tap names a stored reply picture by id, never its bytes.
        if (data.StartsWith(PictureCommands.TOKEN_PREFIX, StringComparison.Ordinal))
        {
            await _handlers.PictureTapAsync(userId, chatId, query.Message.MessageId, data, ct);
            return;
        }
        // The destructive del:confirm falls through to the /delete command below.
        if (data == "del:cancel")
        {
            await _bot.EditMessageText(chatId, query.Message.MessageId, Replies.RemovalCancelled(), cancellationToken: ct);
            return;
        }
        // §10: a declined confirm is a note, never a failed plan; Yes rides the same /chat clear
        // path.
        if (data == "chatclear:cancel")
        {
            await _bot.EditMessageText(chatId, query.Message.MessageId, Replies.ClearChatCanceled(), cancellationToken: ct);
            return;
        }
        if (CallbackTokens.FetchTap(data) is (string serverKey, string id))
        {
            await _handlers.FetchTapAsync(userId, chatId, serverKey, id, ct);
            return;
        }
        await _handlers.DispatchAsync(userId, chatId, CallbackTokens.Map(data), ct);
    }

    // The download, edit and page-fit menus depend on the session's edits.
    private async Task<InlineKeyboardMarkup> submenuAsync(long userId, string data, CancellationToken ct)
    {
        if (data is "m:filter" or "m:draw")
        {
            return data == "m:filter" ? Keyboards.FilterSubmenu() : Keyboards.DrawSubmenu();
        }
        UserSession session = await _store.GetAsync(userId, ct);
        return data switch
        {
            "m:download" => Keyboards.DownloadSubmenu(!session.Edits.IsEmpty),
            "m:edit" => Keyboards.EditSubmenu(session.Edits.PageFit),
            "m:pagefit" => Keyboards.PageFitSubmenu(session.Edits.PageFit, session.Edits.PageAnchor),
            _ => Keyboards.EditMenu(session.ActiveProjectId is not null),
        };
    }
}
