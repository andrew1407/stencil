using Stencil.TelegramBot.Application.Llm.Pictures;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Tests.Llm.Pictures;

/// <summary>llm-chat.md §14.3's names and description, the free-name rule, §14's dropped line and the decode-time <c>maxSide</c> drop.</summary>
public sealed class PictureNamesTests
{
    internal const string PNG_1X1 = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==";

    // A PNG header claiming `width` x 1: enough for the wire's signature check and the size read.
    internal static string PngHeader(int width, int height = 1)
    {
        byte[] b = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, (byte)'I', (byte)'H', (byte)'D', (byte)'R',
            (byte)(width >> 24), (byte)(width >> 16), (byte)(width >> 8), (byte)width,
            (byte)(height >> 24), (byte)(height >> 16), (byte)(height >> 8), (byte)height];
        return Convert.ToBase64String(b);
    }

    [Theory]
    [InlineData("Poster", "Poster (generated)", "Generated from \"Poster\"")]
    [InlineData("  blank ", "blank (generated)", "Generated from \"blank\"")]
    [InlineData(null, "Generated image", "")]
    [InlineData("", "Generated image", "")]
    public void Should_Name_And_Describe_After_What_Was_Open(string? source, string name, string description)
    {
        Assert.Equal(name, PictureNames.Generated(source));
        Assert.Equal(description, PictureNames.Description(source));
    }

    [Fact]
    public void Should_Free_A_Name_By_Counting_Up_Case_Insensitively()
    {
        Assert.Equal("Poster (generated)", PictureNames.Free("Poster (generated)", ["Other"]));
        Assert.Equal("Poster (generated) 3",
            PictureNames.Free("Poster (generated)", ["poster (GENERATED)", " Poster (generated) 2 "]));
    }

    [Fact]
    public void Should_Spell_The_Dropped_Line_Per_Count()
    {
        Assert.Equal("", PictureNames.DroppedNote(0));
        Assert.Equal("1 picture from the model was dropped (unsupported or too large)", PictureNames.DroppedNote(1));
        Assert.Equal("3 pictures from the model were dropped (unsupported or too large)", PictureNames.DroppedNote(3));
    }

    [Fact]
    public void Should_Drop_At_Decode_A_Picture_Past_Max_Side_Or_Unreadable()
    {
        int maxSide = ProvidersAsset.ReplyImages.MaxSide;
        (IReadOnlyList<ReplyPicture> kept, int dropped) = ReplyPicture.Settle(
        [
            new LlmImage("image/png", PNG_1X1),
            new LlmImage("image/png", PngHeader(maxSide + 1)),
            new LlmImage("image/jpeg", "/9j/4AAQSkZJRgABAQAAAQAB"),
            new LlmImage("image/png", PngHeader(maxSide)),
        ], ProvidersAsset.ReplyImages);

        Assert.Equal(2, dropped);
        Assert.Equal([1, maxSide], kept.Select(static p => p.Width));
        Assert.Equal("png", kept[0].Extension);
    }

    [Fact]
    public void Should_Drop_At_Decode_A_Picture_Past_Max_Pixels_Though_Each_Side_Fits()
    {
        ReplyImageCaps caps = ProvidersAsset.ReplyImages;
        int fits = (int)(caps.MaxPixels / caps.MaxSide);
        (IReadOnlyList<ReplyPicture> kept, int dropped) = ReplyPicture.Settle(
        [
            new LlmImage("image/png", PngHeader(caps.MaxSide, fits + 1)),
            new LlmImage("image/png", PngHeader(caps.MaxSide, fits)),
        ], caps);

        Assert.Equal(1, dropped);
        Assert.Equal([fits], kept.Select(static p => p.Height));
    }

    [Fact]
    public void Should_Read_The_Caps_From_The_Embedded_Providers_Config()
    {
        ReplyImageCaps caps = ProvidersAsset.ReplyImages;
        Assert.Equal(4, caps.MaxCount);
        Assert.Equal(6L * 1024 * 1024, caps.MaxBytes);
        Assert.Equal(8192, caps.MaxSide);
        Assert.Equal(32L * 1024 * 1024, caps.MaxPixels);
        Assert.Equal(["image/png", "image/jpeg", "image/webp", "image/gif", "video/mp4", "video/webm"], caps.MediaTypes);
        Assert.Equal(24L * 1024 * 1024, caps.MaxClipBytes);
        Assert.Equal(["image/gif", "video/mp4", "video/webm"], caps.ClipTypes);
        Assert.Contains("isom", caps.Mp4Brands);
        Assert.DoesNotContain("qt  ", caps.Mp4Brands);
    }
}
