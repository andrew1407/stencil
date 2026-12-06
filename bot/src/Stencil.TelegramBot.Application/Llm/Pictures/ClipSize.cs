namespace Stencil.TelegramBot.Application.Llm.Pictures;

// A reply clip's frame size (llm-chat.md §14.6) straight from its container header: a GIF's logical
// screen, an MP4's first visual track (moov/trak/tkhd), a WebM's first video track (Segment/Tracks/
// TrackEntry/Video PixelWidth/PixelHeight). Port of mcp/src/server/tools/prompt/clip_size.rs.
public static class ClipSize
{
    private static readonly string[] _mp4Path = ["moov", "trak"];

    // EBML ids: Segment, Tracks, TrackEntry, Video (descended in that order); PixelWidth, PixelHeight.
    private static readonly ulong[] _webmPath = [0x18538067, 0x1654AE6B, 0xAE, 0xE0];
    private const ulong _pixelWidth = 0xB0;
    private const ulong _pixelHeight = 0xBA;

    // The frame size `bytes` of `mediaType` names in its header; false when the header does not say.
    public static bool TryRead(string mediaType, ReadOnlySpan<byte> bytes, out int width, out int height)
    {
        (long W, long H)? size = mediaType switch
        {
            "video/mp4" => mp4Boxes(bytes, 0),
            "video/webm" => webm(bytes),
            _ => ImageDimensionReader.TryRead(bytes, out int w, out int h) ? (w, h) : null,
        };
        width = height = 0;
        if (size is not { } s || s.W <= 0 || s.H <= 0 || s.W > int.MaxValue || s.H > int.MaxValue)
        {
            return false;
        }
        (width, height) = ((int)s.W, (int)s.H);
        return true;
    }

    private static ulong? be(ReadOnlySpan<byte> b, long at, int n)
    {
        if (at < 0 || at + n > b.Length)
        {
            return null;
        }
        ulong acc = 0;
        foreach (byte x in b.Slice((int)at, n))
        {
            acc = acc << 8 | x;
        }
        return acc;
    }

    // Walks the boxes of `b`; `depth` indexes _mp4Path, past which a tkhd answers.
    private static (long, long)? mp4Boxes(ReadOnlySpan<byte> b, int depth)
    {
        long at = 0;
        while (at + 8 <= b.Length)
        {
            ulong size = be(b, at, 4)!.Value;
            string kind = System.Text.Encoding.Latin1.GetString(b.Slice((int)at + 4, 4));
            long header = 8;
            if (size == 1)
            {
                size = be(b, at + 8, 8) ?? ulong.MaxValue;
                header = 16;
            }
            else if (size == 0)
            {
                size = (ulong)(b.Length - at);
            }
            if (size < (ulong)header || size > (ulong)(b.Length - at))
            {
                return null;
            }
            ReadOnlySpan<byte> body = b.Slice((int)(at + header), (int)((long)size - header));
            (long, long)? found = depth < _mp4Path.Length
                ? kind == _mp4Path[depth] ? mp4Boxes(body, depth + 1) : null
                : kind == "tkhd" ? tkhd(body) : null;
            if (found is not null)
            {
                return found;
            }
            at += (long)size;
        }
        return null;
    }

    // tkhd's width and height, 16.16 fixed point after the version's times and the matrix; an audio
    // track is 0x0, which the walk passes by.
    private static (long, long)? tkhd(ReadOnlySpan<byte> body)
    {
        if (body.Length == 0)
        {
            return null;
        }
        int at = body[0] == 1 ? 88 : 76;
        if (be(body, at, 4) is not { } w || be(body, at + 4, 4) is not { } h || w >> 16 == 0 || h >> 16 == 0)
        {
            return null;
        }
        return ((long)(w >> 16), (long)(h >> 16));
    }

    private static (long, long)? webm(ReadOnlySpan<byte> b)
    {
        (ulong? w, ulong? h) = webmElements(b, 0);
        return w is { } width && h is { } height ? ((long)width, (long)height) : null;
    }

    // An EBML variable-length number at `at`: (value, length); `mask` keeps the marker bit off.
    private static (ulong Value, int Length)? vint(ReadOnlySpan<byte> b, long at, bool mask)
    {
        if (at >= b.Length)
        {
            return null;
        }
        int len = System.Numerics.BitOperations.LeadingZeroCount((uint)b[(int)at]) - 24 + 1;
        if (len > 8 || be(b, at, len) is not { } raw)
        {
            return null;
        }
        return (mask ? raw & ((1UL << (7 * len)) - 1) : raw, len);
    }

    // The first PixelWidth and PixelHeight down _webmPath from `depth`, an unknown-size element on the
    // path read to the end of `b`.
    private static (ulong?, ulong?) webmElements(ReadOnlySpan<byte> b, int depth)
    {
        ulong? width = null, height = null;
        long at = 0;
        while (at < b.Length && (width is null || height is null))
        {
            if (vint(b, at, false) is not { } id || vint(b, at + id.Length, true) is not { } size)
            {
                break;
            }
            long start = at + id.Length + size.Length;
            bool unknown = size.Value == (1UL << (7 * size.Length)) - 1;
            long end = unknown ? b.Length : (long)Math.Min((ulong)start + size.Value, (ulong)b.Length);
            if (start > end)
            {
                break;
            }
            ReadOnlySpan<byte> body = b.Slice((int)start, (int)(end - start));
            if (depth < _webmPath.Length && _webmPath[depth] == id.Value)
            {
                (ulong? w, ulong? h) = webmElements(body, depth + 1);
                width ??= w;
                height ??= h;
            }
            else if (depth == _webmPath.Length && (id.Value == _pixelWidth || id.Value == _pixelHeight))
            {
                ulong? value = be(body, 0, Math.Min(body.Length, 4));
                if (id.Value == _pixelWidth) width ??= value; else height ??= value;
            }
            else if (unknown)
            {
                break;
            }
            at = end;
        }
        return (width, height);
    }
}
