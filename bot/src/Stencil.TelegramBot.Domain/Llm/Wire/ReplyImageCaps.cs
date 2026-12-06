namespace Stencil.TelegramBot.Domain.Llm.Wire;

// providers.json → replyImages (llm-providers.md §6.6): MaxBytes is per decoded picture, MaxClipBytes per
// decoded clip (a ClipTypes type), MaxSide in pixels per side, MediaTypes the types leading bytes may name,
// Mp4Brands the ftyp major brands an MP4 may carry.
public sealed record ReplyImageCaps(int MaxCount, long MaxBytes, int MaxSide, IReadOnlyList<string> MediaTypes,
    long MaxClipBytes, IReadOnlyList<string> ClipTypes, IReadOnlyList<string> Mp4Brands)
{
    // A GIF, MP4 or WebM rather than a still picture (llm-chat.md §14.6).
    public bool IsClip(string mediaType) => ClipTypes.Contains(mediaType, StringComparer.Ordinal);
}
