using System.Text.Json;
using System.Text.Json.Serialization;

namespace Stencil.TelegramBot.Bot.Telegram.Api;

// The Bot API's JSON: snake_case names, nulls left out, and every reply wrapped in
// {ok, result, description, error_code, parameters.retry_after}.
public static class ApiJson
{
    public static readonly JsonSerializerOptions Options = new()
    {
        PropertyNamingPolicy = JsonNamingPolicy.SnakeCaseLower,
        DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull,
        Converters = { new UpdatePage() },
    };

    public static string Serialize(object value, Type type) => JsonSerializer.Serialize(value, type, Options);

    // An unreadable body or a reply that is not ok is an ApiRequestException carrying the HTTP status.
    public static TResponse ReadReply<TResponse>(byte[] body, int httpStatus)
    {
        Envelope<TResponse>? reply;
        try
        {
            reply = JsonSerializer.Deserialize<Envelope<TResponse>>(body, Options);
        }
        catch (JsonException)
        {
            reply = null;
        }
        if (reply is null)
        {
            throw new ApiRequestException($"Telegram replied with an unreadable body (HTTP {httpStatus})", httpStatus);
        }
        if (!reply.Ok)
        {
            throw new ApiRequestException(
                reply.Description ?? $"Telegram refused the request (HTTP {httpStatus})",
                reply.ErrorCode ?? httpStatus,
                reply.Parameters?.RetryAfter);
        }
        // An ok reply with no result would hand the caller a null it never expects.
        return reply.Result ?? throw new ApiRequestException($"Telegram replied with no result (HTTP {httpStatus})", httpStatus);
    }

    // A getUpdates page read update by update: one that does not bind keeps only its id, so the
    // poller's offset passes it; without an id the whole page is unreadable.
    private sealed class UpdatePage : JsonConverter<Update[]>
    {
        public override Update[] Read(ref Utf8JsonReader reader, Type type, JsonSerializerOptions options)
        {
            using JsonDocument page = JsonDocument.ParseValue(ref reader);
            return page.RootElement.ValueKind == JsonValueKind.Array
                ? [.. page.RootElement.EnumerateArray().Select(element => read(element, options))]
                : throw new JsonException("getUpdates answered no array");
        }

        private static Update read(JsonElement element, JsonSerializerOptions options)
        {
            try
            {
                return element.Deserialize<Update>(options) ?? throw new JsonException("a null update");
            }
            catch (JsonException) when (idOf(element) is int id)
            {
                return new Update { Id = id };
            }
        }

        private static int? idOf(JsonElement element) =>
            element.ValueKind == JsonValueKind.Object && element.TryGetProperty("update_id", out JsonElement id)
                && id.ValueKind == JsonValueKind.Number && id.TryGetInt32(out int n) ? n : null;

        public override void Write(Utf8JsonWriter writer, Update[] value, JsonSerializerOptions options) =>
            throw new NotSupportedException();
    }

    private sealed class Envelope<T>
    {
        public bool Ok { get; set; }

        public T? Result { get; set; }

        public string? Description { get; set; }

        public int? ErrorCode { get; set; }

        public ResponseParameters? Parameters { get; set; }
    }

    private sealed class ResponseParameters
    {
        public int? RetryAfter { get; set; }
    }
}

public sealed class ApiRequestException : Exception
{
    public ApiRequestException(string message, int errorCode, int? retryAfter = null)
        : base(message)
    {
        ErrorCode = errorCode;
        RetryAfter = retryAfter;
    }

    public int ErrorCode { get; }

    // Seconds Telegram asks a flood-limited caller to wait (error 429).
    public int? RetryAfter { get; }
}
