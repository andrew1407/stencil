using System.Globalization;
using System.Text;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Configuration;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Infrastructure.Links;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands.Results;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Edits;

// The commands that change the picture: /layout, /blank, /format, /crop, /frame, /rotate, /flip,
// /filter.
public sealed class EditCommands
{
    private readonly ISessionStore _store;
    private readonly ITelegramBotClient _bot;
    private readonly EditingService _editing;
    private readonly IBotPolicy _options;
    private readonly LayoutFetcher _layoutFetcher;
    private readonly ResultSender _results;

    public EditCommands(ISessionStore store, ITelegramBotClient bot, EditingService editing, IBotPolicy options,
        LayoutFetcher layoutFetcher, ResultSender results)
    {
        _store = store;
        _bot = bot;
        _editing = editing;
        _options = options;
        _layoutFetcher = layoutFetcher;
        _results = results;
    }

    // The command-line sibling of uploading a .json document; URLs are SSRF-vetted like /url.
    public async Task LayoutAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.ArgumentText.Length == 0)
        {
            await _bot.SendMessage(chatId, Replies.LayoutUsage(), cancellationToken: ct);
            return;
        }
        UserSession session = await _store.GetAsync(userId, ct);
        if (!session.HasImage)
        {
            await _bot.SendMessage(chatId, Replies.LayoutCommandNeedsImage(), cancellationToken: ct);
            return;
        }
        // A leading `combine` keeps the lines already drawn (the editors' Combine choice).
        bool combine = cmd.Args.Count > 1 && cmd.Args[0].Equals("combine", StringComparison.OrdinalIgnoreCase);
        IReadOnlyList<string> args = combine ? [.. cmd.Args.Skip(1)] : cmd.Args;
        string argumentText = combine
            ? cmd.ArgumentText[cmd.ArgumentText.IndexOf(args[0], StringComparison.Ordinal)..]
            : cmd.ArgumentText;
        byte[] bytes;
        bool isUrl = args.Count == 1
            && Uri.TryCreate(args[0], UriKind.Absolute, out Uri? uri)
            && uri.Scheme is "http" or "https";
        if (isUrl)
        {
            // Same guard as /url: reject loopback/private/metadata hosts before fetching.
            await RemoteImageUrl.ValidateAsync(args[0], ct, _options.ResolveTimeout);
            byte[]? fetched = await _layoutFetcher.FetchAsync(args[0], ct);
            if (fetched is null)
            {
                await _bot.SendMessage(chatId, Replies.LayoutFetchFailed(), cancellationToken: ct);
                return;
            }
            bytes = fetched;
        }
        else
        {
            bytes = Encoding.UTF8.GetBytes(argumentText);
        }
        StencilLayout? layout = StencilLayoutParser.Parse(bytes);
        if (layout is null)
        {
            await _bot.SendMessage(chatId, Replies.LayoutInvalid(), cancellationToken: ct);
            return;
        }
        await _editing.ApplyLayoutAsync(userId, layout, combine, ct);
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    public async Task BlankAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        string? page = null;
        int? width = null;
        int? height = null;
        string? color = null;
        IReadOnlyList<string> args = cmd.Args;
        // An optional leading named page format (case-insensitive), e.g. /blank b5 pink.
        if (args.Count >= 1 && PageFormats.TryGet(args[0], out string canonical, out _, out _))
        {
            page = canonical;
            args = args.Skip(1).ToList();
        }
        if (args.Count >= 2 && int.TryParse(args[0], out int w) && int.TryParse(args[1], out int h))
        {
            width = w;
            height = h;
            if (args.Count >= 3)
            {
                color = args[2];
            }
        }
        else if (args.Count >= 1 && !int.TryParse(args[0], out _))
        {
            color = args[0];
        }
        // A format plus explicit dims is rejected by CliArgvBuilder (mutually exclusive).
        BlankSpec spec = new(width, height, color, page);
        await _editing.BlankAsync(userId, spec, ct);
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    public async Task FormatAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.Args.Count == 0)
        {
            await _bot.SendMessage(chatId, Replies.PageFormatList(), cancellationToken: ct);
            return;
        }
        string first = cmd.Args[0];
        if (first.Equals("custom", StringComparison.OrdinalIgnoreCase))
        {
            if (cmd.Args.Count < 3
                || !tryParseDimCm(cmd.Args[1], out double w)
                || !tryParseDimCm(cmd.Args[2], out double h)
                || w <= 0 || h <= 0)
            {
                await _bot.SendMessage(chatId, Replies.FormatCustomUsage(), cancellationToken: ct);
                return;
            }
            await _editing.SetPageFormatAsync(userId, "custom", w, h, ct);
            await _bot.SendMessage(chatId, Replies.FormatCustomSet(PageFormats.Cm(w), PageFormats.Cm(h)), cancellationToken: ct);
            return;
        }
        if (!PageFormats.TryGet(first, out string name, out double wcm, out double hcm))
        {
            await _bot.SendMessage(chatId, Replies.FormatUnknown(first), cancellationToken: ct);
            return;
        }
        await _editing.SetPageFormatAsync(userId, name, null, null, ct);
        await _bot.SendMessage(chatId, Replies.FormatSet(name, PageFormats.Cm(wcm), PageFormats.Cm(hcm)), cancellationToken: ct);
    }

    // 21/2, 5in, 148mm; any other number double.Parse took before is still cm.
    private static bool tryParseDimCm(string arg, out double cm) =>
        LengthNumber.TryParseCm(arg, out cm)
        || (double.TryParse(arg, NumberStyles.Float, CultureInfo.InvariantCulture, out cm) && double.IsFinite(cm));

    public async Task CropAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        string spec = cmd.ArgumentText;
        bool landscape = false;
        if (cmd.Args.Count > 0 && string.Equals(cmd.Args[^1], "landscape", StringComparison.OrdinalIgnoreCase))
        {
            landscape = true;
            int idx = spec.LastIndexOf(cmd.Args[^1], StringComparison.OrdinalIgnoreCase);
            spec = idx >= 0 ? spec[..idx].TrimEnd() : spec;
        }
        UserSession session = await _store.GetAsync(userId, ct);
        // core refuses an edge outside the image; storing it would fail every later render.
        if (spec.Length == 0 || (session.HasImage
            && CropSpecResolver.Resolve(spec, session.OriginalWidth, session.OriginalHeight, landscape) is null))
        {
            await _bot.SendMessage(chatId, Replies.CropUsage(), cancellationToken: ct);
            return;
        }
        await _editing.SetCropAsync(userId, spec, landscape, ct);
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    public async Task FrameAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        int frame = 0;
        if (cmd.Args.Count >= 1 && int.TryParse(cmd.Args[0], out int n))
        {
            frame = n;
        }
        await _editing.ExtractFrameAsync(userId, frame, ct);
        await _results.RenderAndSendAsync(userId, chatId, ct);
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

    public async Task FlipAsync(long userId, long chatId, CancellationToken ct)
    {
        await _editing.FlipAsync(userId, ct);
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }

    public async Task FilterAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.ArgumentText.Length == 0)
        {
            await _bot.SendMessage(chatId, Replies.FilterVariants(), replyMarkup: Keyboards.FilterSubmenu(), cancellationToken: ct);
            return;
        }
        // The CLI refuses any other value at render time, after it was stored: checked first.
        if (!(cmd.ArgumentText.ToLowerInvariant() is "bw" or "sepia" or "invert" or "contour" or "none"
            || ColorSpec.IsValid(cmd.ArgumentText)))
        {
            await _bot.SendMessage(chatId, Replies.FilterVariants(), replyMarkup: Keyboards.FilterSubmenu(), cancellationToken: ct);
            return;
        }
        await _editing.SetFilterAsync(userId, cmd.ArgumentText, ct);
        await _results.RenderAndSendAsync(userId, chatId, ct);
    }
}
