using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Domain.Configuration;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Sources;

// The commands that bring an image in from the web: /url, /sourcesite and /sourceupload. Owned by
// CommandHandlers, which hands in the render-and-send step every command ends with.
public sealed class SourceCommands
{
    private readonly EditingService _editing;
    private readonly ITelegramBotClient _bot;
    private readonly IBotPolicy _options;
    private readonly Func<long, long, CancellationToken, Task> _renderAndSend;

    public SourceCommands(EditingService editing, ITelegramBotClient bot, IBotPolicy options,
        Func<long, long, CancellationToken, Task> renderAndSend)
    {
        _editing = editing;
        _bot = bot;
        _options = options;
        _renderAndSend = renderAndSend;
    }

    public async Task UrlAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.Args.Count == 0)
        {
            await _bot.SendMessage(chatId, Replies.UrlUsage(), cancellationToken: ct);
            return;
        }
        string url = cmd.Args[0];
        await _editing.SetImageFromUrlAsync(userId, url, labelFromUrl(url), ct);
        await _renderAndSend(userId, chatId, ct);
    }

    // Each image comes back as a photo, each video as a document. The URL is SSRF-vetted like /url.
    public async Task SourceSiteAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.Args.Count == 0)
        {
            await _bot.SendMessage(chatId, Replies.SourceSiteUsage(), cancellationToken: ct);
            return;
        }
        string url = cmd.Args[0];
        if (!ScrapeArgs.TryParseSite(url, cmd.Args, out ScrapeRequest request, out string? error))
        {
            await _bot.SendMessage(chatId, $"{error}\n\n{Replies.SourceSiteUsage()}", cancellationToken: ct);
            return;
        }
        // Same trust boundary as /url.
        await RemoteImageUrl.ValidateAsync(url, ct, _options.ResolveTimeout);
        string host = Uri.TryCreate(url, UriKind.Absolute, out Uri? uri) ? uri.Host : url;
        // The notice clears itself once the results land, whether the scrape succeeded or threw.
        ProgressNotice progress = await ProgressNotice.StartAsync(
            _bot, chatId, Replies.Scraping(host), ChatAction.UPLOAD_PHOTO, _options.ProgressTick, ct);
        ScrapeResult result;
        try
        {
            result = await _editing.ScrapeAsync(userId, request, ct);
        }
        finally
        {
            await progress.StopAsync();
        }
        try
        {
            await sendScrapedAsync(chatId, result, ct);
        }
        finally
        {
            _editing.Discard(result);
        }
        await _bot.SendMessage(
            chatId,
            Replies.Tag(Replies.Tone.SUCCESS, Replies.ScrapedFiles(result.Files.Count, host)),
            cancellationToken: ct);
    }

    // The chat analog of the console /source-upload; adopts the still like /url does. SSRF-vetted
    // like /url.
    public async Task SourceUploadAsync(long userId, long chatId, BotCommand cmd, CancellationToken ct)
    {
        if (cmd.Args.Count == 0)
        {
            await _bot.SendMessage(chatId, Replies.SourceUploadUsage(), cancellationToken: ct);
            return;
        }
        string url = cmd.Args[0];
        if (!ScrapeArgs.TryParseUpload(url, cmd.Args, out ScrapeRequest request, out int index, out string? error))
        {
            await _bot.SendMessage(chatId, $"{error}\n\n{Replies.SourceUploadUsage()}", cancellationToken: ct);
            return;
        }
        // Same trust boundary as /url.
        await RemoteImageUrl.ValidateAsync(url, ct, _options.ResolveTimeout);
        string host = Uri.TryCreate(url, UriKind.Absolute, out Uri? uri) ? uri.Host : url;
        ProgressNotice progress = await ProgressNotice.StartAsync(
            _bot, chatId, Replies.Scraping(host), ChatAction.UPLOAD_PHOTO, _options.ProgressTick, ct);
        ScrapeResult result;
        try
        {
            // Count = 1, Group = index isolates the still at that 0-based index (the CLI's paging
            // window).
            result = await _editing.ScrapeAsync(userId, request, ct);
        }
        finally
        {
            await progress.StopAsync();
        }
        try
        {
            if (result.Files.Count == 0)
            {
                await _bot.SendMessage(chatId, $"{Replies.NoImageAtIndex(index)}\n\n{Replies.SourceUploadUsage()}", cancellationToken: ct);
                return;
            }
            // Telegram has no modal, so there's no TTY-style confirmation before replacing the working
            // image. The still is copied in, so the scrape itself is spent.
            await _editing.SetImageFromLocalFileAsync(userId, result.Files[0].Path, labelFromUrl(url), sourceUrl: url, ct: ct);
        }
        finally
        {
            _editing.Discard(result);
        }
        await _renderAndSend(userId, chatId, ct);
    }

    private async Task sendScrapedAsync(long chatId, ScrapeResult result, CancellationToken ct)
    {
        foreach (ScrapedFile file in result.Files)
        {
            string name = Path.GetFileName(file.Path);
            await using FileStream stream = File.OpenRead(file.Path);
            if (file.Width is int w && file.Height is int h)
            {
                InputFile photo = InputFile.FromStream(stream, name);
                await _bot.SendPhoto(chatId, photo, caption: $"{name} — {w}x{h}", cancellationToken: ct);
            }
            else
            {
                InputFile document = InputFile.FromStream(stream, name);
                await _bot.SendDocument(chatId, document, caption: name, cancellationToken: ct);
            }
        }
    }

    private static string labelFromUrl(string url)
    {
        if (Uri.TryCreate(url, UriKind.Absolute, out Uri? uri))
        {
            string name = Path.GetFileName(uri.LocalPath);
            return name.Length > 0 ? name : uri.Host;
        }
        return "image";
    }
}
