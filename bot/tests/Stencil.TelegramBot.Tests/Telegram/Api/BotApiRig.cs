using System.Net;
using System.Net.Http.Headers;
using System.Text;
using System.Text.RegularExpressions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Tests.Doubles;

namespace Stencil.TelegramBot.Tests.Telegram.Api;

/// <summary>A <see cref="TelegramBotClient"/> over a canned handler that answers each call from a queue and records every request it saw.</summary>
public sealed partial class BotApiRig : IDisposable
{
    public const string TOKEN = "123456:SECRET-token_value";

    private readonly Queue<Func<HttpResponseMessage>> _replies = new();

    public BotApiRig()
    {
        Handler = new CannedHttpMessageHandler((request, body) =>
        {
            Seen.Add(new SeenRequest(request.Method, request.RequestUri!.AbsolutePath, request.Content?.Headers.ContentType, body));
            return _replies.Count > 0 ? _replies.Dequeue()() : Ok(defaultResult(request.RequestUri.AbsolutePath));
        });
        Client = new TelegramBotClient(TOKEN, Handler);
    }

    public CannedHttpMessageHandler Handler { get; }

    public TelegramBotClient Client { get; }

    public List<SeenRequest> Seen { get; } = [];

    public BotApiRig Reply(string json, HttpStatusCode status = HttpStatusCode.OK)
    {
        _replies.Enqueue(() => CannedHttpMessageHandler.Json(json, status));
        return this;
    }

    public BotApiRig Reply(Func<HttpResponseMessage> reply)
    {
        _replies.Enqueue(reply);
        return this;
    }

    // What the method returns when a test queued nothing: a message, an album, or true.
    private static string defaultResult(string path) =>
        path.EndsWith("/sendMediaGroup", StringComparison.Ordinal) ? """[{"message_id":1,"chat":{"id":1}}]"""
        : path.Contains("/send", StringComparison.Ordinal) && !path.EndsWith("/sendChatAction", StringComparison.Ordinal)
            || path.Contains("/editMessage", StringComparison.Ordinal) ? """{"message_id":1,"chat":{"id":1}}"""
        : "true";

    public static HttpResponseMessage Ok(string resultJson) =>
        CannedHttpMessageHandler.Json($"{{\"ok\":true,\"result\":{resultJson}}}");

    public BotApiRig ReplyOk(string resultJson) => Reply($"{{\"ok\":true,\"result\":{resultJson}}}");

    public void Dispose()
    {
        Client.Dispose();
        Handler.Dispose();
    }

    public sealed record SeenRequest(HttpMethod Method, string Path, MediaTypeHeaderValue? ContentType, byte[] Body)
    {
        public string Text => Encoding.UTF8.GetString(Body);

        /// <summary>The multipart body as name → (file name, value), in part order.</summary>
        public Dictionary<string, (string? FileName, string Value)> Parts()
        {
            string boundary = ContentType!.Parameters.Single(p => p.Name == "boundary").Value!.Trim('"');
            Dictionary<string, (string?, string)> parts = new();
            foreach (string section in Text.Split("--" + boundary))
            {
                int split = section.IndexOf("\r\n\r\n", StringComparison.Ordinal);
                if (split < 0)
                {
                    continue;
                }
                string headers = section[..split];
                string value = section[(split + 4)..];
                value = value.EndsWith("\r\n", StringComparison.Ordinal) ? value[..^2] : value;
                Match file = fileName().Match(headers);
                parts[partName().Match(headers).Groups[1].Value] = (file.Success ? file.Groups[1].Value : null, value);
            }
            return parts;
        }
    }

    /// <summary>A reply body that never arrives: every read waits until its token cancels.</summary>
    public sealed class StalledStream : MemoryStream
    {
        public override async ValueTask<int> ReadAsync(Memory<byte> buffer, CancellationToken cancellationToken = default)
        {
            await Task.Delay(Timeout.Infinite, cancellationToken);
            return 0;
        }
    }

    [GeneratedRegex(@"; name=""?([^"";\r\n]+)""?")]
    private static partial Regex partName();

    [GeneratedRegex(@"; filename=""?([^"";\r\n]+)""?")]
    private static partial Regex fileName();
}
