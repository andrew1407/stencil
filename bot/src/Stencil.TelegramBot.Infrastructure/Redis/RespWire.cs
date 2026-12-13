using System.Globalization;
using System.Text;

namespace Stencil.TelegramBot.Infrastructure.Redis;

// RESP2, the Redis wire: a command is an array of bulk strings, a reply one typed value, read from a
// buffered stream. Both are pinned by common/fixtures/redis/, shared with the server's bus.
public sealed class RespWire
{
    // Caps on what one reply may make this process hold; Redis's own bulk limit is 512 MiB. MAX_REPLY_BYTES
    // counts every wire byte of one reply: a bulk at its cap, with room for its header and the frames around it.
    public const int MAX_BULK_BYTES = 64 << 20;
    public const int MAX_ARRAY_LENGTH = 1 << 16;
    public const int MAX_DEPTH = 4;
    public const int MAX_LINE_BYTES = 64 << 10;
    public const int MAX_REPLY_BYTES = MAX_BULK_BYTES + MAX_LINE_BYTES;
    private const int GROW_FROM = 4 << 10;
    private const int GROW_ELEMENTS = 64;

    private readonly Stream _stream;
    private readonly byte[] _buffer = new byte[MAX_LINE_BYTES];
    private int _start;
    private int _end;
    private long _left;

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

    public Task<RespReply> ReadAsync(CancellationToken ct)
    {
        _left = MAX_REPLY_BYTES;
        return readValueAsync(0, ct);
    }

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
            '$' => await readBulkAsync(bulkLength(body), ct).ConfigureAwait(false),
            '*' => await readArrayAsync(arrayLength(body), depth, ct).ConfigureAwait(false),
            _ => throw malformed($"type '{line[0]}'"),
        };
    }

    // Neither a bulk nor an array reserves its declared length: memory is taken as the bytes arrive, so a
    // header alone pins nothing, as the Go bus's reader does.
    private async Task<RespReply> readBulkAsync(long length, CancellationToken ct)
    {
        if (length == -1)
        {
            return new RespReply('$', IsNull: true);
        }
        if (length + 2 > _left)
        {
            throw pastCap("a reply past its byte budget");
        }
        _left -= length + 2;
        using MemoryStream bytes = new((int)Math.Min(length + 2, GROW_FROM));
        await readExactAsync(bytes, length + 2, ct).ConfigureAwait(false);
        byte[] raw = bytes.GetBuffer();
        if (raw[length] != '\r' || raw[length + 1] != '\n')
        {
            throw malformed("a bulk without its CRLF");
        }
        return new RespReply('$', Encoding.UTF8.GetString(raw, 0, (int)length));
    }

    private async Task<RespReply> readArrayAsync(long length, int depth, CancellationToken ct)
    {
        // The depth cap counts array headers, a null array's included, as the Go bus's reader does.
        if (depth >= MAX_DEPTH)
        {
            throw pastCap("arrays nested too deep");
        }
        if (length == -1)
        {
            return new RespReply('*', IsNull: true);
        }
        List<RespReply> elements = new((int)Math.Min(length, GROW_ELEMENTS));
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
                _left -= lf + 1 - _start;
                if (_left < 0)
                {
                    throw pastCap("a reply past its byte budget");
                }
                string line = Encoding.UTF8.GetString(_buffer, _start, lf - 1 - _start);
                _start = lf + 1;
                return line;
            }
            compact();
            if (_end == _buffer.Length)
            {
                throw pastCap("a line past the cap");
            }
            await fillAsync(ct).ConfigureAwait(false);
        }
    }

    private async Task readExactAsync(MemoryStream into, long count, CancellationToken ct)
    {
        while (count > 0)
        {
            if (_start == _end)
            {
                _start = _end = 0;
                await fillAsync(ct).ConfigureAwait(false);
            }
            int taken = (int)Math.Min(count, _end - _start);
            into.Write(_buffer, _start, taken);
            _start += taken;
            count -= taken;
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

    private static long bulkLength(string digits) => capped(digits, MAX_BULK_BYTES, "a bulk past the cap");

    private static long arrayLength(string digits) => capped(digits, MAX_ARRAY_LENGTH, "an array past the cap");

    private static long capped(string digits, long cap, string what) =>
        long.TryParse(digits, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out long n) && n > cap
            ? throw pastCap(what)
            : parse(digits, -1, cap);

    private static RedisProtocolException malformed(string what) => new($"malformed Redis reply: {what}");

    private static RedisProtocolException pastCap(string what) => new($"malformed Redis reply: {what}", pastCap: true);
}
