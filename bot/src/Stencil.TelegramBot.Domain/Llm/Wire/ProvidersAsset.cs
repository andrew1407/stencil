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

    // attachments.mediaTypes (§7) — each attachable extension, lowercase without its dot, to its media type.
    public static IReadOnlyDictionary<string, string> AttachmentMediaTypes => _parsed.Value.AttachmentMediaTypes;

    private sealed record Parsed(string Ollama, string OpenAiCompat, int ChatSeconds, long ReplyMaxBytes,
        IReadOnlyDictionary<string, string> AttachmentMediaTypes);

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
                .ToDictionary(static p => p.Name, static p => p.Value.GetString()!, StringComparer.Ordinal));
    }
}
