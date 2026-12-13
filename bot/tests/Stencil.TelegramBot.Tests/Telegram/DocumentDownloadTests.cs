using Stencil.TelegramBot.Bot.Telegram;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Api;

namespace Stencil.TelegramBot.Tests.Telegram;

/// <summary>The non-image download cap: a layout <c>.json</c> and a <c>.stencil</c> project are parsed whole, so they stream to disk under <see cref="BotOptions.MaxDocumentBytes"/> rather than riding the 50 MB photo limit into a <c>byte[]</c>.</summary>
public sealed class DocumentDownloadTests : IDisposable
{
    private const long _userId = 55;
    private const long _chatId = 66;
    private const int _megabyte = 1024 * 1024;

    private readonly SizedBotClient _bot = new();
    private readonly HandlerRig _rig;

    public DocumentDownloadTests() =>
        _rig = new HandlerRig("bot-download", _userId, _chatId, new BotOptions { AllowedUsers = new HashSet<long> { _userId } }, bot: _bot);

    public void Dispose() => _rig.Dispose();

    [Fact]
    public void Should_Keep_The_Document_Cap_Far_Tighter_Than_The_Photo_Cap()
    {
        BotOptions options = new();

        Assert.Equal(4L * _megabyte, options.MaxDocumentBytes);
        Assert.True(options.MaxDocumentBytes < options.MaxDownloadBytes);
    }

    // A smaller operator limit still wins — the document cap only ever tightens.
    [Fact]
    public void Should_Let_A_Smaller_Configured_Limit_Win()
    {
        BotOptions options = new() { MaxDownloadBytes = _megabyte };

        Assert.Equal(_megabyte, options.MaxDocumentBytes);
    }

    [Fact]
    public async Task Should_Refuse_An_Oversized_Layout_Json()
    {
        _bot.FileBytes = 5 * _megabyte;
        UpdateRouter router = _rig.Router;

        await router.HandleMessageAsync(documentFrom("layout.json", "/apply"), CancellationToken.None);

        Assert.Contains("too large", _rig.LastText);
        Assert.Contains("4 MB", _rig.LastText); // the document cap, not the 50 MB photo one
        Assert.Equal(0, (await _rig.Store.GetAsync(_userId, CancellationToken.None)).Edits.LineCount);
    }

    [Fact]
    public async Task Should_Refuse_An_Oversized_Project_File()
    {
        _bot.FileBytes = 5 * _megabyte;
        UpdateRouter router = _rig.Router;

        await router.HandleMessageAsync(documentFrom("board.stencil", null), CancellationToken.None);

        Assert.Contains("too large", _rig.LastText);
        Assert.False((await _rig.Store.GetAsync(_userId, CancellationToken.None)).HasImage);
    }

    // The cap streams to disk, so the refused download leaves no partial file behind either.
    [Fact]
    public async Task Should_Leave_No_Temp_File_For_An_Oversized_Document()
    {
        _bot.FileBytes = 5 * _megabyte;
        UpdateRouter router = _rig.Router;
        HashSet<string> before = [.. Directory.GetFiles(Path.GetTempPath(), "stencil-bot-*.json")];

        await router.HandleMessageAsync(documentFrom("layout.json", "/apply"), CancellationToken.None);

        Assert.Empty(Directory.GetFiles(Path.GetTempPath(), "stencil-bot-*.json").Except(before));
    }

    [Fact]
    public async Task Should_Apply_A_Small_Layout_Json()
    {
        _bot.Payload = """{"imageWidth":640,"imageHeight":480,"lines":[{"points":[{"x":1,"y":2},{"x":3,"y":4}]}]}"""u8.ToArray();
        UpdateRouter router = _rig.Router;
        await adopt();

        await router.HandleMessageAsync(documentFrom("layout.json", "/apply"), CancellationToken.None);

        Assert.DoesNotContain(_bot.Requests.OfType<SendMessageRequest>(), m => m.Text.Contains("too large"));
        Assert.True((await _rig.Store.GetAsync(_userId, CancellationToken.None)).Edits.LineCount > 0);
    }

    // Photos are untouched by the tighter cap: one well past it still becomes the working image.
    [Fact]
    public async Task Should_Load_A_Photo_Past_The_Document_Cap()
    {
        _bot.FileBytes = 5 * _megabyte;
        UpdateRouter router = _rig.Router;

        await router.HandleMessageAsync(photoMessage(), CancellationToken.None);

        Assert.DoesNotContain(_bot.Requests.OfType<SendMessageRequest>(), m => m.Text.Contains("too large"));
        Assert.True((await _rig.Store.GetAsync(_userId, CancellationToken.None)).HasImage);
    }

    /// <summary>Give the session a working image, so a layout upload has something to draw on.</summary>
    private async Task adopt()
    {
        long size = _bot.FileBytes;
        _bot.FileBytes = 8;
        await _rig.Router.HandleMessageAsync(photoMessage(), CancellationToken.None);
        _bot.FileBytes = size;
        _bot.ClearRequests();
    }

    private static Message documentFrom(string fileName, string? caption) =>
        new()
        {
            MessageId = 1,
            Chat = new Chat { Id = _chatId },
            From = new User { Id = _userId },
            Caption = caption,
            Document = new Document { FileId = "d1", FileName = fileName },
        };

    private static Message photoMessage() =>
        new()
        {
            MessageId = 2,
            Chat = new Chat { Id = _chatId },
            From = new User { Id = _userId },
            Photo = [new PhotoSize { FileId = "p1" }],
        };

    /// <summary>A bot client whose downloads actually produce bytes, so the caps are exercised.</summary>
    private sealed class SizedBotClient : MockBotClient
    {
        /// <summary>How many bytes a download writes, when <see cref="Payload"/> is unset.</summary>
        public long FileBytes { get; set; } = 8;

        /// <summary>Exact bytes to hand back instead of filler.</summary>
        public byte[]? Payload { get; set; }

        public override async Task DownloadFile(string filePath, Stream destination, CancellationToken cancellationToken = default)
        {
            if (Payload is byte[] payload)
            {
                await destination.WriteAsync(payload, cancellationToken);
                return;
            }
            byte[] chunk = new byte[64 * 1024];
            for (long written = 0; written < FileBytes; written += chunk.Length)
            {
                int count = (int)Math.Min(chunk.Length, FileBytes - written);
                await destination.WriteAsync(chunk.AsMemory(0, count), cancellationToken);
            }
        }
    }
}
