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
        return reply.Result!;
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
