using Stencil.TelegramBot.Application.Llm.Pictures;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Domain.Llm.Wire;
using Stencil.TelegramBot.Domain.Project;
using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Infrastructure.Sessions;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Tests.Llm.Pictures;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Llm.Prompt;

/// <summary>llm-chat.md §14.5 in the chat: a reply's pictures go out as a photo or one media group under the text with a keyboard each, the dropped line rides the text, and the taps open, copy and save by a stored id.</summary>
public sealed class PromptPicturesTests : IDisposable
{
    private const long UserId = 55;
    private const long ChatId = 66;
    private const string Server = "http://localhost:8090";

    private readonly string _dataDir = TempDirs.New("bot-pictures");
    private readonly MockBotClient _bot = new();
    private readonly MockLlmClient _llm = new();
    private readonly InMemorySessionStore _store = new();
    private readonly RecordingServerService _servers = new();
    private readonly CommandHandlers _handlers;
    private readonly CallbackAction _callbacks;

    public PromptPicturesTests()
    {
        _handlers = TestHandlers.Create(new BotOptions { DataDir = _dataDir }, _store, new MockStencilCli(), _bot, _llm, _servers);
        _callbacks = new CallbackAction(_handlers, _bot, _store);
    }

    public void Dispose() => TempDirs.Delete(_dataDir);

    private Task dispatch(string text) => _handlers.DispatchAsync(UserId, ChatId, CommandParser.Parse(text), CancellationToken.None);

    private Task tap(string data) => _callbacks.HandleAsync(TestHandlers.Tap(UserId, ChatId, data), CancellationToken.None);

    private void reply(string text, int pictures, int dropped = 0) => _llm.CannedReplies.Enqueue(new LlmReply(text)
    {
        Images = [.. Enumerable.Repeat(new LlmImage("image/png", PictureNamesTests.PNG_1X1), pictures)],
        DroppedImages = dropped,
    });

    private string token(string act, int n = 1)
    {
        InlineKeyboardMarkup menu = _bot.Requests.OfType<SendPhotoRequest>().Last().ReplyMarkup!;
        string open = menu.InlineKeyboard.First().First().CallbackData!;
        return $"pic:{act}:{open.Split(':')[2]}:{n}";
    }

    [Fact]
    public async Task Should_Send_One_Picture_As_A_Photo_With_Its_Keyboard_Under_The_Text()
    {
        reply("Just chatting.", 1, dropped: 2);

        await dispatch("/prompt draw a cat");

        SendMessageRequest text = _bot.Requests.OfType<SendMessageRequest>().Last();
        Assert.StartsWith("Just chatting.", text.Text);
        Assert.Contains("2 pictures from the model were dropped (unsupported or too large)", text.Text);
        SendPhotoRequest photo = Assert.Single(_bot.Requests.OfType<SendPhotoRequest>());
        Assert.Equal("picture-1.png", photo.File.FileName);
        Assert.True(_bot.Requests.ToList().IndexOf(text) < _bot.Requests.ToList().IndexOf(photo));
        Assert.Equal(["pic:o", "pic:c", "pic:p"],
            photo.ReplyMarkup!.InlineKeyboard.SelectMany(r => r).Select(b => string.Join(':', b.CallbackData!.Split(':')[..2])));
    }

    [Fact]
    public async Task Should_Send_Several_As_One_Media_Group_Then_A_Keyboard_Each()
    {
        reply("", 3);

        await dispatch("/prompt draw three cats");

        SendMediaGroupRequest group = Assert.Single(_bot.Requests.OfType<SendMediaGroupRequest>());
        Assert.Equal(3, group.Media.Count);
        List<SendMessageRequest> menus = [.. _bot.Requests.OfType<SendMessageRequest>().Where(m => m.ReplyMarkup is not null && m.Text.StartsWith("Picture"))];
        Assert.Equal(["Picture 1 of 3", "Picture 2 of 3", "Picture 3 of 3"], menus.Select(m => m.Text));
        Assert.EndsWith(":3", menus[2].ReplyMarkup!.InlineKeyboard.First().First().CallbackData);
        // A pictures-only reply sends no empty text and runs no plan check.
        Assert.DoesNotContain(_bot.Requests.OfType<SendMessageRequest>(), m => m.Text.Length == 0);
    }

