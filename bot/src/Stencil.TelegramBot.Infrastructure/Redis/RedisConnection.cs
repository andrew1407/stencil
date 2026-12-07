using System.Net.Security;
using System.Net.Sockets;
using System.Security.Authentication;

namespace Stencil.TelegramBot.Infrastructure.Redis;

// One Redis connection: dialled, TLS-wrapped for rediss://, authenticated and switched to its database
// before anything else is sent. One command at a time; the caller serializes.
public sealed class RedisConnection : IAsyncDisposable
{
    private readonly TcpClient _tcp;
    private readonly Stream _stream;
    private readonly RespWire _wire;

    private RedisConnection(TcpClient tcp, Stream stream)
    {
        _tcp = tcp;
        _stream = stream;
        _wire = new RespWire(stream);
    }

    public static async Task<RedisConnection> OpenAsync(RedisEndpoint endpoint, CancellationToken ct)
    {
        TcpClient tcp = new() { NoDelay = true };
        Stream? stream = null;
        try
        {
            await tcp.ConnectAsync(endpoint.Host, endpoint.Port, ct).ConfigureAwait(false);
            stream = tcp.GetStream();
            if (endpoint.Tls)
            {
                SslStream tls = new(stream, leaveInnerStreamOpen: false);
                stream = tls;
                SslClientAuthenticationOptions options = new()
                {
                    TargetHost = endpoint.Host,
                    EnabledSslProtocols = SslProtocols.Tls12 | SslProtocols.Tls13,
                };
                await tls.AuthenticateAsClientAsync(options, ct).ConfigureAwait(false);
            }
            RedisConnection connection = new(tcp, stream);
            await connection.handshakeAsync(endpoint, ct).ConfigureAwait(false);
            return connection;
        }
        catch
        {
            stream?.Dispose();
            tcp.Dispose();
            throw;
        }
    }

    private async Task handshakeAsync(RedisEndpoint endpoint, CancellationToken ct)
    {
        if (endpoint.Password.Length > 0)
        {
            string[] auth = endpoint.User.Length > 0
                ? ["AUTH", endpoint.User, endpoint.Password]
                : ["AUTH", endpoint.Password];
            await RunAsync(auth, ct).ConfigureAwait(false);
        }
        if (endpoint.Database != 0)
        {
            await RunAsync(["SELECT", endpoint.Database.ToString(System.Globalization.CultureInfo.InvariantCulture)], ct)
                .ConfigureAwait(false);
        }
    }

    // Sends one command and reads its reply; a '-' reply throws RedisServerException and leaves the
    // connection usable, anything else thrown leaves it broken.
    public async Task<RespReply> RunAsync(string[] args, CancellationToken ct)
    {
        await _stream.WriteAsync(RespWire.Encode(args), ct).ConfigureAwait(false);
        await _stream.FlushAsync(ct).ConfigureAwait(false);
        RespReply reply = await _wire.ReadAsync(ct).ConfigureAwait(false);
        return reply.Kind == '-' ? throw new RedisServerException(reply.Text ?? "") : reply;
    }

    public ValueTask DisposeAsync()
    {
        _stream.Dispose();
        _tcp.Dispose();
        return ValueTask.CompletedTask;
    }
}
