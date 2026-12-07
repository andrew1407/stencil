using System.Globalization;

namespace Stencil.TelegramBot.Infrastructure.Redis;

// REDIS_URL, read as common/fixtures/redis/urls.json pins it for this bot and the Go server:
// redis://[user:password@]host[:port][/db], and its TLS twin rediss://.
public sealed record RedisEndpoint(string Host, int Port, bool Tls, string User, string Password, int Database)
{
    public const int DEFAULT_PORT = 6379;

    // The ArgumentException message never quotes the value — it may carry a password.
    public static RedisEndpoint Parse(string value)
    {
        string raw = value.Trim();
        bool tls = raw.StartsWith("rediss://", StringComparison.OrdinalIgnoreCase);
        if (!tls && !raw.StartsWith("redis://", StringComparison.OrdinalIgnoreCase))
        {
            throw invalid();
        }
        if (!Uri.TryCreate(raw, UriKind.Absolute, out Uri? uri) || uri.Host.Length == 0
            || uri.Query.Length > 0 || uri.Fragment.Length > 0)
        {
            throw invalid();
        }
        int database = 0;
        string path = uri.AbsolutePath.Trim('/');
        if (path.Length > 0 && !int.TryParse(path, NumberStyles.None, CultureInfo.InvariantCulture, out database))
        {
            throw invalid();
        }
        string userInfo = uri.UserInfo;
        int split = userInfo.IndexOf(':');
        string user = Uri.UnescapeDataString(split < 0 ? userInfo : userInfo[..split]);
        string password = split < 0 ? "" : Uri.UnescapeDataString(userInfo[(split + 1)..]);
        string host = uri.Host.Trim('[', ']');
        return new RedisEndpoint(host, uri.Port < 0 ? DEFAULT_PORT : uri.Port, tls, user, password, database);
    }

    // A record's own ToString would print the password.
    public override string ToString() => $"{(Tls ? "rediss" : "redis")}://{Host}:{Port}/{Database}";

    private static ArgumentException invalid() =>
        new("REDIS_URL must be a redis://[user:password@]host[:port][/db] URL (rediss:// for TLS)");
}
