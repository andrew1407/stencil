using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;

namespace Stencil.TelegramBot.Tests.Telegram;

/// <summary>The two scrape commands end-to-end over one rig with CLI and Telegram mocked: <c>/sourcesite</c> sends every scraped file plus a summary, <c>/sourceupload</c> isolates one still and makes it the working image. Offline — the URL is a public IP literal.</summary>
public sealed class SourceHandlerTests : IDisposable
{
    private const long _userId = 42;
    private const long _chatId = 99;
    private const string _publicUrl = "https://93.184.216.34/gallery";

    private readonly HandlerRig _rig = new("bot-source", _userId, _chatId);

    public void Dispose() => _rig.Dispose();

    // ── shared by both commands ──

    [Theory]
    [InlineData("/sourcesite")]
    [InlineData("/sourceupload")]
    public async Task Should_Send_The_Usage_Hint_And_Never_Scrape_Without_Args(string command)
    {
        await _rig.Dispatch(command);

        SendMessageRequest usage = Assert.Single(_rig.Bot.Requests.OfType<SendMessageRequest>());
        Assert.Contains($"Usage: {command}", usage.Text);
        Assert.Equal(0, _rig.Cli.ScrapeCalls);
    }

    [Theory]
    [InlineData("/sourcesite")]
    [InlineData("/sourceupload")]
    public async Task Should_Reply_With_The_Usage_Hint_And_Not_Scrape_On_A_Bad_Option(string command)
    {
        await _rig.Dispatch($"{command} {_publicUrl} minw=wide");

        SendMessageRequest reply = Assert.Single(_rig.Bot.Requests.OfType<SendMessageRequest>());
        Assert.Contains("minw", reply.Text);
        Assert.Contains($"Usage: {command}", reply.Text);
        Assert.Equal(0, _rig.Cli.ScrapeCalls);
    }

    /// <summary>The page link is fetched by the CLI on this host, so it passes /url's guard first: a private, loopback or metadata address is refused before any scrape is spawned.</summary>
    [Theory]
    [InlineData("/sourcesite", "http://127.0.0.1/gallery")]
    [InlineData("/sourcesite", "http://169.254.169.254/latest/meta-data")]
    [InlineData("/sourcesite", "http://[::ffff:10.0.0.1]/gallery")]
    [InlineData("/sourcesite", "file:///etc/passwd")]
    [InlineData("/sourceupload", "http://192.168.1.10/clip.mp4")]
    [InlineData("/sourceupload", "http://localhost:8080/clip.mp4")]
    [InlineData("/sourceupload", "ftp://93.184.216.34/clip.mp4")]
    public async Task Should_Refuse_A_Guarded_Address_Before_Any_Scrape(string command, string url)
    {
        await Assert.ThrowsAsync<InvalidOperationException>(() => _rig.Dispatch($"{command} {url}"));

        Assert.Equal(0, _rig.Cli.ScrapeCalls);
        Assert.Empty(_rig.Bot.Requests);
        Assert.False((await _rig.Store.GetAsync(_userId)).HasImage);
    }

    // ── /sourcesite ──

    [Fact]
    public async Task Should_Send_Each_Scraped_File_And_A_Summary_On_Site()
    {
        await _rig.Dispatch($"/sourcesite {_publicUrl}");

        // The image stub goes out as a photo (with its measured dimensions in the caption)…
        SendPhotoRequest photo = Assert.Single(_rig.Bot.Requests.OfType<SendPhotoRequest>());
        Assert.Contains("logo.png", photo.Caption);
        Assert.Contains("200x80", photo.Caption);

        // …and the video stub as a document.
        SendDocumentRequest document = Assert.Single(_rig.Bot.Requests.OfType<SendDocumentRequest>());
        Assert.Contains("clip.mp4", document.Caption);

        // The final message is the summary (count + host).
        SendMessageRequest summary = _rig.Bot.Requests.OfType<SendMessageRequest>().Last();
        Assert.Contains("Scraped 2 file(s) from 93.184.216.34", summary.Text);
    }

    [Fact]
    public async Task Should_Pass_Parsed_Filters_And_A_Service_Owned_Output_Dir_To_The_Cli_On_Site()
    {
        await _rig.Dispatch($"/sourcesite {_publicUrl} 6 filter=img format=png|jpg name=cat.*\\.jpg minw=200 group=1");

        ScrapeRequest req = lastScrape();
        Assert.Equal(_publicUrl, req.Url);
        Assert.Equal(6, req.Count);
        Assert.Equal(1, req.Group);
        Assert.Equal("img", req.Filter);
        Assert.Equal("png|jpg", req.Format);
        Assert.Equal("cat.*\\.jpg", req.Name);
        Assert.Equal(200, req.MinWidth);
        // The Application layer fills the output dir with a per-user scratch path under DataDir.
        Assert.StartsWith(_rig.DataDir, req.OutputDir);
        Assert.NotEqual(_rig.DataDir, req.OutputDir);
    }

