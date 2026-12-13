using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Application.Llm.Pictures;

// One kept reply picture or clip (llm-chat.md §14, §14.6), read far enough to know its size; a clip
// whose container does not say is 0x0, its size check skipped.
public sealed record ReplyPicture(string MediaType, byte[] Bytes, int Width, int Height)
{
    // A GIF, MP4 or WebM: sent as it came, acted on through its first frame.
    public bool IsClip => ProvidersAsset.ReplyImages.IsClip(MediaType);

    // The file extension its media type names, without the dot.
    public string Extension => MediaType switch
    {
        "image/jpeg" => "jpg",
        "image/webp" => "webp",
        "image/gif" => "gif",
        "video/mp4" => "mp4",
        "video/webm" => "webm",
        _ => "png",
    };

    // §14.4: one whose header does not read, or reads past replyImages.maxSide or maxPixels, is dropped
    // here; only an MP4 or WebM may keep an unread size.
    public static (IReadOnlyList<ReplyPicture> Kept, int Dropped) Settle(IReadOnlyList<LlmImage> images, ReplyImageCaps caps)
    {
        List<ReplyPicture> kept = new();
        foreach (LlmImage image in images)
        {
            byte[] bytes = Convert.FromBase64String(image.Base64Data);
            bool read = ClipSize.TryRead(image.MediaType, bytes, out int w, out int h);
            bool video = image.MediaType.StartsWith("video/", StringComparison.Ordinal);
            if (read ? !caps.PastSize(w, h) : video)
            {
                kept.Add(new ReplyPicture(image.MediaType, bytes, w, h));
            }
        }
        return (kept, images.Count - kept.Count);
    }
}
