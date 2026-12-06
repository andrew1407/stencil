using System.Net;
using System.Text;
using System.Text.Json;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Intake;
using Stencil.TelegramBot.Tests.Doubles;

namespace Stencil.TelegramBot.Tests.Telegram.Api;

/// <summary>The upload methods as multipart bodies, and the file download: a part per field, a streamed part per file, the caller's stream left open.</summary>
public sealed class BotApiUploadTests : IDisposable
{
    private readonly BotApiRig _rig = new();

    public void Dispose() => _rig.Dispose();

    private static MemoryStream bytes(string text) => new(Encoding.UTF8.GetBytes(text));

    [Fact]
    public async Task Should_Upload_A_Photo_As_A_Named_File_Part_Beside_Its_Fields()
    {
        using MemoryStream png = bytes("PNGDATA");
        InlineKeyboardMarkup markup = new([[InlineKeyboardButton.WithCallbackData("Undo", "undo")]]);

        await _rig.Client.SendPhoto(42, InputFile.FromStream(png, "result.png"), caption: "done", replyMarkup: markup);

        BotApiRig.SeenRequest seen = Assert.Single(_rig.Seen);
        Assert.Equal($"/bot{BotApiRig.TOKEN}/sendPhoto", seen.Path);
        Assert.Equal("multipart/form-data", seen.ContentType!.MediaType);
        Dictionary<string, (string? FileName, string Value)> parts = seen.Parts();
        Assert.Equal(("42"), parts["chat_id"].Value);
        Assert.Equal("done", parts["caption"].Value);
        Assert.Equal("""{"inline_keyboard":[[{"text":"Undo","callback_data":"undo"}]]}""", parts["reply_markup"].Value);
        Assert.Equal(("result.png", "PNGDATA"), parts["photo"]);
        Assert.True(png.CanRead); // the caller disposes its own stream
    }

    [Fact]
    public async Task Should_Upload_A_Document_Without_The_Absent_Fields()
    {
        using MemoryStream json = bytes("{}");

        await _rig.Client.SendDocument(7, InputFile.FromStream(json, "layout.json"));

        Dictionary<string, (string? FileName, string Value)> parts = _rig.Seen[0].Parts();
        Assert.Equal(["chat_id", "document"], parts.Keys.Order());
        Assert.Equal(("layout.json", "{}"), parts["document"]);
    }

    [Fact]
    public async Task Should_Upload_An_Animation_And_A_Video_Under_Their_Own_Part_Names()
    {
        using MemoryStream gif = bytes("GIF89a");
        using MemoryStream mp4 = bytes("MP4");
        InlineKeyboardMarkup markup = new([[InlineKeyboardButton.WithCallbackData("Open", "pic:o:0a1b2c3d:1")]]);

        await _rig.Client.SendAnimation(7, InputFile.FromStream(gif, "picture-1.gif"), replyMarkup: markup);
        await _rig.Client.SendVideo(7, InputFile.FromStream(mp4, "picture-2.mp4"), caption: "Picture 2 of 2");

        Assert.Equal([$"/bot{BotApiRig.TOKEN}/sendAnimation", $"/bot{BotApiRig.TOKEN}/sendVideo"], _rig.Seen.Select(static s => s.Path));
        Assert.Equal(["animation", "chat_id", "reply_markup"], _rig.Seen[0].Parts().Keys.Order());
        Assert.Equal(("picture-1.gif", "GIF89a"), _rig.Seen[0].Parts()["animation"]);
        Assert.Equal(("picture-2.mp4", "MP4"), _rig.Seen[1].Parts()["video"]);
        Assert.Equal("Picture 2 of 2", _rig.Seen[1].Parts()["caption"].Value);
    }

    [Fact]
    public async Task Should_Name_A_File_In_Raw_Utf8_As_Telegram_Reads_It()
    {
        using MemoryStream project = bytes("STC");

        await _rig.Client.SendDocument(7, InputFile.FromStream(project, "Проект 1.stencil"));

        string body = _rig.Seen[0].Text;
        Assert.Contains("Content-Disposition: form-data; name=\"document\"; filename=\"Проект 1.stencil\"", body);
        Assert.Contains("Content-Type: application/octet-stream", body);
        Assert.DoesNotContain("filename*", body);
        Assert.DoesNotContain("=?utf-8?", body);
    }

