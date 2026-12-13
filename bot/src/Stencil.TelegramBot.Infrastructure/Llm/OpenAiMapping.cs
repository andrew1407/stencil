using System.Text.Json;
using System.Text.Json.Nodes;
using Stencil.TelegramBot.Domain.Serialization;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Infrastructure.Llm;

/// <summary>§6.2 openai-compat: <c>POST {baseUrl}/chat/completions</c>, optional bearer key,
/// images as <c>image_url</c> data-URI parts.</summary>
internal sealed class OpenAiMapping : IProviderMapping
{
    public string Url(LlmChatRequest request, LlmOptions options) =>
        options.BaseUrl.TrimEnd('/') + "/chat/completions";

    public string? Bearer(LlmChatRequest request, LlmOptions options) =>
        options.ApiKey.Length == 0 ? null : options.ApiKey;

    public JsonObject Body(LlmChatRequest request, LlmOptions options)
    {
        JsonArray messages = new() { new JsonObject { ["role"] = "system", ["content"] = request.System } };
        foreach (LlmMessage message in request.Messages)
        {
            messages.Add(new JsonObject { ["role"] = message.Role, ["content"] = content(message) });
        }
        return new JsonObject
        {
            ["model"] = options.Model,
            ["stream"] = false,
            ["messages"] = messages,
        };
    }

    private static JsonNode content(LlmMessage message)
    {
        if (message.Images.Count == 0)
        {
            return JsonValue.Create(message.Text);
        }
        JsonArray parts = new() { new JsonObject { ["type"] = "text", ["text"] = message.Text } };
        foreach (LlmImage image in message.Images)
        {
            parts.Add(new JsonObject
            {
                ["type"] = "image_url",
                ["image_url"] = new JsonObject { ["url"] = $"data:{image.MediaType};base64,{image.Base64Data}" },
            });
        }
        return parts;
    }

    public LlmReply Read(JsonElement root)
    {
        if (!root.TryGetProperty("choices", out JsonElement choices) || choices.ValueKind != JsonValueKind.Array
            || choices.GetArrayLength() == 0)
        {
            throw new LlmException(_noContent);
        }
        JsonElement choice = choices[0];
        ReplyImageCaps caps = ProvidersAsset.ReplyImages;
        JsonElement message = choice.TryGetProperty("message", out JsonElement m) ? m : default;
        (string? text, List<LlmImage?> pictures) = readMessage(message, caps);
        switch (JsonRead.ReadString(choice, "finish_reason"))
        {
            case "length":
                throw ProviderReply.Truncated();
            case "content_filter":
                throw new LlmException(
                    string.IsNullOrEmpty(text) ? "The AI declined the request." : $"The AI declined: {text}",
                    LlmFailure.REFUSAL);
        }
        LlmReply reply = ReplyImages.Keep(new LlmReply(text ?? ""), pictures, caps);
        // §6.6: a null content is a blank reply only when a picture was kept.
        return text is not null || reply.Images.Count > 0
            ? reply
            : throw new LlmException(_noContent);
    }

    private const string _noContent = "malformed response (no choices[0].message.content)";

    // The text (the string, or its text parts joined; null when neither) and the picture candidates:
    // content's image_url and video_url parts, then message.images[], each only a data: URL.
    private static (string? Text, List<LlmImage?> Pictures) readMessage(JsonElement message, ReplyImageCaps caps)
    {
        string? text = ReplyImages.StringOf(message, "content");
        List<LlmImage?> pictures = new();
        if (message.ValueKind == JsonValueKind.Object && message.TryGetProperty("content", out JsonElement content)
            && content.ValueKind == JsonValueKind.Array)
        {
            System.Text.StringBuilder joined = new();
            foreach (JsonElement part in content.EnumerateArray())
            {
                switch (ReplyImages.StringOf(part, "type"))
                {
                    case "text":
                        joined.Append(ReplyImages.StringOf(part, "text"));
                        break;
                    case "image_url" or "video_url":
                        pictures.Add(ReplyImages.OfUrl(mediaUrl(part), caps));
                        break;
                }
            }
            text = joined.ToString();
        }
        pictures.AddRange(ReplyImages.ListOf(message, "images").Select(p => ReplyImages.OfUrl(mediaUrl(p), caps)));
        return (text, pictures);
    }

    // image_url (video_url on a video_url part) is {url} or a bare string.
    private static string? mediaUrl(JsonElement part)
    {
        string key = ReplyImages.StringOf(part, "type") == "video_url" ? "video_url" : "image_url";
        return part.ValueKind == JsonValueKind.Object && part.TryGetProperty(key, out JsonElement url)
            ? url.ValueKind == JsonValueKind.String ? url.GetString() : ReplyImages.StringOf(url, "url")
            : null;
    }
}
