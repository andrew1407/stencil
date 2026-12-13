using Stencil.TelegramBot.Bot.Telegram;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Intake;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Tests.Telegram;

/// <summary>Telegram media-group handling through the real <see cref="UpdateRouter"/>: members buffer until the settle window, then the caption runs once per photo in album order and the results come back as ONE media group.</summary>
public sealed class AlbumTests : IDisposable
{
    private const long _userId = 71;
    private const long _chatId = 72;

    private readonly TaskCompletionSource _settle = new(TaskCreationOptions.RunContinuationsAsynchronously);
    private readonly AlbumCollector _albums;
    private readonly HandlerRig _rig = new("bot-album", _userId, _chatId, new BotOptions { AllowedUsers = AnyUser.Instance });
    private readonly UpdateRouter _router;

    public AlbumTests()
    {
        _albums = new AlbumCollector(ct => _settle.Task.WaitAsync(ct));
        _router = _rig.NewRouter(albums: _albums);
    }

    public void Dispose() => _rig.Dispose();

    /// <summary>Route one album member exactly as the poller would deliver it.</summary>
    private Task sendAlbumPhoto(int messageId, string fileId, string? caption = null, string group = "album-1") =>
        _router.HandleMessageAsync(
            new Message
            {
                MessageId = messageId,
                Chat = new Chat { Id = _chatId },
                From = new User { Id = _userId },
                Photo = [new PhotoSize { FileId = fileId }],
                MediaGroupId = group,
                Caption = caption,
            },
            CancellationToken.None);

    private Task send(string text) =>
        _router.HandleMessageAsync(
            new Message
            {
                Chat = new Chat { Id = _chatId },
                From = new User { Id = _userId },
                Text = text,
            },
            CancellationToken.None);

    /// <summary>Release the settle window and wait for the buffered group to flush.</summary>
    private async Task settleAsync()
    {
        _settle.TrySetResult();
        await _albums.WhenIdleAsync();
    }

    private IEnumerable<string> DownloadedFileIds => _rig.Bot.Requests.OfType<GetFileRequest>().Select(r => r.FileId);

    [Fact]
    public async Task Should_Run_The_Per_Photo_Batch_In_Order_And_Reply_With_One_Album_When_The_First_Member_Is_Captioned()
    {
        await sendAlbumPhoto(1, "p1", caption: "/filter bw");
        await sendAlbumPhoto(2, "p2");
        await sendAlbumPhoto(3, "p3");
        await settleAsync();

        // Each photo was downloaded and rendered once, in album order.
        Assert.Equal(["p1", "p2", "p3"], DownloadedFileIds);
        Assert.Equal(3, _rig.Cli.EditCalls);
        Assert.Equal("bw", _rig.Cli.LastRequest!.Filter);
        // One media group, in order — never per-photo echoes.
        SendMediaGroupRequest album = Assert.Single(_rig.Bot.Requests.OfType<SendMediaGroupRequest>());
        List<string> captions = album.Media.Select(m => m.Caption!).ToList();
        // The lead caption — the only one a collapsed album shows — says how many results are in it.
        Assert.StartsWith("3 results\nphoto 1/3 — ", captions[0]);
        Assert.Equal(["photo 2/3", "photo 3/3"], captions.Skip(1).Select(c => c[..9]));
        Assert.Empty(_rig.Bot.Requests.OfType<SendPhotoRequest>());
        // The working image ends as the LAST photo's edited result.
        UserSession session = await _rig.Store.GetAsync(_userId);
        Assert.Equal("photo 3/3", session.ImageLabel);
        Assert.Equal("bw", session.Edits.Filter);
    }

    [Fact]
    public async Task Should_Batch_The_Same_Way_When_The_Last_Member_Is_Captioned()
    {
        await sendAlbumPhoto(1, "p1");
        await sendAlbumPhoto(2, "p2");
        await sendAlbumPhoto(3, "p3", caption: "/rotate 1");
        await settleAsync();

        Assert.Equal(["p1", "p2", "p3"], DownloadedFileIds);
        Assert.Equal(3, _rig.Cli.EditCalls);
        Assert.Equal(1, _rig.Cli.LastRequest!.Rotate);
        SendMediaGroupRequest album = Assert.Single(_rig.Bot.Requests.OfType<SendMediaGroupRequest>());
        Assert.Equal(3, album.Media.Count());
        Assert.Empty(_rig.Bot.Requests.OfType<SendPhotoRequest>());
    }

