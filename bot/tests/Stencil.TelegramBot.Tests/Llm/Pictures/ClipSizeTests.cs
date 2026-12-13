using System.Buffers.Binary;
using System.Text;
using Stencil.TelegramBot.Application.Llm.Pictures;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Tests.Llm.Pictures;

/// <summary>llm-chat.md §14.6 clips: the frame size read from a GIF, MP4 or WebM header, and the decode-time drop that keeps a video whose container does not say.</summary>
public sealed class ClipSizeTests
{
    internal static byte[] Gif(int width, int height) =>
        [.. "GIF89a"u8, (byte)width, (byte)(width >> 8), (byte)height, (byte)(height >> 8), 0, 0, 0];

    private static byte[] box(string kind, params byte[][] body)
    {
        byte[] inner = [.. body.SelectMany(static b => b)];
        byte[] head = new byte[8];
        BinaryPrimitives.WriteInt32BigEndian(head, inner.Length + 8);
        Encoding.ASCII.GetBytes(kind).CopyTo(head, 4);
        return [.. head, .. inner];
    }

    private static byte[] tkhd(int width, int height)
    {
        byte[] body = new byte[84];
        BinaryPrimitives.WriteInt32BigEndian(body.AsSpan(76), width << 16);
        BinaryPrimitives.WriteInt32BigEndian(body.AsSpan(80), height << 16);
        return box("tkhd", body);
    }

    // An ftyp, then a moov whose first trak is audio (0x0) and the second the picture.
    internal static byte[] Mp4(int width, int height) =>
        [.. box("ftyp", "isom"u8.ToArray(), new byte[8]),
         .. box("moov", box("mvhd", new byte[100]), box("trak", tkhd(0, 0)), box("trak", tkhd(width, height)))];

    private static byte[] ebml(byte[] id, params byte[][] body)
    {
        byte[] inner = [.. body.SelectMany(static b => b)];
        return [.. id, (byte)(0x80 | inner.Length), .. inner];
    }

    // An EBML header, then a Segment of unknown size down to the Video element's pixel size.
    internal static byte[] Webm(int width, int height) =>
        [.. ebml([0x1A, 0x45, 0xDF, 0xA3], [0x42, 0x82, 0x84, .. "webm"u8]),
         0x18, 0x53, 0x80, 0x67, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
         .. ebml([0x16, 0x54, 0xAE, 0x6B], ebml([0xAE], ebml([0xD7], [1]), ebml([0xE0],
             ebml([0xB0], [(byte)(width >> 8), (byte)width]), ebml([0xBA], [(byte)(height >> 8), (byte)height]))))];

    [Fact]
    public void Should_Read_Each_Container_Header()
    {
        Assert.True(ClipSize.TryRead("image/gif", Gif(320, 200), out int w, out int h));
        Assert.Equal((320, 200), (w, h));
        Assert.True(ClipSize.TryRead("video/mp4", Mp4(1280, 720), out w, out h));
        Assert.Equal((1280, 720), (w, h));
        Assert.True(ClipSize.TryRead("video/webm", Webm(640, 360), out w, out h));
        Assert.Equal((640, 360), (w, h));
    }

    [Fact]
    public void Should_Say_Nothing_For_A_Header_That_Does_Not_Carry_A_Size()
    {
        Assert.False(ClipSize.TryRead("video/mp4", [.. box("ftyp", "isom"u8.ToArray()), .. box("mdat", new byte[16])], out _, out _));
        Assert.False(ClipSize.TryRead("video/mp4", Mp4(1280, 720)[..60], out _, out _));
        Assert.False(ClipSize.TryRead("video/webm", [0x1A, 0x45, 0xDF, 0xA3, 0x80], out _, out _));
        Assert.False(ClipSize.TryRead("image/gif", "GIF89a"u8, out _, out _));
    }

    /// <summary>The header is the model's bytes: whatever a container is cut or rewritten to, the read answers a positive size or nothing, and never throws or spins.</summary>
    [Theory]
    [InlineData("image/gif")]
    [InlineData("video/mp4")]
    [InlineData("video/webm")]
    public void Should_Answer_A_Size_Or_Nothing_For_Any_Damaged_Header(string mediaType)
    {
        byte[] whole = mediaType switch { "image/gif" => Gif(320, 200), "video/mp4" => Mp4(1280, 720), _ => Webm(640, 360) };
        Random random = new(20_011);
        for (int round = 0; round < 4000; round++)
        {
            byte[] damaged = round % 4 == 0 ? new byte[random.Next(0, 96)] : [.. whole.AsSpan(0, random.Next(0, whole.Length + 1))];
            if (round % 4 == 0)
            {
                random.NextBytes(damaged);
            }
            for (int flips = random.Next(0, 4); flips > 0 && damaged.Length > 0; flips--)
            {
                damaged[random.Next(damaged.Length)] = (byte)random.Next(256);
            }

            bool read = ClipSize.TryRead(mediaType, damaged, out int w, out int h);

            Assert.True(read ? w > 0 && h > 0 : (w, h) == (0, 0), Convert.ToHexString(damaged));
        }
    }

    [Fact]
    public void Should_Keep_A_Video_Of_Unread_Size_And_Drop_A_Clip_Past_Max_Side()
    {
        int maxSide = ProvidersAsset.ReplyImages.MaxSide;
        byte[] bare = [.. box("ftyp", "isom"u8.ToArray(), new byte[8])];
        (IReadOnlyList<ReplyPicture> kept, int dropped) = ReplyPicture.Settle([
            new LlmImage("image/gif", Convert.ToBase64String(Gif(maxSide + 1, 10))),
            new LlmImage("video/mp4", Convert.ToBase64String(bare)),
            new LlmImage("video/webm", Convert.ToBase64String(Webm(maxSide + 1, 10))),
            new LlmImage("video/webm", Convert.ToBase64String(Webm(64, 48))),
            new LlmImage("image/gif", Convert.ToBase64String(Gif(8, 8))),
        ], ProvidersAsset.ReplyImages);

        Assert.Equal(2, dropped);
        Assert.Equal(["mp4 0x0", "webm 64x48", "gif 8x8"], kept.Select(static p => $"{p.Extension} {p.Width}x{p.Height}"));
        Assert.All(kept, static p => Assert.True(p.IsClip));
    }
}
