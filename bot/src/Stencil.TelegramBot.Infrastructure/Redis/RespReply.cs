namespace Stencil.TelegramBot.Infrastructure.Redis;

// One RESP2 reply. Kind is its type byte: '+', '-', ':', '$' or '*'; Text carries a simple string, an
// error or a bulk, Number an integer, Elements an array, and IsNull the null bulk or array.
public sealed record RespReply(char Kind, string? Text = null, long Number = 0, bool IsNull = false,
    IReadOnlyList<RespReply>? Elements = null);

// A '-' reply: Redis refused the command, and the connection stays usable.
public sealed class RedisServerException(string message) : Exception(message);

// A reply that is not RESP2, or a stream that ended inside one; the connection is discarded.
public sealed class RedisProtocolException(string message) : IOException(message);
