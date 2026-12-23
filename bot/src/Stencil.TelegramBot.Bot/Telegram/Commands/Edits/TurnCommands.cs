using System.Globalization;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands.Results;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Edits;

// The commands that turn the picture: /rotate (quarter turns), /tilt (any angle) and /flip; and /rotateline, one line.
public sealed class TurnCommands
{
    private readonly ITelegramBotClient _bot;
    private readonly EditingService _editing;
    private readonly ResultSender _results;

    public TurnCommands(ITelegramBotClient bot, EditingService editing, ResultSender results)
    {
        _bot = bot;
        _editing = editing;
        _results = results;
    }

    public async Task RotateAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.Args.Count == 0 || !int.TryParse(cmd.Args[0], out int turns))
        {
            await _bot.SendMessage(chatId, Replies.RotateVariants(), cancellationToken: ct);
            return;
        }
        await _editing.RotateAsync(userId, turns, ct);
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    // /tilt <degrees> [x y]: x y are pixels of the picture as shown, the centre when absent.
    public async Task TiltAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (parse(cmd.Args) is not TiltSpec tilt)
        {
            await _bot.SendMessage(chatId, Replies.TiltUsage(), cancellationToken: ct);
            return;
        }
        TiltOutcome outcome = await _editing.TiltAsync(userId, tilt.Degrees, tilt.X, tilt.Y, ct);
        if (outcome.Applied == 0.0)
        {
            await _bot.SendMessage(chatId, Replies.TiltNone(), cancellationToken: ct);
        }
        else if (Math.Abs(outcome.Applied - tilt.Degrees) > 1e-6)
        {
            await _bot.SendMessage(chatId, Replies.TiltStopped(outcome.Applied), cancellationToken: ct);
        }
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    // /rotateline <n> <degrees> [x y]: line 1 is the first drawn, -1 the last; its own centre without x y.
    public async Task RotateLineAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.Args.Count is not (2 or 4) || !int.TryParse(cmd.Args[0], NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out int n)
            || n == 0 || parse([.. cmd.Args.Skip(1)]) is not TiltSpec turn)
        {
            await _bot.SendMessage(chatId, Replies.RotateLineUsage(), cancellationToken: ct);
            return;
        }
        if (await _editing.RotateLineAsync(userId, n, turn.Degrees, turn.X, turn.Y, ct) is not double applied)
        {
            await _bot.SendMessage(chatId, Replies.RotateLineMissing(n), cancellationToken: ct);
            return;
        }
        if (Math.Abs(applied - turn.Degrees) > 1e-6)
        {
            await _bot.SendMessage(chatId, Replies.RotateLineStopped(n, applied), cancellationToken: ct);
        }
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    public async Task FlipAsync(long userId, long chatId, CancellationToken ct)
    {
        await _editing.FlipAsync(userId, ct);
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    // Degrees within ±360, then both pivot coordinates or neither.
    private static TiltSpec? parse(IReadOnlyList<string> args)
    {
        if (args.Count is not (1 or 3) || !tryNumber(args[0], out double degrees) || Math.Abs(degrees) > 360)
        {
            return null;
        }
        if (args.Count == 1)
        {
            return new TiltSpec(degrees);
        }
        return tryNumber(args[1], out double x) && tryNumber(args[2], out double y) ? new TiltSpec(degrees, x, y) : null;
    }

    private static bool tryNumber(string text, out double value) =>
        double.TryParse(text, NumberStyles.Float, CultureInfo.InvariantCulture, out value) && double.IsFinite(value);
}
