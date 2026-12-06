using Stencil.TelegramBot.Application.Llm.Pictures;
using Stencil.TelegramBot.Domain.Llm.Wire;
using Stencil.TelegramBot.Tests.Telegram.Access;

namespace Stencil.TelegramBot.Tests.Llm.Pictures;

/// <summary>The reply-picture store the buttons point into: its TTL, per-user, count and byte caps evict oldest first and give every byte back, and a lookup never crosses users.</summary>
public sealed class ReplyPictureStoreTests
{
    private static ReplyPicture picture(int bytes = 10) => new("image/png", new byte[bytes], 1, 1);

    [Fact]
    public void Should_Find_An_Entry_Only_For_Its_Own_User()
    {
        ReplyPictureStore store = new();
        ReplyPictureStore.Entry entry = store.Add(1, [picture()], "Poster", null);

        Assert.Same(entry, store.Find(1, entry.Id));
        Assert.Null(store.Find(2, entry.Id));
        Assert.Null(store.Find(1, "deadbeef"));
        Assert.Equal(8, entry.Id.Length);
    }

    [Fact]
    public void Should_Evict_An_Entry_Past_Its_Ttl_And_Give_Its_Bytes_Back()
    {
        AccessAdmissionTests.ManualClock clock = new();
        ReplyPictureStore store = new(clock);
        ReplyPictureStore.Entry entry = store.Add(1, [picture(100), picture(50)], null, null);
        Assert.Equal(150, store.Bytes);

        clock.Now += ReplyPictureStore.TTL;

        Assert.Null(store.Find(1, entry.Id));
        Assert.Equal(0, store.Count);
        Assert.Equal(0, store.Bytes);
    }

    [Fact]
    public void Should_Keep_Only_The_Newest_Entries_Per_User()
    {
        ReplyPictureStore store = new();
        List<ReplyPictureStore.Entry> mine = [.. Enumerable.Range(0, ReplyPictureStore.MAX_PER_USER + 2).Select(_ => store.Add(1, [picture()], null, null))];
        ReplyPictureStore.Entry other = store.Add(2, [picture()], null, null);

        Assert.Equal(ReplyPictureStore.MAX_PER_USER + 1, store.Count);
        Assert.Null(store.Find(1, mine[0].Id));
        Assert.Null(store.Find(1, mine[1].Id));
        Assert.NotNull(store.Find(1, mine[^1].Id));
        Assert.NotNull(store.Find(2, other.Id));
    }

    [Fact]
    public void Should_Hold_The_Process_Wide_Count_And_Byte_Caps()
    {
        ReplyPictureStore store = new();
        for (long user = 0; user < ReplyPictureStore.MAX_ENTRIES + 10; user++)
        {
            store.Add(user, [picture()], null, null);
        }
        Assert.Equal(ReplyPictureStore.MAX_ENTRIES, store.Count);

        int big = (int)(ProvidersAsset.ReplyImages.MaxBytes);
        for (long user = 0; user < 30; user++)
        {
            store.Add(1000 + user, [picture(big)], null, null);
        }
        Assert.True(store.Bytes <= ReplyPictureStore.MAX_BYTES, $"{store.Bytes} bytes kept");
    }

    [Fact]
    public void Should_Count_A_Clips_Bytes_And_Keep_A_Full_Reply_Of_Clips_Under_The_Cap()
    {
        ReplyPictureStore store = new();
        int clip = (int)ProvidersAsset.ReplyImages.MaxClipBytes;
        ReplyPictureStore.Entry first = store.Add(1, [new ReplyPicture("video/mp4", new byte[clip], 0, 0)], null, null);
        ReplyPictureStore.Entry full = store.Add(2,
            [.. Enumerable.Range(0, ProvidersAsset.ReplyImages.MaxCount).Select(_ => new ReplyPicture("image/gif", new byte[clip], 1, 1))], null, null);

        Assert.Equal((long)clip * ProvidersAsset.ReplyImages.MaxCount, full.Bytes);
        Assert.NotNull(store.Find(2, full.Id));
        Assert.NotNull(store.Find(1, first.Id));
        Assert.Equal((long)clip * (ProvidersAsset.ReplyImages.MaxCount + 1), store.Bytes);
        Assert.True(store.Bytes <= ReplyPictureStore.MAX_BYTES, $"{store.Bytes} bytes kept");
    }
}
