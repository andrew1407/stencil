namespace Stencil.TelegramBot.Bot.Telegram.Api;

// Incoming file descriptors and the outgoing upload: an InputFile travels as a multipart part,
// never through JSON.
public sealed class PhotoSize
{
    public string FileId { get; set; } = "";
}

public sealed class Document
{
    public string FileId { get; set; } = "";

    public string? FileName { get; set; }

    public string? MimeType { get; set; }
}

public sealed class Video
{
    public string FileId { get; set; } = "";

    public string? FileName { get; set; }
}

// The getFile reply; FilePath is what the file endpoint downloads.
public sealed class TGFile
{
    public string? FilePath { get; set; }
}

// Origin is where a retried upload rewinds to; -1 for a stream that cannot seek.
public sealed class InputFile
{
    private InputFile(Stream content, string? fileName)
    {
        Content = content;
        FileName = fileName;
        Origin = content.CanSeek ? content.Position : -1;
    }

    public Stream Content { get; }

    public string? FileName { get; }

    internal long Origin { get; }

    internal bool IsRewindable => Origin >= 0;

    public static InputFile FromStream(Stream stream, string? fileName = null) => new(stream, fileName);
}

public sealed class InputMediaPhoto(InputFile media)
{
    public InputFile Media { get; } = media;

    public string? Caption { get; set; }
}
