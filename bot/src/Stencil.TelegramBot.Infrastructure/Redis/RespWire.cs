using System.Globalization;
using System.Text;

namespace Stencil.TelegramBot.Infrastructure.Redis;

// RESP2, the Redis wire: a command is an array of bulk strings, a reply one typed value, read from a
// buffered stream. Both are pinned by common/fixtures/redis/, shared with the server's bus.
public sealed class RespWire
{
    // Caps on what one reply may make this process hold; Redis's own bulk limit is 512 MiB.
    public const int MAX_BULK_BYTES = 64 << 20;
    public const int MAX_ARRAY_LENGTH = 1 << 16;
    public const int MAX_DEPTH = 4;
    public const int MAX_LINE_BYTES = 64 << 10;

    private readonly Stream _stream;
    private readonly byte[] _buffer = new byte[MAX_LINE_BYTES];
    private int _start;
    private int _end;

    public RespWire(Stream stream)
    {
        _stream = stream;
    }

    public static byte[] Encode(params string[] args)
    {
        StringBuilder text = new();
        text.Append('*').Append(args.Length.ToString(CultureInfo.InvariantCulture)).Append("\r\n");
        foreach (string arg in args)
        {
            text.Append('$').Append(Encoding.UTF8.GetByteCount(arg).ToString(CultureInfo.InvariantCulture))
                .Append("\r\n").Append(arg).Append("\r\n");
        }
        return Encoding.UTF8.GetBytes(text.ToString());
    }

    public Task<RespReply> ReadAsync(CancellationToken ct) => readValueAsync(0, ct);

    private async Task<RespReply> readValueAsync(int depth, CancellationToken ct)
    {
        string line = await readLineAsync(ct).ConfigureAwait(false);
        if (line.Length == 0)
        {
            throw malformed("an empty line");
        }
        string body = line[1..];
        return line[0] switch
        {
            '+' or '-' => new RespReply(line[0], body),
            ':' => new RespReply(':', Number: parse(body, long.MinValue, long.MaxValue)),
            '$' => await readBulkAsync(parse(body, -1, MAX_BULK_BYTES), ct).ConfigureAwait(false),
            '*' => await readArrayAsync(parse(body, -1, MAX_ARRAY_LENGTH), depth, ct).ConfigureAwait(false),
            _ => throw malformed($"type '{line[0]}'"),
        };
    }

    private async Task<RespReply> readBulkAsync(long length, CancellationToken ct)
    {
        if (length == -1)
        {
            return new RespReply('$', IsNull: true);
        }
        byte[] bytes = new byte[length + 2];
        await readExactAsync(bytes, ct).ConfigureAwait(false);
        if (bytes[length] != '\r' || bytes[length + 1] != '\n')
        {
            throw malformed("a bulk without its CRLF");
        }
        return new RespReply('$', Encoding.UTF8.GetString(bytes, 0, (int)length));
    }

    private async Task<RespReply> readArrayAsync(long length, int depth, CancellationToken ct)
    {
        if (length == -1)
        {
            return new RespReply('*', IsNull: true);
        }
        if (depth >= MAX_DEPTH)
        {
            throw malformed("arrays nested too deep");
        }
        List<RespReply> elements = new((int)length);
        for (long i = 0; i < length; i++)
        {
            elements.Add(await readValueAsync(depth + 1, ct).ConfigureAwait(false));
        }
        return new RespReply('*', Elements: elements);
    }

    // One CRLF-terminated line without its CRLF; past MAX_LINE_BYTES, or ended by a bare LF, it is malformed.
    private async Task<string> readLineAsync(CancellationToken ct)
    {
        while (true)
        {
            int lf = Array.IndexOf(_buffer, (byte)'\n', _start, _end - _start);
            if (lf >= 0)
            {
                if (lf == _start || _buffer[lf - 1] != '\r')
                {
                    throw malformed("a line without CR");
                }
                string line = Encoding.UTF8.GetString(_buffer, _start, lf - 1 - _start);
                _start = lf + 1;
                return line;
            }
            compact();
            if (_end == _buffer.Length)
            {
                throw malformed("a line past the cap");
            }
            await fillAsync(ct).ConfigureAwait(false);
        }
    }

    private async Task readExactAsync(byte[] into, CancellationToken ct)
    {
        int taken = Math.Min(into.Length, _end - _start);
        Array.Copy(_buffer, _start, into, 0, taken);
        _start += taken;
        if (taken < into.Length)
        {
            await _stream.ReadExactlyAsync(into.AsMemory(taken), ct).ConfigureAwait(false);
        }
    }

    private void compact()
    {
        Array.Copy(_buffer, _start, _buffer, 0, _end - _start);
        _end -= _start;
        _start = 0;
    }

    private async Task fillAsync(CancellationToken ct)
    {
        int read = await _stream.ReadAsync(_buffer.AsMemory(_end), ct).ConfigureAwait(false);
        if (read == 0)
        {
            throw new RedisProtocolException("Redis closed the connection mid-reply");
        }
        _end += read;
    }

    private static long parse(string digits, long min, long max) =>
        long.TryParse(digits, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out long n) && n >= min && n <= max
            ? n
            : throw malformed("a length or integer out of range");

    private static RedisProtocolException malformed(string what) => new($"malformed Redis reply: {what}");
}
