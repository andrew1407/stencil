using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Tests.Telegram.Commands;

/// <summary><c>/pagefit</c> and its <c>pf:</c> taps: one path, every value checked against PAGE_FIT, the anchor grid only in a place mode, Crop… only in crop mode, and the stored fit reaching the render's <c>EditRequest</c>.</summary>
public sealed class PageFitCommandTests : IDisposable
{
    private const long _userId = 91;
    private const long _chatId = 92;

    private readonly HandlerRig _rig = new("bot-pagefit", _userId, _chatId);

    public void Dispose() => _rig.Dispose();

    private async Task<UserSession> sendAsync(string command)
    {
        await _rig.Dispatch(command);
        return await _rig.Store.GetAsync(_userId);
    }

    private async Task<UserSession> tapAsync(string data)
    {
        await _rig.Tap(data);
        return await _rig.Store.GetAsync(_userId);
    }

    private SendMessageRequest lastSent() => _rig.Bot.Requests.OfType<SendMessageRequest>().Last();

    private static string[][] tokens(InlineKeyboardMarkup markup) =>
        [.. markup.InlineKeyboard.Select(row => row.Select(b => b.CallbackData!).ToArray())];

    private static string[][] labels(InlineKeyboardMarkup markup) =>
        [.. markup.InlineKeyboard.Select(row => row.Select(b => b.Text).ToArray())];

    [Fact]
    public void Should_Lay_Out_The_Modes_Then_Back_Outside_A_Place_Mode()
    {
        string[][] rows = tokens(Keyboards.PageFitSubmenu(null, null));

        Assert.Equal(
            new[]
            {
                new[] { "pf:crop" },
                new[] { "pf:fitPortrait", "pf:fitLandscape" },
                new[] { "pf:placePortrait", "pf:placeLandscape" },
                new[] { "m:edit" },
            },
            rows);
        Assert.StartsWith(BotStrings.Mark("pageFitCurrent"), labels(Keyboards.PageFitSubmenu(null, null))[0][0]);
    }

    [Fact]
    public void Should_Add_The_Anchor_Grid_Laid_Out_Like_The_Page_In_A_Place_Mode()
    {
        InlineKeyboardMarkup markup = Keyboards.PageFitSubmenu("placeLandscape", "bottomRight");
        string[][] rows = tokens(markup);

        Assert.Equal(7, rows.Length);
        Assert.Equal(new[] { "pf:topLeft", "pf:topCenter", "pf:topRight" }, rows[3]);
        Assert.Equal(new[] { "pf:leftCenter", "pf:center", "pf:rightCenter" }, rows[4]);
        Assert.Equal(new[] { "pf:bottomLeft", "pf:bottomCenter", "pf:bottomRight" }, rows[5]);
        Assert.Equal("✅ Bottom right", labels(markup)[5][2]);
        Assert.Equal("✅ Place landscape", labels(markup)[2][1]);
        Assert.All(rows.SelectMany(r => r), t => Assert.True(System.Text.Encoding.UTF8.GetByteCount(t) <= 64, t));
    }

    [Fact]
    public void Should_Offer_Crop_Only_In_Crop_Mode()
    {
        Assert.Contains("crophelp", tokens(Keyboards.EditSubmenu(null))[0]);
        Assert.Contains("m:pagefit", tokens(Keyboards.EditSubmenu(null))[1]);
        Assert.DoesNotContain("crophelp", tokens(Keyboards.EditSubmenu("fitPortrait")).SelectMany(r => r));
    }

    [Fact]
    public async Task Should_Round_Trip_A_Tapped_Mode_And_Anchor_Into_The_Session()
    {
        UserSession placed = await tapAsync("pf:placePortrait");
        Assert.Equal("placePortrait", placed.Edits.PageFit);
        Assert.Null(placed.Edits.PageAnchor);
        Assert.Equal(7, tokens(lastSent().ReplyMarkup!).Length);

        UserSession anchored = await tapAsync("pf:topLeft");
        Assert.Equal("placePortrait", anchored.Edits.PageFit);
        Assert.Equal("topLeft", anchored.Edits.PageAnchor);

        UserSession cropped = await tapAsync("pf:crop");
        Assert.Null(cropped.Edits.PageFit);
        Assert.Equal(4, tokens(lastSent().ReplyMarkup!).Length);
    }

    [Fact]
    public async Task Should_Take_A_Typed_Mode_And_Anchor_Case_Insensitively()
    {
        UserSession session = await sendAsync("/pagefit placelandscape TOPRIGHT");

        Assert.Equal("placeLandscape", session.Edits.PageFit);
        Assert.Equal("topRight", session.Edits.PageAnchor);
    }

    [Theory]
    [InlineData("pf:stretch")]
    [InlineData("pf:")]
    [InlineData("pf:--flip")]
    public async Task Should_Reject_A_Value_The_Table_Lacks_And_Store_Nothing(string data)
    {
        UserSession session = await tapAsync(data);

        Assert.Null(session.Edits.PageFit);
        Assert.Contains("Unknown page fit", lastSent().Text);
    }

    [Fact]
    public async Task Should_Refuse_An_Anchor_Outside_A_Place_Mode()
    {
        UserSession session = await sendAsync("/pagefit fitPortrait topLeft");

        Assert.Null(session.Edits.PageFit);
        Assert.Null(session.Edits.PageAnchor);
        Assert.Contains("place mode", lastSent().Text);
    }

    [Fact]
    public async Task Should_Show_The_Edit_Submenu_Without_Crop_Once_The_Fit_Leaves_Crop()
    {
        await sendAsync("/pagefit fitLandscape");
        await tapAsync("m:edit");

        EditMessageReplyMarkupRequest edit = _rig.Bot.Requests.OfType<EditMessageReplyMarkupRequest>().Last();
        Assert.DoesNotContain("crophelp", tokens(edit.ReplyMarkup!).SelectMany(r => r));
    }

    [Fact]
    public async Task Should_Carry_The_Stored_Fit_Into_The_Render_Request()
    {
        await _rig.Store.SaveAsync(new UserSession { UserId = _userId, OriginalImagePath = "/tmp/pagefit.png", OriginalWidth = 10, OriginalHeight = 10 });
        await sendAsync("/pagefit placePortrait bottomCenter");

        await _rig.Editing.RenderAsync(_userId);

        Assert.Equal("placePortrait", _rig.Cli.LastRequest!.PageFit);
        Assert.Equal("bottomCenter", _rig.Cli.LastRequest.PageAnchor);
    }
}
