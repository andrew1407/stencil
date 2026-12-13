using System.Text;
using System.Text.Json;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Serialization;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Infrastructure.Redis;

namespace Stencil.TelegramBot.Infrastructure.Sessions;

// One JSON value per user, with no expiry, in the Redis the Go server may share. It outlives a restart;
// it does not make the bot multi-instance, since UserGate and the update lanes are per-process. A caller's
// cancellation drops the connection mid-command, so a cancelled save may or may not have landed.
public sealed class RedisSessionStore : ISessionStore
{
    // What one GET can read back; a session past it sheds undo history until it fits.
    public const int MAX_SESSION_BYTES = RespWire.MAX_BULK_BYTES;

    private readonly IRedisCommands _redis;
    private readonly int _maxBytes;
    private readonly SessionCache _cache;

    public RedisSessionStore(IRedisCommands redis, int maxBytes = MAX_SESSION_BYTES, SessionCache? cache = null)
    {
        _redis = redis;
        _maxBytes = maxBytes;
        _cache = cache ?? new SessionCache();
    }

    // A command reads its session several times: the value is parsed once, then served from the cache
    // until a write or a reset. A value this store cannot read — corrupt, of another schema, or past the
    // reply cap — starts the user afresh, and is never cached, so the next save overwrites it.
    public async Task<UserSession> GetAsync(long userId, CancellationToken ct = default)
    {
        if (_cache.Find(userId) is UserSession cached)
        {
            return cached;
        }
        long epoch = _cache.Epoch;
        try
        {
            string? value = await _redis.GetAsync(keyFor(userId), ct).ConfigureAwait(false);
            if (!string.IsNullOrEmpty(value)
                && JsonSerializer.Deserialize<UserSession>(value, StencilJson.Options) is UserSession session
                && session.UserId == userId)
            {
                _cache.KeepRead(session, Encoding.UTF8.GetByteCount(value), epoch);
                return session;
            }
        }
        catch (Exception ex) when (ex is JsonException or RedisProtocolException { PastCap: true })
        {
            return new UserSession { UserId = userId };
        }
        return new UserSession { UserId = userId };
    }

    // A session equal to the one last read or written is already stored, so nothing is sent. Past the
    // reply cap the oldest snapshots go first, half at a time; with none left the save is refused: a
    // stored value past the cap could never be read back, and would lock the user out.
    public async Task SaveAsync(UserSession session, CancellationToken ct = default)
    {
        if (_cache.Find(session.UserId) is UserSession stored && stored.Equals(session))
        {
            return;
        }
        string json = StencilJson.Serialize(session);
        int bytes;
        while ((bytes = Encoding.UTF8.GetByteCount(json)) > _maxBytes)
        {
            if (session.EditHistory.Count + session.EditRedo.Count == 0)
            {
                throw new InvalidOperationException("That is more than one session can hold — the change was not stored.");
            }
            session = session with
            {
                EditHistory = [.. session.EditHistory.Skip((session.EditHistory.Count + 1) / 2)],
                EditRedo = [.. session.EditRedo.Skip((session.EditRedo.Count + 1) / 2)],
            };
            json = StencilJson.Serialize(session);
        }
        // Forgotten first: a write that fails or is cancelled may or may not have landed.
        _cache.Forget(session.UserId);
        await _redis.SetAsync(keyFor(session.UserId), json, ct).ConfigureAwait(false);
        _cache.KeepWritten(session, bytes);
    }

    public async Task ResetAsync(long userId, CancellationToken ct = default)
    {
        _cache.Forget(userId);
        await _redis.DeleteAsync(keyFor(userId), ct).ConfigureAwait(false);
    }

    private static string keyFor(long userId) => $"stencilbot:session:{userId}";
}