    [Fact]
    public async Task Should_Default_To_Five_On_Site_Without_A_Count()
    {
        await _rig.Dispatch($"/sourcesite {_publicUrl}");

        Assert.Equal(5, lastScrape().Count);
    }

    [Fact]
    public async Task Should_Pass_Count_Zero_Through_As_All_On_Site()
    {
        // An explicit 0 means "all" — it is NOT re-defaulted to 5, and passes straight through
        // (the CLI reads `--source-count 0` as every match).
        await _rig.Dispatch($"/sourcesite {_publicUrl} 0");

        Assert.Equal(0, lastScrape().Count);
    }

    // ── /sourceupload ──

    [Fact]
    public async Task Should_Load_The_Scraped_Still_As_The_Working_Image_And_Send_A_Photo_On_Upload()
    {
        await _rig.Dispatch($"/sourceupload {_publicUrl}");

        // The scrape isolates exactly one still: image-category only, Count=1, Group=index(0).
        ScrapeRequest req = lastScrape();
        Assert.Equal(_publicUrl, req.Url);
        Assert.Equal("img|background|poster", req.Filter);
        Assert.Equal(1, req.Count);
        Assert.Equal(0, req.Group);

        // The session now carries an editable working image, labelled from the URL, and remembers
        // the scraped page as its source (shown in /status + the caption).
        UserSession session = await _rig.Store.GetAsync(_userId, CancellationToken.None);
        Assert.True(session.HasImage);
        Assert.Equal("gallery", session.ImageLabel);
        Assert.Equal(_publicUrl, session.SourceUrl);

        // …and the rendered result went out as a photo with the edit menu.
        Assert.Single(_rig.Bot.Requests.OfType<SendPhotoRequest>());
    }

    [Fact]
    public async Task Should_Pass_Index_And_Bound_Options_Into_The_Scrape_Request_On_Upload()
    {
        await _rig.Dispatch($"/sourceupload {_publicUrl} index=0 format=png minw=200 maxh=1000");

        ScrapeRequest req = lastScrape();
        Assert.Equal(0, req.Group);       // index → Group
        Assert.Equal(1, req.Count);       // always isolate one
        Assert.Equal("png", req.Format);
        Assert.Equal(200, req.MinWidth);
        Assert.Equal(1000, req.MaxHeight);
        Assert.Equal("img|background|poster", req.Filter);
    }

    [Fact]
    public async Task Should_Reply_With_The_No_Image_Hint_And_Send_No_Photo_On_Upload_With_An_Out_Of_Range_Index()
    {
        // Only two stubs exist, so index 999 isolates nothing — the handler replies, not renders.
        await _rig.Dispatch($"/sourceupload {_publicUrl} 999");

        // The last message is the "no image" reply (the first is the interim "Scraping…" notice,
        // which the mock records as a SendMessage but never deletes — its Message return is null).
        SendMessageRequest reply = _rig.Bot.Requests.OfType<SendMessageRequest>().Last();
        Assert.Contains("No image at index 999", reply.Text);
        Assert.Contains("Usage: /sourceupload", reply.Text);
        Assert.Empty(_rig.Bot.Requests.OfType<SendPhotoRequest>());

        UserSession session = await _rig.Store.GetAsync(_userId, CancellationToken.None);
        Assert.False(session.HasImage);
    }

    [Theory]
    [InlineData("/sourcesite")]
    [InlineData("/sourceupload")]
    public async Task Should_Delete_The_Scrape_Once_It_Is_Sent_Or_Adopted(string command)
    {
        await _rig.Dispatch($"{command} {_publicUrl}");

        Assert.False(Directory.Exists(lastScrape().OutputDir));
        UserSession session = await _rig.Store.GetAsync(_userId, CancellationToken.None);
        Assert.True(command == "/sourcesite" || File.Exists(session.OriginalImagePath)); // the adopted copy stays
    }

    private ScrapeRequest lastScrape()
    {
        Assert.NotNull(_rig.Cli.LastScrapeRequest);
        return _rig.Cli.LastScrapeRequest!;
    }
}
