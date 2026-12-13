using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Domain.Llm.Wire;
using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Tests.Llm.Pictures;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Llm.Prompt;

/// <summary>llm-chat.md §14.6 in the chat: a clip goes out as it came (GIF animation, MP4 video, WebM document) with the picture keyboard, its buttons act on its first frame through the CLI, and one with no frame to take answers why.</summary>
public sealed class PromptClipsTests : IDisposable
{
    private const long UserId = 57;
    private const long ChatId = 67;

    private readonly RecordingServerService _servers = new();
    private readonly HandlerRig _rig;

    public PromptClipsTests() => _rig = new HandlerRig("bot-clips", UserId, ChatId, servers: _ => _servers);

    public void Dispose() => _rig.Dispose();

    private static LlmImage image(string type, byte[] bytes) => new(type, Convert.ToBase64String(bytes));

    private static readonly LlmImage _gif = image("image/gif", ClipSizeTests.Gif(32, 24));
    private static readonly LlmImage _mp4 = image("video/mp4", ClipSizeTests.Mp4(64, 48));
    private static readonly LlmImage _webm = image("video/webm", ClipSizeTests.Webm(80, 60));

    private async Task prompt(params LlmImage[] images)
    {
        _rig.Llm.CannedReplies.Enqueue(new LlmReply("") { Images = images });
        await _rig.Dispatch("/prompt animate it");
    }

    // The first keyboard's token for `act` on item `n`, whichever request carried it.
    private string token(string act, int n)
    {
        string open = _rig.Bot.Requests.Select(markupOf).First(m => m is not null)!.InlineKeyboard.First().First().CallbackData!;
        return $"pic:{act}:{open.Split(':')[2]}:{n}";
    }

    private static InlineKeyboardMarkup? markupOf(object request) => request switch
    {
        SendAnimationRequest r => r.ReplyMarkup,
        SendVideoRequest r => r.ReplyMarkup,
        SendDocumentRequest r => r.ReplyMarkup,
        SendPhotoRequest r => r.ReplyMarkup,
        _ => null,
    };

    [Fact]
    public async Task Should_Send_Each_Clip_As_It_Came_With_Its_Own_Keyboard_In_Reply_Order()
    {
        await prompt(_gif, image("image/png", Convert.FromBase64String(PictureNamesTests.PNG_1X1)), _mp4, _webm);

        Assert.Empty(_rig.Bot.Requests.OfType<SendMediaGroupRequest>());
        object[] sends = [.. _rig.Bot.Requests.Where(r => markupOf(r) is not null)];
        Assert.Equal([typeof(SendAnimationRequest), typeof(SendPhotoRequest), typeof(SendVideoRequest), typeof(SendDocumentRequest)],
            sends.Select(static s => s.GetType()));
        Assert.Equal("picture-1.gif", ((SendAnimationRequest)sends[0]).File.FileName);
        Assert.Equal("picture-3.mp4", ((SendVideoRequest)sends[2]).File.FileName);
        Assert.Equal("picture-4.webm", ((SendDocumentRequest)sends[3]).File.FileName);
        Assert.Equal("Picture 4 of 4", ((SendDocumentRequest)sends[3]).Caption);
        for (int i = 0; i < sends.Length; i++)
        {
            Assert.Equal([$"pic:o", "pic:c", "pic:p"], markupOf(sends[i])!.InlineKeyboard.SelectMany(r => r)
                .Select(b => string.Join(':', b.CallbackData!.Split(':')[..2])));
            Assert.EndsWith($":{i + 1}", markupOf(sends[i])!.InlineKeyboard.First().First().CallbackData);
        }
        Assert.Contains(_rig.Bot.Requests.OfType<SendChatActionRequest>(), a => a.Action == ChatAction.UPLOAD_VIDEO);
    }

    [Fact]
    public async Task Should_Open_A_Video_Clip_Through_Its_First_Frame_And_Leave_No_Scratch()
    {
        await prompt(_mp4);

        await _rig.Tap(token("o", 1));

        EditRequest grab = _rig.Cli.Requests[0];
        Assert.Equal((0, ".mp4"), (grab.Frame, Path.GetExtension(grab.Input)));
        Assert.False(File.Exists(grab.Input));
        Assert.False(File.Exists(grab.Output));
        UserSession session = await _rig.Store.GetAsync(UserId);
        Assert.Equal("Generated image", session.ImageLabel);
        Assert.EndsWith(".png", session.OriginalImagePath);
    }

    [Fact]
    public async Task Should_Save_A_Clip_On_A_Server_As_Its_First_Frame()
    {
        await _rig.Store.SaveAsync((await _rig.Store.GetAsync(UserId)) with { Connections = [new ServerConnectionInfo { Url = "http://localhost:8090" }] });
        await prompt(_webm);

        await _rig.Tap(token("p", 1));
        await _rig.Tap(_rig.Bot.Requests.OfType<EditMessageReplyMarkupRequest>().Last().ReplyMarkup!.InlineKeyboard.ElementAt(1).Single().CallbackData!);

        (_, PictureProject picture) = Assert.Single(_servers.PictureProjects);
        Assert.Equal(("png", _rig.Cli.CannedSize.Width, _rig.Cli.CannedSize.Height), (picture.Ext, picture.Width, picture.Height));
    }

    [Theory]
    [InlineData("o", "image/gif")]
    [InlineData("c", "image/gif")]
    [InlineData("l", "video/mp4")]
    public async Task Should_Say_Why_When_No_Frame_Can_Be_Taken(string act, string type)
    {
        _rig.Cli.FailWhen = static _ => true;
        _rig.Cli.Failure = static () => new StencilCliException("ffmpeg not found on PATH");
        await prompt(type == "image/gif" ? _gif : _mp4);
        UserSession before = await _rig.Store.GetAsync(UserId);

        await _rig.Tap(token(act, 1));

        Assert.Equal(Replies.ClipNoFrame(type), _rig.Bot.Requests.OfType<SendMessageRequest>().Last().Text);
        Assert.Empty(_rig.Bot.Requests.OfType<SendDocumentRequest>());
        Assert.Equal(before.OriginalImagePath, (await _rig.Store.GetAsync(UserId)).OriginalImagePath);
        Assert.DoesNotContain(Directory.EnumerateFiles(_rig.DataDir, "*", SearchOption.AllDirectories),
            static f => f.EndsWith(".gif", StringComparison.Ordinal) || f.EndsWith(".mp4", StringComparison.Ordinal));
    }
}
