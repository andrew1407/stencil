namespace Stencil.TelegramBot.Domain.Llm.Wire;

// providers.json → replyImages (llm-providers.md §6.6): MaxBytes is per decoded picture, MaxClipBytes per
// decoded clip (a ClipTypes type), MaxSide in pixels per side, MaxPixels in pixels in all, MediaTypes the types
// leading bytes may name, Mp4Brands the ftyp major brands an MP4 may carry.
public sealed record ReplyImageCaps(int MaxCount, long MaxBytes, int MaxSide, long MaxPixels, IReadOnlyList<string> MediaTypes,
    long MaxClipBytes, IReadOnlyList<string> ClipTypes, IReadOnlyList<string> Mp4Brands)
{
    // A GIF, MP4 or WebM rather than a still picture (llm-chat.md §14.6).
    public bool IsClip(string mediaType) => ClipTypes.Contains(mediaType, StringComparer.Ordinal);

    // Past maxSide on either side or maxPixels in all: dropped at decode (llm-chat.md §14.4).
    public bool PastSize(int width, int height) =>
        width > MaxSide || height > MaxSide || (long)width * height > MaxPixels;
}
