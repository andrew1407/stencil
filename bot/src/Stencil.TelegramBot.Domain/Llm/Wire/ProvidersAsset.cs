using System.Text.Json;

namespace Stencil.TelegramBot.Domain.Llm.Wire;

// Parsed once from the embedded common/config/llm/providers.json — never a second copy.
public static class ProvidersAsset
{
    private const string _resourceName = "Stencil.TelegramBot.Domain.Assets.providers.json";

    private static readonly Lazy<Parsed> _parsed = new(load);

    public static string OllamaBaseUrl => _parsed.Value.Ollama;

    public static string OpenAiCompatBaseUrl => _parsed.Value.OpenAiCompat;

    // timeouts.chatSeconds — the cross-surface chat deadline.
    public static int ChatTimeoutSeconds => _parsed.Value.ChatSeconds;

    // reply.maxBytes — the most one provider reply buffers, every surface's cap.
    public static long ReplyMaxBytes => _parsed.Value.ReplyMaxBytes;

    // §6.6: reply.maxBytes plus one maxClipBytes clip as base64 (4 × ⌈maxClipBytes / 3⌉), what a reply read buffers.
    public static long ReplyReadCap => ReplyMaxBytes + 4 * ((ReplyImages.MaxClipBytes + 2) / 3);

    // attachments.mediaTypes (§7) — each attachable extension, lowercase without its dot, to its media type.
    public static IReadOnlyDictionary<string, string> AttachmentMediaTypes => _parsed.Value.AttachmentMediaTypes;

    // replyImages (§6.6) — the pictures one reply may keep.
    public static ReplyImageCaps ReplyImages => _parsed.Value.ReplyImages;

    private sealed record Parsed(string Ollama, string OpenAiCompat, int ChatSeconds, long ReplyMaxBytes,
        IReadOnlyDictionary<string, string> AttachmentMediaTypes, ReplyImageCaps ReplyImages);

    private static Parsed load()
    {
        using Stream stream = typeof(ProvidersAsset).Assembly.GetManifestResourceStream(_resourceName)
            ?? throw new InvalidOperationException($"embedded resource {_resourceName} is missing");
        using JsonDocument doc = JsonDocument.Parse(stream);
        JsonElement providers = doc.RootElement.GetProperty("providers");
        return new Parsed(
            providers.GetProperty("ollama").GetProperty("defaultBaseUrl").GetString()!,
            providers.GetProperty("openai-compat").GetProperty("defaultBaseUrl").GetString()!,
            doc.RootElement.GetProperty("timeouts").GetProperty("chatSeconds").GetInt32(),
            doc.RootElement.GetProperty("reply").GetProperty("maxBytes").GetInt64(),
            doc.RootElement.GetProperty("attachments").GetProperty("mediaTypes").EnumerateObject()
                .ToDictionary(static p => p.Name, static p => p.Value.GetString()!, StringComparer.Ordinal),
            replyImages(doc.RootElement.GetProperty("replyImages")));
    }

    private static ReplyImageCaps replyImages(JsonElement caps) => new(
        caps.GetProperty("maxCount").GetInt32(),
        caps.GetProperty("maxBytes").GetInt64(),
        caps.GetProperty("maxSide").GetInt32(),
        caps.GetProperty("maxPixels").GetInt64(),
        strings(caps, "mediaTypes"),
        caps.GetProperty("maxClipBytes").GetInt64(),
        strings(caps, "clipTypes"),
        strings(caps, "mp4Brands"));

    private static string[] strings(JsonElement parent, string name) =>
        [.. parent.GetProperty(name).EnumerateArray().Select(static t => t.GetString()!)];
}
