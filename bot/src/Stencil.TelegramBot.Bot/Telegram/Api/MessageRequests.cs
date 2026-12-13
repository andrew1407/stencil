namespace Stencil.TelegramBot.Bot.Telegram.Api;

// The JSON-bodied Bot API methods the bot calls, one class per method, named as the API names it.
public sealed class SendMessageRequest() : RequestBase<Message>("sendMessage")
{
    public required long ChatId { get; init; }

    public required string Text { get; init; }

    public InlineKeyboardMarkup? ReplyMarkup { get; init; }
}

public sealed class EditMessageTextRequest() : RequestBase<Message>("editMessageText")
{
    public required long ChatId { get; init; }

    public required int MessageId { get; init; }

    public required string Text { get; init; }

    public InlineKeyboardMarkup? ReplyMarkup { get; init; }
}

// A null markup removes the keyboard.
public sealed class EditMessageReplyMarkupRequest() : RequestBase<Message>("editMessageReplyMarkup")
{
    public required long ChatId { get; init; }

    public required int MessageId { get; init; }

    public InlineKeyboardMarkup? ReplyMarkup { get; init; }
}

public sealed class DeleteMessageRequest() : RequestBase<bool>("deleteMessage")
{
    public required long ChatId { get; init; }

    public required int MessageId { get; init; }
}

public sealed class SendChatActionRequest() : RequestBase<bool>("sendChatAction")
{
    public required long ChatId { get; init; }

    public required ChatAction Action { get; init; }

    // An indicator is not worth a flood wait ahead of the reply it announces.
    protected override bool CanReplay() => false;
}

public sealed class AnswerCallbackQueryRequest() : RequestBase<bool>("answerCallbackQuery")
{
    public required string CallbackQueryId { get; init; }

    public string? Text { get; init; }

    // It only dismisses the tap's spinner, and a waited-out answer is past Telegram's window.
    protected override bool CanReplay() => false;
}

public sealed class GetMeRequest() : RequestBase<User>("getMe");

public sealed class SetMyCommandsRequest() : RequestBase<bool>("setMyCommands")
{
    public required IEnumerable<MenuCommand> Commands { get; init; }
}

public sealed class GetFileRequest() : RequestBase<TGFile>("getFile")
{
    public required string FileId { get; init; }
}

// Timeout is the long poll in seconds; Offset confirms every update below it.
public sealed class GetUpdatesRequest() : RequestBase<Update[]>("getUpdates")
{
    public int? Offset { get; init; }

    public int? Limit { get; init; }

    public int? Timeout { get; init; }

    public IReadOnlyList<string>? AllowedUpdates { get; init; }
}
