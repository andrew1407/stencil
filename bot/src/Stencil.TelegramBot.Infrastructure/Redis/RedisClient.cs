namespace Stencil.TelegramBot.Infrastructure.Redis;

// One lazily opened connection, one command at a time. A command that fails on the wire drops the
// connection and is retried once on a fresh one (GET, SET and DEL repeat safely); a cancelled or timed-out
// command drops it too, since its reply may still be in flight. The connection closes on dispose.
public sealed class RedisClient(RedisEndpoint endpoint, TimeSpan? timeout = null) : IRedisCommands, IAsyncDisposable
{
    public static readonly TimeSpan DEFAULT_TIMEOUT = TimeSpan.FromSeconds(5);

    private readonly TimeSpan _timeout = timeout ?? DEFAULT_TIMEOUT;
    private readonly SemaphoreSlim _gate = new(1, 1);
    private readonly CancellationTokenSource _disposed = new();
    private RedisConnection? _connection;

    public async Task<string?> GetAsync(string key, CancellationToken ct)
    {
        RespReply reply = await runAsync(["GET", key], ct).ConfigureAwait(false);
        return reply.IsNull ? null : reply.Text;
    }

    public Task SetAsync(string key, string value, CancellationToken ct) => runAsync(["SET", key, value], ct);

    public Task DeleteAsync(string key, CancellationToken ct) => runAsync(["DEL", key], ct);

    private async Task<RespReply> runAsync(string[] args, CancellationToken ct)
    {
        await _gate.WaitAsync(ct).ConfigureAwait(false);
        try
        {
            using CancellationTokenSource bounded = CancellationTokenSource.CreateLinkedTokenSource(ct, _disposed.Token);
            bounded.CancelAfter(_timeout);
            try
            {
                bool reused = _connection is not null;
                try
                {
                    return await sendAsync(args, bounded.Token).ConfigureAwait(false);
                }
                catch (IOException) when (reused && !bounded.IsCancellationRequested)
                {
                    await dropAsync().ConfigureAwait(false);
                    return await sendAsync(args, bounded.Token).ConfigureAwait(false);
                }
            }
            catch (OperationCanceledException) when (!ct.IsCancellationRequested && !_disposed.IsCancellationRequested)
            {
                await dropAsync().ConfigureAwait(false);
                throw new TimeoutException($"Redis did not answer within {_timeout.TotalSeconds:0} s");
            }
            catch (Exception ex) when (ex is not RedisServerException)
            {
                await dropAsync().ConfigureAwait(false);
                throw;
            }
        }
        finally
        {
            _gate.Release();
        }
    }

    private async Task<RespReply> sendAsync(string[] args, CancellationToken ct)
    {
        _connection ??= await RedisConnection.OpenAsync(endpoint, ct).ConfigureAwait(false);
        return await _connection.RunAsync(args, ct).ConfigureAwait(false);
    }

    private async Task dropAsync()
    {
        if (_connection is { } connection)
        {
            _connection = null;
            await connection.DisposeAsync().ConfigureAwait(false);
        }
    }

    public async ValueTask DisposeAsync()
    {
        if (_disposed.IsCancellationRequested)
        {
            return;
        }
        _disposed.Cancel();
        await _gate.WaitAsync().ConfigureAwait(false);
        try
        {
            await dropAsync().ConfigureAwait(false);
        }
        finally
        {
            _gate.Release();
        }
    }
}
