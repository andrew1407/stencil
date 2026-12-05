using System.Net.Sockets;
using Stencil.TelegramBot.Infrastructure.Net;

namespace Stencil.TelegramBot.Bot.Telegram.Api;

// The Bot API over the platform's HttpClient: POST https://api.telegram.org/bot<token>/<method>,
// files from /file/bot<token>/<path>. The token lives only in the request URI, never in a message.
public sealed class TelegramBotClient : ITelegramBotClient, IDisposable
{
    // A getUpdates page is at most 100 updates; a reply past this is refused rather than buffered.
    public const long MAX_REPLY_BYTES = 8 * 1024 * 1024;

    // Sends of one request in all: the first, then one after each flood wait.
    public const int MAX_ATTEMPTS = 3;

    // A flood wait up to this long is slept through and the request sent again.
    public static readonly TimeSpan RetryThreshold = TimeSpan.FromSeconds(60);

    private const string _root = "https://api.telegram.org";

    private readonly HttpClient _http;
    private readonly string _methodRoot;
    private readonly string _fileRoot;

    public TelegramBotClient(string token, HttpMessageHandler? handler = null)
    {
        checkTokenShape(token);
        _methodRoot = $"{_root}/bot{token}/";
        _fileRoot = $"{_root}/file/bot{token}/";
        _http = handler is null
            ? new HttpClient(new SocketsHttpHandler
            {
                AllowAutoRedirect = false,
                PooledConnectionIdleTimeout = TimeSpan.FromSeconds(30),
                PooledConnectionLifetime = TimeSpan.FromMinutes(5),
                ConnectCallback = connectWithKeepAliveAsync,
            })
            : new HttpClient(handler, disposeHandler: false);
        _http.Timeout = System.Threading.Timeout.InfiniteTimeSpan;
    }

    // One budget for a method call and its whole reply, a download's whole body included.
    public TimeSpan Timeout { get; set; } = TimeSpan.FromSeconds(100);

    public async Task<TResponse> SendRequest<TResponse>(RequestBase<TResponse> request, CancellationToken cancellationToken = default)
    {
        for (int attempt = 1; ; attempt++)
        {
            try
            {
                return await withinTimeout(deadline => sendOnce(request, deadline), cancellationToken).ConfigureAwait(false);
            }
            catch (ApiRequestException ex) when (ex.ErrorCode == 429 && ex.RetryAfter is int wait
                && TimeSpan.FromSeconds(wait) <= RetryThreshold && attempt < MAX_ATTEMPTS && request.IsReplayable)
            {
                await Task.Delay(TimeSpan.FromSeconds(wait), cancellationToken).ConfigureAwait(false);
            }
        }
    }

    public async Task DownloadFile(string filePath, Stream destination, CancellationToken cancellationToken = default)
    {
        if (string.IsNullOrEmpty(filePath) || filePath.Contains("..", StringComparison.Ordinal))
        {
            throw new ArgumentException("Telegram returned no usable file path", nameof(filePath));
        }
        using HttpRequestMessage message = new(HttpMethod.Get, _fileRoot + filePath);
        await withinTimeout(async deadline =>
        {
            using HttpResponseMessage response = await _http.SendAsync(message, HttpCompletionOption.ResponseHeadersRead, deadline)
                .ConfigureAwait(false);
            if (!response.IsSuccessStatusCode)
            {
                throw new ApiRequestException($"Telegram refused the file download (HTTP {(int)response.StatusCode})", (int)response.StatusCode);
            }
            await using Stream body = await response.Content.ReadAsStreamAsync(deadline).ConfigureAwait(false);
            await body.CopyToAsync(destination, deadline).ConfigureAwait(false);
            return true;
        }, cancellationToken).ConfigureAwait(false);
    }

    public void Dispose() => _http.Dispose();

    // "<digits>:<secret>" is the token's documented shape; anything else fails at start, not at the first call.
    private static void checkTokenShape(string token)
    {
        int colon = token.IndexOf(':');
        if (colon <= 0 || colon == token.Length - 1 || !long.TryParse(token.AsSpan(0, colon), out _)
            || token.AsSpan(colon + 1).IndexOfAny(" /?#") >= 0)
        {
            throw new ArgumentException("The bot token is not of the form <id>:<secret>", nameof(token));
        }
    }

    // A long poll waits silently on its socket: keepalive probes (15 s idle, then every 5 s, 3 misses)
    // fail a black-holed connection in about 30 s instead of at the 100 s timeout.
    private static async ValueTask<Stream> connectWithKeepAliveAsync(SocketsHttpConnectionContext context, CancellationToken ct)
    {
        Socket socket = new(SocketType.Stream, ProtocolType.Tcp) { NoDelay = true };
        try
        {
            socket.SetSocketOption(SocketOptionLevel.Socket, SocketOptionName.KeepAlive, true);
            try
            {
                socket.SetSocketOption(SocketOptionLevel.Tcp, SocketOptionName.TcpKeepAliveTime, 15);
                socket.SetSocketOption(SocketOptionLevel.Tcp, SocketOptionName.TcpKeepAliveInterval, 5);
                socket.SetSocketOption(SocketOptionLevel.Tcp, SocketOptionName.TcpKeepAliveRetryCount, 3);
            }
            catch (SocketException)
            {
            }
            await socket.ConnectAsync(context.DnsEndPoint, ct).ConfigureAwait(false);
            return new NetworkStream(socket, ownsSocket: true);
        }
        catch
        {
            socket.Dispose();
            throw;
        }
    }

    // Only the caller's token may unwind as a cancellation: a slow Telegram passing for a shutdown
    // would end the loop that awaited the call.
    private async Task<T> withinTimeout<T>(Func<CancellationToken, Task<T>> exchange, CancellationToken ct)
    {
        using CancellationTokenSource deadline = CancellationTokenSource.CreateLinkedTokenSource(ct);
        deadline.CancelAfter(Timeout);
        try
        {
            return await exchange(deadline.Token).ConfigureAwait(false);
        }
        catch (OperationCanceledException ex) when (!ct.IsCancellationRequested)
        {
            throw new TimeoutException(FormattableString.Invariant($"Telegram gave no reply within {Timeout.TotalSeconds:0.#} s"), ex);
        }
    }

    private async Task<TResponse> sendOnce<TResponse>(RequestBase<TResponse> request, CancellationToken ct)
    {
        using HttpRequestMessage message = new(HttpMethod.Post, _methodRoot + request.MethodName)
        {
            Content = request.ToHttpContent(),
        };
        using HttpResponseMessage response = await _http
            .SendAsync(message, HttpCompletionOption.ResponseHeadersRead, ct).ConfigureAwait(false);
        int status = (int)response.StatusCode;
        byte[] body = await CappedBody.ReadAsync(response.Content, MAX_REPLY_BYTES, ct).ConfigureAwait(false)
            ?? throw new ApiRequestException($"Telegram's reply exceeded {MAX_REPLY_BYTES} bytes", status);
        return ApiJson.ReadReply<TResponse>(body, status);
    }
}