    [Fact]
    public async Task Should_Send_An_Album_Whose_Items_Attach_Their_Parts()
    {
        using MemoryStream first = bytes("ONE");
        using MemoryStream second = bytes("TWO");
        _rig.ReplyOk("""[{"message_id":1,"chat":{"id":9}},{"message_id":2,"chat":{"id":9}}]""");

        Message[] sent = await _rig.Client.SendMediaGroup(9,
        [
            new InputMediaPhoto(InputFile.FromStream(first, "result-1.png")) { Caption = "lead" },
            new InputMediaPhoto(InputFile.FromStream(second, "result-2.png")),
        ]);

        Assert.Equal(2, sent.Length);
        Dictionary<string, (string? FileName, string Value)> parts = _rig.Seen[0].Parts();
        Assert.Equal(
            JsonSerializer.Serialize(JsonDocument.Parse(
                """[{"type":"photo","media":"attach://file0","caption":"lead"},{"type":"photo","media":"attach://file1"}]""").RootElement),
            parts["media"].Value);
        Assert.Equal(("result-1.png", "ONE"), parts["file0"]);
        Assert.Equal(("result-2.png", "TWO"), parts["file1"]);
        Assert.Equal("9", parts["chat_id"].Value);
    }

    [Fact]
    public async Task Should_Resend_The_Whole_File_After_A_Flood_Wait()
    {
        using MemoryStream png = bytes("FULLFILE");
        _rig.Reply("""{"ok":false,"error_code":429,"description":"Too Many Requests","parameters":{"retry_after":0}}""",
            HttpStatusCode.TooManyRequests);

        await _rig.Client.SendPhoto(1, InputFile.FromStream(png, "r.png"));

        Assert.Equal(2, _rig.Seen.Count);
        Assert.Equal("FULLFILE", _rig.Seen[0].Parts()["photo"].Value);
        Assert.Equal("FULLFILE", _rig.Seen[1].Parts()["photo"].Value);
    }

    [Fact]
    public async Task Should_Look_Up_Then_Download_A_File_From_The_File_Endpoint()
    {
        _rig.ReplyOk("""{"file_id":"F1","file_unique_id":"U1","file_size":5,"file_path":"photos/file_3.jpg"}""");
        _rig.Reply(() => new HttpResponseMessage(HttpStatusCode.OK) { Content = new ByteArrayContent(Encoding.UTF8.GetBytes("JPEG!")) });
        using MemoryStream destination = new();

        await _rig.Client.GetInfoAndDownloadFile("F1", destination);

        Assert.Equal(normalizedJson("""{"file_id":"F1"}"""), normalizedJson(_rig.Seen[0].Text));
        Assert.Equal(HttpMethod.Get, _rig.Seen[1].Method);
        Assert.Equal($"/file/bot{BotApiRig.TOKEN}/photos/file_3.jpg", _rig.Seen[1].Path);
        Assert.Equal("JPEG!", Encoding.UTF8.GetString(destination.ToArray()));
    }

    [Fact]
    public async Task Should_Stop_A_Download_At_The_Destination_Cap()
    {
        _rig.Reply(() => new HttpResponseMessage(HttpStatusCode.OK) { Content = new ByteArrayContent(new byte[64]) });
        using MemoryStream sink = new();
        await using CappingWriteStream capped = new(sink, 16);

        await Assert.ThrowsAnyAsync<Exception>(() => _rig.Client.DownloadFile("videos/big.mp4", capped));

        Assert.True(sink.Length <= 16);
    }

    [Theory]
    [InlineData("")]
    [InlineData("../bot999:other/getMe")]
    public async Task Should_Refuse_A_File_Path_Outside_The_File_Endpoint(string path)
    {
        await Assert.ThrowsAsync<ArgumentException>(() => _rig.Client.DownloadFile(path, new MemoryStream()));
        Assert.Empty(_rig.Seen);
    }

    [Fact]
    public async Task Should_Report_A_Refused_Download_With_Its_Status()
    {
        _rig.Reply(() => new HttpResponseMessage(HttpStatusCode.NotFound) { Content = new StringContent("missing") });

        ApiRequestException ex = await Assert.ThrowsAsync<ApiRequestException>(
            () => _rig.Client.DownloadFile("photos/gone.jpg", new MemoryStream()));

        Assert.Equal(404, ex.ErrorCode);
        Assert.DoesNotContain("SECRET", ex.ToString());
    }

    private static string normalizedJson(string json) => JsonSerializer.Serialize(JsonDocument.Parse(json).RootElement);
}
