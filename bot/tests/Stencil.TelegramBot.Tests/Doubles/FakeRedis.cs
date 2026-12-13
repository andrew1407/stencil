using Stencil.TelegramBot.Infrastructure.Redis;

namespace Stencil.TelegramBot.Tests.Doubles;

/// <summary>A one-keyspace Redis behind the session store: string get, set and delete over a dictionary.</summary>
public sealed class FakeRedis(bool hang = false) : IRedisCommands
{
    /// <summary>The stored values by key.</summary>
    public Dictionary<string, string> Values { get; } = new();

    /// <summary>How many GETs and SETs reached the keyspace.</summary>
    public int Gets { get; private set; }

    public int Sets { get; private set; }

    // hang: every command stays pending until cancelled, as against a Redis that stopped answering.
    private async Task stallAsync(CancellationToken ct)
    {
        if (hang)
        {
            await Task.Delay(Timeout.Infinite, ct);
        }
    }

    public async Task<string?> GetAsync(string key, CancellationToken ct)
    {
        await stallAsync(ct);
        Gets++;
        return Values.TryGetValue(key, out string? value) ? value : null;
    }

    public async Task SetAsync(string key, string value, CancellationToken ct)
    {
        await stallAsync(ct);
        Sets++;
        Values[key] = value;
    }

    public async Task DeleteAsync(string key, CancellationToken ct)
    {
        await stallAsync(ct);
        Values.Remove(key);
    }
}
