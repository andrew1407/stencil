namespace Stencil.TelegramBot.Infrastructure.Redis;

// The three string commands the session store needs.
public interface IRedisCommands
{
    Task<string?> GetAsync(string key, CancellationToken ct);

    Task SetAsync(string key, string value, CancellationToken ct);

    Task DeleteAsync(string key, CancellationToken ct);
}
