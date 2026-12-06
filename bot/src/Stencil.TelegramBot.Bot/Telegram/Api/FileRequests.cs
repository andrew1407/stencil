using System.Text.Json.Nodes;
using System.Text.Json.Serialization;

namespace Stencil.TelegramBot.Bot.Telegram.Api;

// The upload methods: a multipart body whose file part streams from the caller's open stream. File
// is not `required`: System.Text.Json refuses a required member it ignores.
public abstract class UploadRequest(string methodName, string part) : RequestBase<Message>(methodName)
{
    public required long ChatId { get; init; }

    [JsonIgnore]
    public InputFile File { get; init; } = default!;

    public string? Caption { get; init; }

    public InlineKeyboardMarkup? ReplyMarkup { get; init; }

    protected override bool CanReplay() => File.IsRewindable;

    public override HttpContent ToHttpContent() => MultipartBody.Build(this, [(part, File)]);
}

public sealed class SendPhotoRequest() : UploadRequest("sendPhoto", "photo");

public sealed class SendDocumentRequest() : UploadRequest("sendDocument", "document");

// A GIF (or a soundless H.264 MP4) that plays looped inline in the chat.
public sealed class SendAnimationRequest() : UploadRequest("sendAnimation", "animation");

// An MP4 the chat plays as a video; Telegram's clients play no other container, so WebM goes as a document.
public sealed class SendVideoRequest() : UploadRequest("sendVideo", "video");

// Each item's media names its part as attach://file{i}; an album is 2–10 items.
public sealed class SendMediaGroupRequest() : RequestBase<Message[]>("sendMediaGroup")
{
    public required long ChatId { get; init; }

    [JsonIgnore]
    public IReadOnlyList<InputMediaPhoto> Media { get; init; } = [];

    protected override bool CanReplay() => Media.All(m => m.Media.IsRewindable);

    public override HttpContent ToHttpContent()
    {
        JsonArray media = new();
        for (int i = 0; i < Media.Count; i++)
        {
            JsonObject item = new() { ["type"] = "photo", ["media"] = $"attach://file{i}" };
            if (Media[i].Caption is string caption)
            {
                item["caption"] = caption;
            }
            media.Add(item);
        }
        return MultipartBody.Build(
            this, Media.Select((m, i) => ($"file{i}", m.Media)).ToArray(), ("media", media.ToJsonString()));
    }
}
