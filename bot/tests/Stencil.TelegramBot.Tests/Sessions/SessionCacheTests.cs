using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Infrastructure.Redis;
using Stencil.TelegramBot.Infrastructure.Sessions;
using Stencil.TelegramBot.Tests.Doubles;

namespace Stencil.TelegramBot.Tests.Sessions;

/// <summary>The Redis store's session cache: a stored value parsed once per user, an unchanged save never sent,
/// a failed save or a reset read afresh, and the cache held to its count and byte bounds.</summary>
public sealed class SessionCacheTests
{
    private readonly FakeRedis _redis = new();
    private readonly RedisSessionStore _store;

    public SessionCacheTests()
    {
        _store = new RedisSessionStore(_redis);
    }

    /// <summary>A command reads its session several times; the stored value is fetched and parsed once.</summary>
    [Fact]
    public async Task Should_Read_A_Stored_Session_Once_And_Serve_The_Rest_From_The_Cache()
    {
        await new RedisSessionStore(_redis).SaveAsync(new UserSession { UserId = 4, ImageLabel = "a" });

        UserSession first = await _store.GetAsync(4);
        UserSession again = await _store.GetAsync(4);

        Assert.Equal(1, _redis.Gets);
        Assert.Same(first, again);
        Assert.Equal("a", again.ImageLabel);
    }

    [Fact]
    public async Task Should_Send_Nothing_For_A_Save_That_Changes_Nothing()
    {
        UserSession saved = new() { UserId = 4, ImageLabel = "a" };
        await _store.SaveAsync(saved);

        await _store.SaveAsync(await _store.GetAsync(4));
        await _store.SaveAsync(saved with { ImageLabel = "a" });
        Assert.Equal(1, _redis.Sets);

        await _store.SaveAsync(saved with { ImageLabel = "b" });
        Assert.Equal(2, _redis.Sets);
        Assert.Equal(0, _redis.Gets);
        Assert.Equal("b", (await new RedisSessionStore(_redis).GetAsync(4)).ImageLabel);
    }

    /// <summary>A save that failed may or may not have landed, so the next read asks Redis again.</summary>
    [Fact]
    public async Task Should_Read_Redis_Again_After_A_Failed_Save_Or_A_Reset()
    {
        FlakyRedis redis = new();
        RedisSessionStore store = new(redis);
        await store.SaveAsync(new UserSession { UserId = 6, ImageLabel = "kept" });
        Assert.Equal("kept", (await store.GetAsync(6)).ImageLabel);
        Assert.Equal(0, redis.Gets);

        redis.FailSets = true;
        await Assert.ThrowsAsync<IOException>(() => store.SaveAsync(new UserSession { UserId = 6, ImageLabel = "lost" }));
        Assert.Equal("kept", (await store.GetAsync(6)).ImageLabel);
        Assert.Equal(1, redis.Gets);

        await store.ResetAsync(6);
        Assert.Null((await store.GetAsync(6)).ImageLabel);
        Assert.Equal(2, redis.Gets);
    }

    /// <summary>A value the store could not read is never cached, so the next save still overwrites it.</summary>
    [Fact]
    public async Task Should_Overwrite_An_Unreadable_Value_Even_With_A_Fresh_Session()
    {
        _redis.Values["stencilbot:session:5"] = "{not json";

        await _store.SaveAsync(await _store.GetAsync(5));

        Assert.Equal(1, _redis.Sets);
        Assert.NotEqual("{not json", _redis.Values["stencilbot:session:5"]);
    }

    [Fact]
    public void Should_Drop_The_Least_Recently_Used_Session_Past_The_Count()
    {
        SessionCache cache = new(maxSessions: 2);
        cache.KeepWritten(new UserSession { UserId = 1 }, 10);
        cache.KeepWritten(new UserSession { UserId = 2 }, 10);
        Assert.NotNull(cache.Find(1));

        cache.KeepWritten(new UserSession { UserId = 3 }, 10);

        Assert.Equal(2, cache.Count);
        Assert.NotNull(cache.Find(1));
        Assert.Null(cache.Find(2));
        Assert.NotNull(cache.Find(3));
    }

    [Fact]
    public void Should_Hold_The_Byte_Budget_And_Never_Keep_A_Session_Larger_Than_It()
    {
        SessionCache cache = new(maxBytes: 100);
        cache.KeepWritten(new UserSession { UserId = 1 }, 60);
        cache.KeepWritten(new UserSession { UserId = 2 }, 60);
        Assert.Null(cache.Find(1));
        Assert.NotNull(cache.Find(2));

        cache.KeepWritten(new UserSession { UserId = 3 }, 101);
        Assert.Null(cache.Find(3));
        Assert.Equal(1, cache.Count);
    }

    /// <summary>A read that began before a write must not replace what the write left with an older value.</summary>
    [Fact]
    public void Should_Not_Keep_A_Read_Begun_Before_A_Write_Or_A_Forget()
    {
        SessionCache cache = new();
        long before = cache.Epoch;
        UserSession written = new() { UserId = 1, ImageLabel = "new" };
        cache.KeepWritten(written, 10);

        cache.KeepRead(new UserSession { UserId = 1, ImageLabel = "old" }, 10, before);
        Assert.Same(written, cache.Find(1));

        before = cache.Epoch;
        cache.Forget(1);
        cache.KeepRead(new UserSession { UserId = 1, ImageLabel = "old" }, 10, before);
        Assert.Null(cache.Find(1));
    }

    private sealed class FlakyRedis : IRedisCommands
    {
        private readonly Dictionary<string, string> _values = [];

        public bool FailSets { get; set; }

        public int Gets { get; private set; }

        public Task<string?> GetAsync(string key, CancellationToken ct)
        {
            Gets++;
            return Task.FromResult(_values.TryGetValue(key, out string? value) ? value : null);
        }

        public Task SetAsync(string key, string value, CancellationToken ct)
        {
            if (FailSets)
            {
                throw new IOException("the connection dropped");
            }
            _values[key] = value;
            return Task.CompletedTask;
        }

        public Task DeleteAsync(string key, CancellationToken ct)
        {
            _values.Remove(key);
            return Task.CompletedTask;
        }
    }
}
