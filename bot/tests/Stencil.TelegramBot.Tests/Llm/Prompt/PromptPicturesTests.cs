using Stencil.TelegramBot.Application.Llm.Pictures;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Domain.Llm.Wire;
using Stencil.TelegramBot.Domain.Project;
using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Domain.Sessions;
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

    private readonly RecordingServerService _servers = new();
    private readonly HandlerRig _rig;

    public PromptPicturesTests() => _rig = new HandlerRig("bot-pictures", UserId, ChatId, servers: _ => _servers);

    public void Dispose() => _rig.Dispose();

    private void reply(string text, int pictures, int dropped = 0) => _rig.Llm.CannedReplies.Enqueue(new LlmReply(text)
    {
        Images = [.. Enumerable.Repeat(new LlmImage("image/png", PictureNamesTests.PNG_1X1), pictures)],
        DroppedImages = dropped,
    });

    private string token(string act, int n = 1)
    {
        InlineKeyboardMarkup menu = _rig.Bot.Requests.OfType<SendPhotoRequest>().Last().ReplyMarkup!;
        string open = menu.InlineKeyboard.First().First().CallbackData!;
        return $"pic:{act}:{open.Split(':')[2]}:{n}";
    }

    [Fact]
    public async Task Should_Send_One_Picture_As_A_Photo_With_Its_Keyboard_Under_The_Text()
    {
        reply("Just chatting.", 1, dropped: 2);

        await _rig.Dispatch("/prompt draw a cat");

        SendMessageRequest text = _rig.Bot.Requests.OfType<SendMessageRequest>().Last();
        Assert.StartsWith("Just chatting.", text.Text);
        Assert.Contains("2 pictures from the model were dropped (unsupported or too large)", text.Text);
        SendPhotoRequest photo = Assert.Single(_rig.Bot.Requests.OfType<SendPhotoRequest>());
        Assert.Equal("picture-1.png", photo.File.FileName);
        Assert.True(_rig.Bot.Requests.ToList().IndexOf(text) < _rig.Bot.Requests.ToList().IndexOf(photo));
        Assert.Equal(["pic:o", "pic:c", "pic:p"],
            photo.ReplyMarkup!.InlineKeyboard.SelectMany(r => r).Select(b => string.Join(':', b.CallbackData!.Split(':')[..2])));
    }

    /// <summary>A file Telegram refuses is counted in one line: the pictures after it still go out, and the turn ends normally.</summary>
    [Fact]
    public async Task Should_Send_The_Rest_And_Say_So_When_Telegram_Refuses_A_Picture()
    {
        _rig.Bot.Refuse = r => r is SendMediaGroupRequest or SendPhotoRequest { File.FileName: "picture-1.png" }
            ? new ApiRequestException("Bad Request: PHOTO_INVALID_DIMENSIONS", 400)
            : null;
        reply("Just chatting.", 3);

        await _rig.Dispatch("/prompt draw three cats");

        Assert.Equal(["picture-1.png", "picture-2.png", "picture-3.png"], _rig.Bot.Requests.OfType<SendPhotoRequest>().Select(p => p.File.FileName));
        Assert.EndsWith("1 picture from the model was dropped (unsupported or too large)", _rig.Bot.Requests.OfType<SendMessageRequest>().Last().Text);
    }

    [Fact]
    public async Task Should_Send_Several_As_One_Media_Group_Then_A_Keyboard_Each()
    {
        reply("", 3);

        await _rig.Dispatch("/prompt draw three cats");

        SendMediaGroupRequest group = Assert.Single(_rig.Bot.Requests.OfType<SendMediaGroupRequest>());
        Assert.Equal(3, group.Media.Count);
        List<SendMessageRequest> menus = [.. _rig.Bot.Requests.OfType<SendMessageRequest>().Where(m => m.ReplyMarkup is not null && m.Text.StartsWith("Picture"))];
        Assert.Equal(["Picture 1 of 3", "Picture 2 of 3", "Picture 3 of 3"], menus.Select(m => m.Text));
        Assert.EndsWith(":3", menus[2].ReplyMarkup!.InlineKeyboard.First().First().CallbackData);
        // A pictures-only reply sends no empty text and runs no plan check.
        Assert.DoesNotContain(_rig.Bot.Requests.OfType<SendMessageRequest>(), m => m.Text.Length == 0);
    }

    [Fact]
    public async Task Should_Open_And_Replace_The_Working_Image_Named_After_What_Was_Open()
    {
        await _rig.Dispatch("/blank");
        reply("Just chatting.", 1);
        await _rig.Dispatch("/prompt draw a cat");

        await _rig.Tap(token("o"));

        UserSession session = await _rig.Store.GetAsync(UserId);
        Assert.Equal("blank (generated)", session.ImageLabel);
        Assert.EndsWith(".png", session.OriginalImagePath);
        Assert.Contains(_rig.Bot.Requests.OfType<SendMessageRequest>(), m => m.Text.Contains("Opened “blank (generated)”"));
    }

    [Fact]
    public async Task Should_Save_A_Copy_Locally_As_A_Stencil_Bundle_With_No_Project_Open()
    {
        reply("Just chatting.", 1);
        await _rig.Dispatch("/prompt draw a cat");

        await _rig.Tap(token("c"));

        SendDocumentRequest doc = Assert.Single(_rig.Bot.Requests.OfType<SendDocumentRequest>());
        Assert.Equal("Generated_image.stencil", doc.File.FileName);
        Assert.Empty(_servers.PictureProjects);
    }

    [Fact]
    public async Task Should_Open_The_Live_Destinations_Then_Save_On_The_Picked_Server()
    {
        await _rig.Store.SaveAsync((await _rig.Store.GetAsync(UserId)) with { Connections = [new ServerConnectionInfo { Url = Server }] });
        reply("Just chatting.", 1);
        await _rig.Dispatch("/prompt draw a cat");

        await _rig.Tap(token("p"));
        EditMessageReplyMarkupRequest destinations = Assert.Single(_rig.Bot.Requests.OfType<EditMessageReplyMarkupRequest>());
        Assert.Equal(["📥 Locally", "localhost:8090", "« Back"],
            destinations.ReplyMarkup!.InlineKeyboard.SelectMany(r => r).Select(b => b.Text));
        await _rig.Tap(destinations.ReplyMarkup.InlineKeyboard.ElementAt(1).Single().CallbackData!);

        (string url, PictureProject picture) = Assert.Single(_servers.PictureProjects);
        Assert.Equal(Server, url);
        Assert.Equal("Generated image", picture.Name);
        Assert.Equal("", picture.Description);
        Assert.Equal((1, 1, "png"), (picture.Width, picture.Height, picture.Ext));
        Assert.Contains(_rig.Bot.Requests.OfType<SendMessageRequest>(), m => m.Text.Contains("Saved “Generated image” on localhost:8090"));
    }

    /// <summary>A destination button names its server, not a position: a reconnect that reorders the connections cannot make an older keyboard save elsewhere.</summary>
    [Fact]
    public async Task Should_Save_To_The_Server_A_Destination_Button_Named_After_The_Connections_Reorder()
    {
        ServerConnectionInfo first = new() { Url = "https://first.example" };
        ServerConnectionInfo second = new() { Url = Server };
        await _rig.Store.SaveAsync((await _rig.Store.GetAsync(UserId)) with { Connections = [first, second] });
        reply("Just chatting.", 1);
        await _rig.Dispatch("/prompt draw a cat");
        await _rig.Tap(token("p"));
        InlineKeyboardButton button = _rig.Bot.Requests.OfType<EditMessageReplyMarkupRequest>().Last().ReplyMarkup!.InlineKeyboard.ElementAt(1).Single();
        Assert.Equal("first.example", button.Text);
        await _rig.Store.SaveAsync((await _rig.Store.GetAsync(UserId)) with { Connections = [second, first] });

        await _rig.Tap(button.CallbackData!);

        Assert.Equal("https://first.example", Assert.Single(_servers.PictureProjects).Url);
    }

    [Fact]
    public async Task Should_Say_So_For_A_Stale_Picture_Or_A_Gone_Server()
    {
        await _rig.Tap("pic:o:00000000:1");
        reply("Just chatting.", 1);
        await _rig.Dispatch("/prompt draw a cat");
        await _rig.Tap(token("s") + ":0");
        await _rig.Tap(token("o", 2));

        string[] texts = [.. _rig.Bot.Requests.OfType<SendMessageRequest>().Select(m => m.Text)];
        Assert.Equal(2, texts.Count(t => t == Replies.PictureGone()));
        Assert.Contains(Replies.PictureServerGone(), texts);
    }

    [Fact]
    public void Should_Bundle_A_Local_Copy_That_Parses_Back_With_The_Picture()
    {
        ReplyPictureStore store = new();
        ReplyPictureStore.Entry entry = store.Add(UserId,
            [new ReplyPicture("image/png", Convert.FromBase64String(PictureNamesTests.PNG_1X1), 1, 1)], "Poster", null);
        PictureService service = new(null!, _servers, _rig.Store, store);

        PictureFile file = service.SaveLocal(entry, entry.Pictures[0]);

        StencilProject parsed = StencilProjectFile.Parse(file.Bytes)!;
        Assert.Equal(("Poster (generated)", "Poster__generated.stencil"), (file.Name, file.FileName));
        Assert.Equal("Poster (generated)", parsed.Name);
        Assert.Equal(entry.Pictures[0].Bytes, parsed.ImageBytes);
        Assert.Equal("Generated from \"Poster\"", file.Description);
        Assert.EndsWith("\nGenerated from \"Poster\"", Replies.PictureSavedLocal(file.Name, file.Description));
    }
}