    [Fact]
    public async Task Should_Open_And_Replace_The_Working_Image_Named_After_What_Was_Open()
    {
        await dispatch("/blank");
        reply("Just chatting.", 1);
        await dispatch("/prompt draw a cat");

        await tap(token("o"));

        UserSession session = await _store.GetAsync(UserId);
        Assert.Equal("blank (generated)", session.ImageLabel);
        Assert.EndsWith(".png", session.OriginalImagePath);
        Assert.Contains(_bot.Requests.OfType<SendMessageRequest>(), m => m.Text.Contains("Opened “blank (generated)”"));
    }

    [Fact]
    public async Task Should_Save_A_Copy_Locally_As_A_Stencil_Bundle_With_No_Project_Open()
    {
        reply("Just chatting.", 1);
        await dispatch("/prompt draw a cat");

        await tap(token("c"));

        SendDocumentRequest doc = Assert.Single(_bot.Requests.OfType<SendDocumentRequest>());
        Assert.Equal("Generated_image.stencil", doc.File.FileName);
        Assert.Empty(_servers.PictureProjects);
    }

    [Fact]
    public async Task Should_Open_The_Live_Destinations_Then_Save_On_The_Picked_Server()
    {
        await _store.SaveAsync((await _store.GetAsync(UserId)) with { Connections = [new ServerConnectionInfo { Url = Server }] });
        reply("Just chatting.", 1);
        await dispatch("/prompt draw a cat");

        await tap(token("p"));
        EditMessageReplyMarkupRequest destinations = Assert.Single(_bot.Requests.OfType<EditMessageReplyMarkupRequest>());
        Assert.Equal(["📥 Locally", "localhost:8090", "« Back"],
            destinations.ReplyMarkup!.InlineKeyboard.SelectMany(r => r).Select(b => b.Text));
        await tap(destinations.ReplyMarkup.InlineKeyboard.ElementAt(1).Single().CallbackData!);

        (string url, PictureProject picture) = Assert.Single(_servers.PictureProjects);
        Assert.Equal(Server, url);
        Assert.Equal("Generated image", picture.Name);
        Assert.Equal("", picture.Description);
        Assert.Equal((1, 1, "png"), (picture.Width, picture.Height, picture.Ext));
        Assert.Contains(_bot.Requests.OfType<SendMessageRequest>(), m => m.Text.Contains("Saved “Generated image” on localhost:8090"));
    }

    [Fact]
    public async Task Should_Say_So_For_A_Stale_Picture_Or_A_Gone_Server()
    {
        await tap("pic:o:00000000:1");
        reply("Just chatting.", 1);
        await dispatch("/prompt draw a cat");
        await tap(token("s") + ":0");
        await tap(token("o", 2));

        string[] texts = [.. _bot.Requests.OfType<SendMessageRequest>().Select(m => m.Text)];
        Assert.Equal(2, texts.Count(t => t == Replies.PictureGone()));
        Assert.Contains(Replies.PictureServerGone(), texts);
    }

    [Fact]
    public void Should_Bundle_A_Local_Copy_That_Parses_Back_With_The_Picture()
    {
        ReplyPictureStore store = new();
        ReplyPictureStore.Entry entry = store.Add(UserId,
            [new ReplyPicture("image/png", Convert.FromBase64String(PictureNamesTests.PNG_1X1), 1, 1)], "Poster", null);
        PictureService service = new(null!, _servers, _store, store);

        PictureFile file = service.SaveLocal(entry, entry.Pictures[0]);

        StencilProject parsed = StencilProjectFile.Parse(file.Bytes)!;
        Assert.Equal(("Poster (generated)", "Poster__generated.stencil"), (file.Name, file.FileName));
        Assert.Equal("Poster (generated)", parsed.Name);
        Assert.Equal(entry.Pictures[0].Bytes, parsed.ImageBytes);
        Assert.Equal("Generated from \"Poster\"", file.Description);
        Assert.EndsWith("\nGenerated from \"Poster\"", Replies.PictureSavedLocal(file.Name, file.Description));
    }
}
