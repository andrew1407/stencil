using System.Text.Json.Serialization;

namespace Stencil.TelegramBot.Bot.Telegram.Api;

// The Bot API's incoming objects, holding only the fields the bot reads; snake_case on the wire
// (core.telegram.org/bots/api#available-types), unknown fields ignored.
public sealed class Update
{
    [JsonPropertyName("update_id")]
    public int Id { get; set; }

    public Message? Message { get; set; }

    public CallbackQuery? CallbackQuery { get; set; }
}

public sealed class Message
{
    public int MessageId { get; set; }

    public User? From { get; set; }

    public Chat Chat { get; set; } = default!;

    public string? Text { get; set; }

    public string? Caption { get; set; }

    public string? MediaGroupId { get; set; }

    public PhotoSize[]? Photo { get; set; }

    public Video? Video { get; set; }

    public Document? Document { get; set; }

    public Message? ReplyToMessage { get; set; }
}

public sealed class Chat
{
    public long Id { get; set; }
}

public sealed class User
{
    public long Id { get; set; }

    public string? Username { get; set; }
}

public sealed class CallbackQuery
{
    public string Id { get; set; } = "";

    public User From { get; set; } = default!;

    public Message? Message { get; set; }

    public string? Data { get; set; }
}
