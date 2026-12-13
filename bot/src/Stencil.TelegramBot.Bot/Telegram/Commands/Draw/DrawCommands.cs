using System.Globalization;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Application.Llm.Plan;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands.Results;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Draw;

// /draw and its /line, /rect, /poly shorthands, and the pen: /color, /thickness, /points, /style,
// /fill, /pen.
public sealed class DrawCommands
{
    private readonly ISessionStore _store;
    private readonly ITelegramBotClient _bot;
    private readonly EditingService _editing;
    private readonly ResultSender _results;

    public DrawCommands(ISessionStore store, ITelegramBotClient bot, EditingService editing, ResultSender results)
    {
        _store = store;
        _bot = bot;
        _editing = editing;
        _results = results;
    }

    public async Task DrawAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.Args.Count == 0)
        {
            await _bot.SendMessage(chatId, Replies.DrawHelp(), cancellationToken: ct);
            return;
        }
        string shape = cmd.Args[0];
        IReadOnlyList<string> pointTokens = cmd.Args.Skip(1).ToList();
        await DrawShapeAsync(userId, chatId, shape, pointTokens, ct);
    }

    public async Task DrawShapeAsync(long userId, long chatId, string shape, IReadOnlyList<string> pointTokens, CancellationToken ct)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        if (!session.HasImage)
        {
            await _bot.SendMessage(chatId, Replies.DrawNeedsImage(), cancellationToken: ct);
            return;
        }
        string kind = shape.ToLowerInvariant();
        bool closed = kind is "rect" or "rectangle" or "poly" or "polygon";
        // The frame the stored lines live in, as a script's or a plan's do: the picture after its
        // crop and turns, so 50% is the middle of what the chat shows.
        PlanFrameMapper frame = PlanFrameMapper.ForSession(session);
        if (!DrawArguments.TryParsePoints(pointTokens, frame.Width, frame.Height, out List<LayoutPoint> points, out string? error))
        {
            await _bot.SendMessage(chatId, $"{error}\n\n{Replies.DrawHelp()}", cancellationToken: ct);
            return;
        }
        IReadOnlyList<LayoutPoint> shapePoints = points;
        if (kind is "rect" or "rectangle")
        {
            if (points.Count != 2)
            {
                await _bot.SendMessage(chatId, Replies.DrawRectPoints(), cancellationToken: ct);
                return;
            }
            shapePoints = DrawArguments.Rectangle(points[0], points[1]);
        }
        else if (kind is "poly" or "polygon")
        {
            if (points.Count < 3)
            {
                await _bot.SendMessage(chatId, Replies.DrawPolygonPoints(), cancellationToken: ct);
                return;
            }
        }
        else if (kind is "line" or "polyline")
        {
            if (points.Count < 2)
            {
                await _bot.SendMessage(chatId, Replies.DrawLinePoints(), cancellationToken: ct);
                return;
            }
        }
        else
        {
            await _bot.SendMessage(chatId, Replies.DrawHelp(), cancellationToken: ct);
            return;
        }
        await _editing.AddLineAsync(userId, shapePoints, closed, ct);
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    public async Task PenColorAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.Args.Count == 0)
        {
            await _bot.SendMessage(chatId, Replies.PenColorUsage(), cancellationToken: ct);
            return;
        }
        await _editing.ConfigurePenAsync(userId, color: cmd.Args[0], thickness: null, pointSize: null, style: null, fill: null, ct);
        await _bot.SendMessage(chatId, Replies.PenColorSet(cmd.Args[0]), cancellationToken: ct);
    }

    public async Task PenThicknessAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (!tryParseNonNegative(cmd.Args, out double value))
        {
            await _bot.SendMessage(chatId, Replies.PenThicknessUsage(), cancellationToken: ct);
            return;
        }
        await _editing.ConfigurePenAsync(userId, color: null, thickness: value, pointSize: null, style: null, fill: null, ct);
        await _bot.SendMessage(chatId, Replies.PenThicknessSet(value), cancellationToken: ct);
    }

    public async Task PenPointsAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (!tryParseNonNegative(cmd.Args, out double value))
        {
            await _bot.SendMessage(chatId, Replies.PenPointsUsage(), cancellationToken: ct);
            return;
        }
        await _editing.ConfigurePenAsync(userId, color: null, thickness: null, pointSize: value, style: null, fill: null, ct);
        await _bot.SendMessage(chatId, Replies.PenPointsSet(value), cancellationToken: ct);
    }

    private static bool tryParseNonNegative(IReadOnlyList<string> args, out double value)
    {
        value = 0;
        return args.Count > 0
            && double.TryParse(args[0], NumberStyles.Float, CultureInfo.InvariantCulture, out value)
            && double.IsFinite(value) && value >= 0;
    }

    public async Task PenStyleAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        string style = cmd.Args.Count == 0 ? "" : cmd.Args[0].ToLowerInvariant();
        if (style is not ("solid" or "dashed" or "dotted"))
        {
            await _bot.SendMessage(chatId, Replies.PenStyleUsage(), cancellationToken: ct);
            return;
        }
        await _editing.ConfigurePenAsync(userId, color: null, thickness: null, pointSize: null, style: style, fill: null, ct);
        await _bot.SendMessage(chatId, Replies.PenStyleSet(style), cancellationToken: ct);
    }

    public async Task PenFillAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.Args.Count == 0)
        {
            await _bot.SendMessage(chatId, Replies.PenFillUsage(), cancellationToken: ct);
            return;
        }
        string fill = cmd.Args[0];
        bool clear = fill.Equals("none", StringComparison.OrdinalIgnoreCase)
            || fill.Equals("clear", StringComparison.OrdinalIgnoreCase)
            || fill.Equals("transparent", StringComparison.OrdinalIgnoreCase);
        await _editing.ConfigurePenAsync(userId, color: null, thickness: null, pointSize: null, style: null, fill: clear ? "none" : fill, ct);
        await _bot.SendMessage(
            chatId,
            Replies.PenFillSet(clear ? null : fill),
            cancellationToken: ct);
    }

    public async Task PenAsync(long userId, long chatId, CancellationToken ct)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        await _bot.SendMessage(chatId, Replies.PenText(session.Edits.Pen), cancellationToken: ct);
    }
}