    [Fact]
    public async Task Should_Send_An_Album_Caption_To_The_Assistant_Once_Per_Photo_In_Order_In_Chat_Mode()
    {
        await send("/chat");
        for (int i = 0; i < 3; i++)
        {
            _rig.Llm.CannedReplies.Enqueue(new LlmReply(
                """{"reply":"Done.","actions":[{"op":"filter","mode":"bw"}]}"""));
        }

        await sendAlbumPhoto(1, "p1", caption: "make these black and white");
        await sendAlbumPhoto(2, "p2");
        await sendAlbumPhoto(3, "p3");
        await settleAsync();

        // One assistant turn per photo, each carrying the shared caption, in album order.
        Assert.Equal(3, _rig.Llm.Requests.Count);
        Assert.All(_rig.Llm.Requests, r => Assert.Equal("make these black and white", r.Messages[^1].Text));
        Assert.Equal(["p1", "p2", "p3"], DownloadedFileIds);
        // The edited results come back as ONE media group; the last edit owns the session.
        SendMediaGroupRequest album = Assert.Single(_rig.Bot.Requests.OfType<SendMediaGroupRequest>());
        Assert.Equal(3, album.Media.Count());
        Assert.Empty(_rig.Bot.Requests.OfType<SendPhotoRequest>());
        UserSession session = await _rig.Store.GetAsync(_userId);
        Assert.Equal("photo 3/3", session.ImageLabel);
        Assert.Equal("bw", session.Edits.Filter);
    }

    [Fact]
    public async Task Should_Adopt_Only_The_Last_Photo_With_One_Note_For_An_Uncaptioned_Album()
    {
        await sendAlbumPhoto(1, "p1");
        await sendAlbumPhoto(2, "p2");
        await sendAlbumPhoto(3, "p3");
        await settleAsync();

        // Only the last photo was downloaded/adopted — no per-photo echo spam.
        Assert.Equal(["p3"], DownloadedFileIds);
        SendMessageRequest note = Assert.Single(_rig.Bot.Requests.OfType<SendMessageRequest>());
        Assert.Contains("only one can be the working image", note.Text);
        Assert.Single(_rig.Bot.Requests.OfType<SendPhotoRequest>());
        Assert.Empty(_rig.Bot.Requests.OfType<SendMediaGroupRequest>());
        Assert.True((await _rig.Store.GetAsync(_userId)).HasImage);
    }

    [Fact]
    public async Task Should_Send_A_Plain_Caption_On_A_Single_Non_Album_Photo_To_The_Assistant_In_Chat_Mode()
    {
        await send("/chat");
        _rig.Llm.CannedReplies.Enqueue(new LlmReply(
            """{"reply":"Sepia it is.","actions":[{"op":"filter","mode":"sepia"}]}"""));

        await _router.HandleMessageAsync(
            new Message
            {
                MessageId = 9,
                Chat = new Chat { Id = _chatId },
                From = new User { Id = _userId },
                Photo = [new PhotoSize { FileId = "solo" }],
                Caption = "make it sepia",
            },
            CancellationToken.None);

        LlmChatRequest turn = Assert.Single(_rig.Llm.Requests);
        Assert.Equal("make it sepia", turn.Messages[^1].Text);
        Assert.Equal("sepia", (await _rig.Store.GetAsync(_userId)).Edits.Filter);
        Assert.Single(_rig.Bot.Requests.OfType<SendPhotoRequest>());
    }

    [Fact]
    public async Task Should_Queue_The_Flush_On_The_Users_Lane()
    {
        List<long> lanes = [];
        List<Func<Task>> queued = [];
        _router.UseLanes((lane, work) => { lanes.Add(lane); queued.Add(work); return Task.CompletedTask; });
        await sendAlbumPhoto(1, "p1");
        await settleAsync();

        Assert.Equal([_userId], lanes);
        Assert.Empty(DownloadedFileIds); // nothing ran off the lane
        await Assert.Single(queued)();
        Assert.Equal(["p1"], DownloadedFileIds);
    }
}
