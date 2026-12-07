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
    private readonly IRedisCommands _redis;

    public RedisSessionStore(IRedisCommands redis)
    {
        _redis = redis;
    }

    public async Task<UserSession> GetAsync(long userId, CancellationToken ct = default)
    {
        string? value = await _redis.GetAsync(keyFor(userId), ct).ConfigureAwait(false);
        if (string.IsNullOrEmpty(value))
        {
            return new UserSession { UserId = userId };
        }
        UserSession? session;
        try
        {
            session = JsonSerializer.Deserialize<UserSession>(value, StencilJson.Options);
        }
        catch (JsonException)
        {
            // A corrupt or older-schema value starts the user afresh; the next save overwrites it.
            return new UserSession { UserId = userId };
        }
        return session is not null && session.UserId == userId ? session : new UserSession { UserId = userId };
    }

    public async Task SaveAsync(UserSession session, CancellationToken ct = default)
    {
        string json = StencilJson.Serialize(session);
        await _redis.SetAsync(keyFor(session.UserId), json, ct).ConfigureAwait(false);
    }

    public async Task ResetAsync(long userId, CancellationToken ct = default)
    {
        await _redis.DeleteAsync(keyFor(userId), ct).ConfigureAwait(false);
    }

    private static string keyFor(long userId) => $"stencilbot:session:{userId}";
}
