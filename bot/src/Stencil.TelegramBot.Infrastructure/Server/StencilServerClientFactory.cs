using System.Net;
using System.Net.Security;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Llm.Wire;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Infrastructure.Net;

namespace Stencil.TelegramBot.Infrastructure.Server;

// Mirrors pystencil's ConnectionManager construction (verify=False ⇒ unverified SSL context).
public sealed class StencilServerClientFactory : IStencilServerClientFactory
{
    private const string _refusal = "That server address isn't allowed.";

    // One pooled SocketsHttpHandler per TLS choice: the clients are transient and never disposed,
    // so a per-call handler would leak its whole connection pool.
    private readonly Lazy<SocketsHttpHandler> _verifying;
    private readonly Lazy<SocketsHttpHandler> _insecure;
    private readonly Lazy<SocketsHttpHandler> _operator = new(() => GuardedConnect.Handler(null, _refusal));
    private readonly Lazy<HttpClient> _verifyingClient;
    private readonly Lazy<HttpClient> _insecureClient;
    private readonly BotOptions _options;

    // isBlockedAddress judges every address a server client dials, so a /connect-vetted host can
    // neither redirect nor rebind to one the vetting refused.
    public StencilServerClientFactory(BotOptions options, Func<IPAddress, bool>? isBlockedAddress = null)
    {
        _options = options;
        _verifying = new(() => GuardedConnect.Handler(isBlockedAddress, _refusal));
        _insecure = new(() => trustAnyCertificate(GuardedConnect.Handler(isBlockedAddress, _refusal)));
        _verifyingClient = new(() => serverClient(_verifying.Value));
        _insecureClient = new(() => serverClient(_insecure.Value));
    }

    // One HttpClient per TLS choice, shared by every server client built from it; it carries the
    // configured timeout so a slow server can't block a handler indefinitely.
    public IStencilServerClient Create(string url, string? token = null, bool verifyTls = true, string? credential = null,
        CredentialKind credentialKind = CredentialKind.NONE)
    {
        HttpClient http = (verifyTls ? _verifyingClient : _insecureClient).Value;
        return new HttpStencilServerClient(http, NormalizeUrl(url), token, credential, credentialKind)
        {
            MaxResponseBytes = _options.MaxServerResponseBytes,
            ProjectListLimit = _options.ProjectListLimit,
        };
    }

    public string NormalizeUrl(string url) => UrlNormalizer.Normalize(url);

    // For the LLM client, whose endpoint is the operator's own (often a loopback model), so it skips
    // the address guard but still never follows a redirect; a reply caps at ProvidersAsset.ReplyReadCap (§6.6).
    public HttpClient CreateHttpClient(TimeSpan timeout) =>
        new(_operator.Value, disposeHandler: false)
        {
            Timeout = timeout,
            MaxResponseContentBufferSize = ProvidersAsset.ReplyReadCap,
        };

    // For a stencil-server LLM endpoint the user connected: the server clients' guarded handler.
    public HttpClient CreateGuardedHttpClient(TimeSpan timeout) =>
        new(_verifying.Value, disposeHandler: false)
        {
            Timeout = timeout,
            MaxResponseContentBufferSize = ProvidersAsset.ReplyReadCap,
        };

    private HttpClient serverClient(SocketsHttpHandler handler) =>
        new(handler, disposeHandler: false) { Timeout = _options.ServerHttpTimeout };

    private static SocketsHttpHandler trustAnyCertificate(SocketsHttpHandler handler)
    {
        handler.SslOptions = new SslClientAuthenticationOptions
        {
            RemoteCertificateValidationCallback = static (_, _, _, _) => true,
        };
        return handler;
    }
}
