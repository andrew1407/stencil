using System.Text.Json.Serialization;

namespace Stencil.TelegramBot.Bot.Telegram.Api;

// The outgoing values: an inline keyboard, a chat action, a "/" menu entry.
public sealed class InlineKeyboardButton
{
    public string Text { get; set; } = "";

    // At most 64 bytes, the Bot API's cap.
    public string? CallbackData { get; set; }

    public static InlineKeyboardButton WithCallbackData(string text, string callbackData) =>
        new() { Text = text, CallbackData = callbackData };
}

public sealed class InlineKeyboardMarkup
{
    public InlineKeyboardMarkup(IEnumerable<IEnumerable<InlineKeyboardButton>> inlineKeyboard)
    {
        InlineKeyboard = inlineKeyboard.Select(row => row.ToArray()).ToArray();
    }

    public IEnumerable<IEnumerable<InlineKeyboardButton>> InlineKeyboard { get; }
}

[JsonConverter(typeof(JsonStringEnumConverter<ChatAction>))]
public enum ChatAction
{
    [JsonStringEnumMemberName("typing")]
    TYPING,
    [JsonStringEnumMemberName("upload_photo")]
    UPLOAD_PHOTO,
    [JsonStringEnumMemberName("upload_document")]
    UPLOAD_DOCUMENT,
    [JsonStringEnumMemberName("upload_video")]
    UPLOAD_VIDEO,
}

// Command is lowercase letters, digits and underscores, 1–32 characters; Description 1–256.
public sealed record MenuCommand(string Command, string Description);
