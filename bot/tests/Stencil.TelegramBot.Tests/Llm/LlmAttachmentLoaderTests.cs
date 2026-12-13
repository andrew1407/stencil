using Stencil.TelegramBot.Application.Llm;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Tests.Llm;

/// <summary>The §7 attachment decisions with the ffmpeg seam mocked: images already ≤ 1568 px on the long edge attach their original bytes, oversized or header-unreadable ones become <c>image/png</c>, a failed downscale degrades to the original, and a non-image path yields null.</summary>
public sealed class LlmAttachmentLoaderTests : IDisposable
{
    private readonly string _dir;
    private readonly MockImageDownscaler _downscaler = new();
    private readonly LlmAttachmentLoader _loader;

    public LlmAttachmentLoaderTests()
    {
        _dir = TempDirs.New("bot-attach");
        Directory.CreateDirectory(_dir);
        _loader = new LlmAttachmentLoader(_downscaler);
    }

    public void Dispose()
    {
        TempDirs.Delete(_dir);
    }

    private string write(string name, byte[] bytes)
    {
        string path = Path.Combine(_dir, name);
        File.WriteAllBytes(path, bytes);
        return path;
    }

    [Fact]
    public async Task Should_Yield_Null_When_Nothing_Is_Attachable()
    {
        Assert.Null(await _loader.LoadAsync(null));
        Assert.Null(await _loader.LoadAsync(Path.Combine(_dir, "missing.png")));
        // A format outside the contract's accepted set is never attached.
        Assert.Null(await _loader.LoadAsync(write("image.bmp", [1, 2, 3])));
        Assert.Empty(_downscaler.Calls);
    }

    [Fact]
    public async Task Should_Attach_The_Original_Bytes_Without_Downscaling_For_A_Small_Image()
    {
        byte[] bytes = ImageDimensionReaderTests.Png(1568, 480);
        string path = write("small.png", bytes);

        LlmImage? image = await _loader.LoadAsync(path);

        Assert.Equal("image/png", image!.MediaType);
        Assert.Equal(Convert.ToBase64String(bytes), image.Base64Data);
        Assert.Empty(_downscaler.Calls); // exactly at the bound — no ffmpeg run
    }

    [Fact]
    public async Task Should_Keep_Its_Own_Media_Type_For_A_Small_Webp()
    {
        byte[] bytes = ImageDimensionReaderTests.WebpLossy(800, 600);
        LlmImage? image = await _loader.LoadAsync(write("small.webp", bytes));

        Assert.Equal("image/webp", image!.MediaType);
        Assert.Empty(_downscaler.Calls);
    }

    [Fact]
    public async Task Should_Downscale_An_Oversized_Image_To_Png()
    {
        _downscaler.Result = [9, 9, 9];
        string path = write("big.jpg", ImageDimensionReaderTests.Jpeg(4000, 500));

        LlmImage? image = await _loader.LoadAsync(path);

        (string calledPath, int maxLongEdge) = Assert.Single(_downscaler.Calls);
        Assert.Equal(path, calledPath);
        Assert.Equal(LlmImage.MAX_LONG_EDGE_PIXELS, maxLongEdge); // the contract's 1568
        Assert.Equal(1568, maxLongEdge);
        Assert.Equal("image/png", image!.MediaType); // re-encoded, whatever the source was
        Assert.Equal(Convert.ToBase64String(new byte[] { 9, 9, 9 }), image.Base64Data);
    }

    [Fact]
    public async Task Should_Fall_Back_To_The_Original_Bytes_On_A_Failed_Downscale()
    {
        _downscaler.Result = null; // ffmpeg unavailable / failed
        byte[] bytes = ImageDimensionReaderTests.Jpeg(4000, 3000);
        string path = write("big.jpg", bytes);

        LlmImage? image = await _loader.LoadAsync(path);

        Assert.Single(_downscaler.Calls);
        Assert.Equal("image/jpeg", image!.MediaType); // original type, original bytes
        Assert.Equal(Convert.ToBase64String(bytes), image.Base64Data);
    }

