using System.Net;
using System.Text;
using System.Text.Json;
using Stencil.TelegramBot.Infrastructure.Llm;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Tests.Llm.Wire;

/// <summary>The shared rig for the <see cref="HttpLlmClient"/> wire suites: a client over a captured-request mock handler (no network), the canonical three-message request, and the captured body as JSON.</summary>
internal static class LlmWireRig
{
    internal static HttpLlmClient Client(CannedHttpMessageHandler handler, LlmOptions options) =>
        new(new HttpClient(handler), options);

    internal static LlmChatRequest Request(LlmImage? image = null, string? serverUrl = null, string? serverToken = null) =>
        new()
        {
            System = "SYSTEM PROMPT",
            Messages =
            [
                new LlmMessage(LlmMessage.ROLE_USER, "hello", image is null ? [] : [image]),
                new LlmMessage(LlmMessage.ROLE_ASSISTANT, "prior reply"),
                new LlmMessage(LlmMessage.ROLE_USER, "again"),
            ],
            ServerUrl = serverUrl,
            ServerToken = serverToken,
        };

    // A corpus case's errorResponse: a JSON body, or a string body served as text/html.
    internal static HttpResponseMessage ErrorResponse(JsonElement spec)
    {
        var status = (HttpStatusCode)spec.GetProperty("status").GetInt32();
        JsonElement body = spec.GetProperty("body");
        return body.ValueKind == JsonValueKind.String
            ? new HttpResponseMessage(status)
            {
                Content = new StringContent(body.GetString()!, Encoding.UTF8, "text/html"),
            }
            : CannedHttpMessageHandler.Json(body.GetRawText(), status);
    }

    internal static List<LlmMessage> ParseMessages(JsonElement messages)
    {
        List<LlmMessage> parsed = new();
        foreach (JsonElement m in messages.EnumerateArray())
        {
            List<LlmImage> images = new();
            if (m.TryGetProperty("images", out JsonElement list))
            {
                foreach (JsonElement image in list.EnumerateArray())
                {
                    images.Add(new LlmImage(
                        image.GetProperty("mediaType").GetString()!,
                        image.GetProperty("data").GetString()!));
                }
            }
            parsed.Add(new LlmMessage(
                m.GetProperty("role").GetString()!, m.GetProperty("text").GetString()!, images));
        }
        return parsed;
    }
}
