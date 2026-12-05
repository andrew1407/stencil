using Microsoft.Extensions.Logging;
using Stencil.TelegramBot.Application.Llm;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Configuration;
using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands.Results;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Script;

// /script and an uploaded .stc: lowered by the CLI, then run through the op-plan route.
public sealed class ScriptCommands
{
    private readonly ISessionStore _store;
    private readonly ITelegramBotClient _bot;
    private readonly IBotPolicy _options;
    private readonly ScriptService _script;
    private readonly ILogger _logger;
    private readonly ResultSender _results;

    public ScriptCommands(ISessionStore store, ITelegramBotClient bot, IBotPolicy options, ScriptService script,
        ILogger logger, ResultSender results)
    {
        _store = store;
        _bot = bot;
        _options = options;
        _script = script;
        _logger = logger;
        _results = results;
    }

    public Task ScriptAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct) =>
        RunScriptAsync(userId, chatId, cmd.ArgumentText, ct);

    // Shared with the .stc document upload, which is the same command in file form.
    public async Task RunScriptAsync(long userId, long chatId, string text, CancellationToken ct)
    {
        if (text.Trim().Length == 0)
        {
            await _bot.SendMessage(chatId, Replies.ScriptUsage(), cancellationToken: ct);
            return;
        }
        UserSession session = await _store.GetAsync(userId, ct);
        if (!session.HasImage && !ScriptStatements.BringsOwnSource(text))
        {
            await _bot.SendMessage(chatId, Replies.ScriptNeedsImage(), cancellationToken: ct);
            return;
        }
        ProgressNotice working = await ProgressNotice.StartAsync(
            _bot, chatId, Replies.ScriptWorking(), ChatAction.TYPING, _options.ProgressTick, ct);
        ScriptOutcome outcome;
        try
        {
            outcome = await _script.RunAsync(userId, text, ct);
        }
        catch (StencilCliException ex)
        {
            if (ex.OperatorDetail is string detail)
            {
                _logger.LogError("Script run failed for user {UserId}: {Detail}", userId, detail);
            }
            await _bot.SendMessage(chatId, Replies.Tag(Replies.Tone.ERROR, ex.Message), cancellationToken: ct);
            return;
        }
        finally
        {
            await working.StopAsync();
        }
        await sendScriptOutcomeAsync(userId, chatId, outcome, ct);
    }

    private async Task sendScriptOutcomeAsync(long userId, long chatId, ScriptOutcome outcome, CancellationToken ct)
    {
        string reply = outcome.Reply;
        if (outcome.Warnings.Count > 0)
        {
            reply += "\n\n" + string.Join("\n",
                outcome.Warnings.Select(w => Replies.Tag(Replies.Tone.WARNING, w)));
        }
        await _bot.SendMessage(chatId, reply, cancellationToken: ct);
        // The SAME render-and-send path every slash command uses, so a synced project auto-uploads.
        if (outcome.Mutated)
        {
            await _results.RenderAndSendAsync(userId, chatId, ct);
        }
        await _results.SendRenderAlbumAsync(chatId, outcome.Renders, ct);
    }
}