    [Fact]
    public async Task Should_Memoize_An_Unchanged_File_Across_Loads()
    {
        _downscaler.Result = [9, 9, 9];
        string path = write("big.jpg", ImageDimensionReaderTests.Jpeg(4000, 500));

        LlmImage? first = await _loader.LoadAsync(path);
        LlmImage? second = await _loader.LoadAsync(path);

        // Chat mode re-attaches the working image every turn — one ffmpeg run, not two.
        Assert.Single(_downscaler.Calls);
        Assert.Same(first, second);
    }

    [Fact]
    public async Task Should_Invalidate_The_Memoized_Attachment_For_A_Rewritten_File()
    {
        _downscaler.Result = [9, 9, 9];
        string path = write("big.jpg", ImageDimensionReaderTests.Jpeg(4000, 500));
        await _loader.LoadAsync(path);

        // New content (different length ⇒ different key) — the attachment is rebuilt.
        File.WriteAllBytes(path, [.. ImageDimensionReaderTests.Jpeg(4000, 500), 0]);
        await _loader.LoadAsync(path);

        Assert.Equal(2, _downscaler.Calls.Count);
    }

    // The fallback used to send the original at any size, bounded only by the 50 MB download
    // cap. Past the cli/mcp threshold the turn goes text-only instead.
    [Fact]
    public async Task Should_Skip_Not_Send_Whole_An_Oversized_Image_That_Cannot_Be_Scaled()
    {
        _downscaler.Result = null;   // no ffmpeg
        byte[] header = ImageDimensionReaderTests.Jpeg(4000, 3000);
        byte[] bytes = new byte[9 * 1024 * 1024];
        header.CopyTo(bytes, 0);

        Assert.Null(await _loader.LoadAsync(write("huge.jpg", bytes)));
        Assert.Single(_downscaler.Calls);   // the scaler was tried first
    }

    /// <summary>The byte ceiling holds whatever the header says: a small frame with megabytes behind it is re-encoded or skipped, never sent whole.</summary>
    [Fact]
    public async Task Should_Never_Send_Whole_A_Small_Framed_Image_Past_The_Byte_Ceiling()
    {
        byte[] heavy = [.. ImageDimensionReaderTests.Png(640, 480), .. new byte[8 * 1024 * 1024 + 1]];
        string path = write("heavy.png", heavy);

        Assert.Null(await _loader.LoadAsync(path));
        Assert.Single(_downscaler.Calls);

        _downscaler.Result = [7, 7];
        LlmImage? image = await _loader.LoadAsync(path);
        Assert.Equal(Convert.ToBase64String(new byte[] { 7, 7 }), image!.Base64Data);
    }

    [Fact]
    public async Task Should_Still_Attach_An_Oversized_Image_That_Scales_Down()
    {
        _downscaler.Result = [1, 2, 3];
        byte[] header = ImageDimensionReaderTests.Jpeg(4000, 3000);
        byte[] bytes = new byte[9 * 1024 * 1024];
        header.CopyTo(bytes, 0);

        LlmImage? image = await _loader.LoadAsync(write("huge-ok.jpg", bytes));
        Assert.Equal("image/png", image!.MediaType);
        Assert.Equal(Convert.ToBase64String([1, 2, 3]), image.Base64Data);
    }

    [Fact]
    public async Task Should_Try_The_Shrink_Only_Downscale_For_An_Unreadable_Header()
    {
        // Dimensions unknown — a shrink-only pass is attempted; here it "fails" (no ffmpeg),
        // so the original bytes attach unchanged.
        byte[] bytes = [0x00, 0x01, 0x02, 0x03];
        LlmImage? image = await _loader.LoadAsync(write("odd.png", bytes));

        Assert.Single(_downscaler.Calls);
        Assert.Equal("image/png", image!.MediaType);
        Assert.Equal(Convert.ToBase64String(bytes), image.Base64Data);
    }
}
