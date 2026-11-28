using System.Text;
using System.Text.Json.Serialization;

namespace Stencil.TelegramBot.Bot.Telegram.Api;

// The one seam to Telegram: every Bot API method is a request object sent through SendRequest, so
// a test double records requests without a network.
public interface ITelegramBotClient
{
    Task<TResponse> SendRequest<TResponse>(RequestBase<TResponse> request, CancellationToken cancellationToken = default);

    Task DownloadFile(string filePath, Stream destination, CancellationToken cancellationToken = default);
}

public abstract class RequestBase<TResponse>
{
    protected RequestBase(string methodName)
    {
        MethodName = methodName;
    }

    [JsonIgnore]
    public string MethodName { get; }

    // Whether the request can be sent again after a 429: an upload only when its streams rewind.
    [JsonIgnore]
    public bool IsReplayable => CanReplay();

    // A virtual, not an overridable property: System.Text.Json drops [JsonIgnore] on an override.
    protected virtual bool CanReplay() => true;

    public virtual HttpContent ToHttpContent() =>
        new StringContent(ApiJson.Serialize(this, GetType()), Encoding.UTF8, "application/json");
}
