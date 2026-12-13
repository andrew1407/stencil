namespace Stencil.TelegramBot.Bot.Telegram.Api;

// The call-site spelling of each method: one line that builds its request and sends it through
// ITelegramBotClient.SendRequest, so a double sees every call as a request object.
public static class BotApi
{
    // sendMessage's text cap, in UTF-16 units.
    public const int MAX_MESSAGE_CHARS = 4096;

    // A text past the cap goes out in parts, cut after the last line break (else space) that fits and
    // never inside a surrogate pair; the keyboard rides the last part, whose Message is returned.
    public static async Task<Message> SendMessage(this ITelegramBotClient bot, long chatId, string text,
        InlineKeyboardMarkup? replyMarkup = null, CancellationToken cancellationToken = default)
    {
        while (text.Length > MAX_MESSAGE_CHARS)
        {
            int cut = cutOf(text);
            if (!string.IsNullOrWhiteSpace(text[..cut]))
            {
                await bot.SendRequest(new SendMessageRequest { ChatId = chatId, Text = text[..cut] }, cancellationToken).ConfigureAwait(false);
            }
            text = text[cut..];
        }
        return await bot.SendRequest(new SendMessageRequest { ChatId = chatId, Text = text, ReplyMarkup = replyMarkup }, cancellationToken)
            .ConfigureAwait(false);
    }

    private static int cutOf(string text)
    {
        int at = text.LastIndexOf('\n', MAX_MESSAGE_CHARS - 1);
        if (at <= 0)
        {
            at = text.LastIndexOf(' ', MAX_MESSAGE_CHARS - 1);
        }
        return at > 0 ? at + 1 : MAX_MESSAGE_CHARS - (char.IsLowSurrogate(text[MAX_MESSAGE_CHARS]) ? 1 : 0);
    }

    public static Task<Message> EditMessageText(this ITelegramBotClient bot, long chatId, int messageId, string text,
        InlineKeyboardMarkup? replyMarkup = null, CancellationToken cancellationToken = default) =>
        bot.SendRequest(
            new EditMessageTextRequest { ChatId = chatId, MessageId = messageId, Text = text, ReplyMarkup = replyMarkup },
            cancellationToken);

    public static Task<Message> EditMessageReplyMarkup(this ITelegramBotClient bot, long chatId, int messageId,
        InlineKeyboardMarkup? replyMarkup = null, CancellationToken cancellationToken = default) =>
        bot.SendRequest(
            new EditMessageReplyMarkupRequest { ChatId = chatId, MessageId = messageId, ReplyMarkup = replyMarkup },
            cancellationToken);

    public static Task<bool> DeleteMessage(this ITelegramBotClient bot, long chatId, int messageId,
        CancellationToken cancellationToken = default) =>
        bot.SendRequest(new DeleteMessageRequest { ChatId = chatId, MessageId = messageId }, cancellationToken);

    // False when Telegram refuses the indicator: that is never why a reply goes unsent.
    public static async Task<bool> SendChatAction(this ITelegramBotClient bot, long chatId, ChatAction action,
        CancellationToken cancellationToken = default)
    {
        try
        {
            return await bot.SendRequest(new SendChatActionRequest { ChatId = chatId, Action = action }, cancellationToken);
        }
        catch (ApiRequestException)
        {
            return false;
        }
    }

    public static Task<bool> AnswerCallbackQuery(this ITelegramBotClient bot, string callbackQueryId, string? text = null,
        CancellationToken cancellationToken = default) =>
        bot.SendRequest(new AnswerCallbackQueryRequest { CallbackQueryId = callbackQueryId, Text = text }, cancellationToken);

    public static Task<Message> SendPhoto(this ITelegramBotClient bot, long chatId, InputFile photo, string? caption = null,
        InlineKeyboardMarkup? replyMarkup = null, CancellationToken cancellationToken = default) =>
        bot.SendRequest(
            new SendPhotoRequest { ChatId = chatId, File = photo, Caption = caption, ReplyMarkup = replyMarkup },
            cancellationToken);

    public static Task<Message> SendDocument(this ITelegramBotClient bot, long chatId, InputFile document,
        string? caption = null, InlineKeyboardMarkup? replyMarkup = null, CancellationToken cancellationToken = default) =>
        bot.SendRequest(
            new SendDocumentRequest { ChatId = chatId, File = document, Caption = caption, ReplyMarkup = replyMarkup },
            cancellationToken);

    public static Task<Message> SendAnimation(this ITelegramBotClient bot, long chatId, InputFile animation,
        string? caption = null, InlineKeyboardMarkup? replyMarkup = null, CancellationToken cancellationToken = default) =>
        bot.SendRequest(
            new SendAnimationRequest { ChatId = chatId, File = animation, Caption = caption, ReplyMarkup = replyMarkup },
            cancellationToken);

    public static Task<Message> SendVideo(this ITelegramBotClient bot, long chatId, InputFile video,
        string? caption = null, InlineKeyboardMarkup? replyMarkup = null, CancellationToken cancellationToken = default) =>
        bot.SendRequest(
            new SendVideoRequest { ChatId = chatId, File = video, Caption = caption, ReplyMarkup = replyMarkup },
            cancellationToken);

    public static Task<Message[]> SendMediaGroup(this ITelegramBotClient bot, long chatId,
        IEnumerable<InputMediaPhoto> media, CancellationToken cancellationToken = default) =>
        bot.SendRequest(new SendMediaGroupRequest { ChatId = chatId, Media = media.ToArray() }, cancellationToken);

    public static Task<User> GetMe(this ITelegramBotClient bot, CancellationToken cancellationToken = default) =>
        bot.SendRequest(new GetMeRequest(), cancellationToken);

    public static Task<bool> SetMyCommands(this ITelegramBotClient bot, IEnumerable<MenuCommand> commands,
        CancellationToken cancellationToken = default) =>
        bot.SendRequest(new SetMyCommandsRequest { Commands = commands.ToArray() }, cancellationToken);

    public static Task<TGFile> GetFile(this ITelegramBotClient bot, string fileId, CancellationToken cancellationToken = default) =>
        bot.SendRequest(new GetFileRequest { FileId = fileId }, cancellationToken);

    // getFile then the download; the destination enforces any size cap.
    public static async Task GetInfoAndDownloadFile(this ITelegramBotClient bot, string fileId, Stream destination,
        CancellationToken cancellationToken = default)
    {
        TGFile file = await bot.GetFile(fileId, cancellationToken).ConfigureAwait(false);
        await bot.DownloadFile(file.FilePath ?? "", destination, cancellationToken).ConfigureAwait(false);
    }
}
