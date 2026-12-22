using Stencil.TelegramBot.Infrastructure.Redis;
using Stencil.TelegramBot.Tests.Doubles;

namespace Stencil.TelegramBot.Tests.Redis;

/// <summary><c>RedisClient</c> against an in-process RESP2 server: GET, SET and DEL over one connection that
/// authenticates and selects its database, a Redis restart survived, a cancel or timeout dropping the
/// connection, and the connection closed on dispose.</summary>
public sealed class RedisClientTests : IAsyncDisposable
{
    private readonly FakeRedisServer _server = new("s3cr3t");

    public ValueTask DisposeAsync() => _server.DisposeAsync();

    private RedisClient client(TimeSpan? timeout = null) =>
        new(_server.Endpoint("alice", "s3cr3t", database: 2), timeout);

    [Fact]
    public async Task Should_Set_Get_And_Delete_Over_One_Authenticated_Connection()
    {
        await using RedisClient redis = client();

        await redis.SetAsync("k", "é ✓", CancellationToken.None);
        Assert.Equal("é ✓", await redis.GetAsync("k", CancellationToken.None));
        await redis.DeleteAsync("k", CancellationToken.None);
        Assert.Null(await redis.GetAsync("k", CancellationToken.None));

        string[][] sent = [.. _server.Commands];
        Assert.Equal(["AUTH", "alice", "s3cr3t"], sent[0]);
        Assert.Equal(["SELECT", "2"], sent[1]);
        Assert.Single(sent, c => c[0] == "AUTH");
    }

    [Fact]
    public async Task Should_Refuse_A_Wrong_Password_And_Hold_No_Connection()
    {
        await using RedisClient redis = new(_server.Endpoint(password: "wrong"));

        RedisServerException ex = await Assert.ThrowsAsync<RedisServerException>(
            () => redis.GetAsync("k", CancellationToken.None));
        Assert.StartsWith("WRONGPASS", ex.Message);
        await waitForAsync(() => _server.OpenConnections == 0);
    }

    [Fact]
    public async Task Should_Redial_Once_When_Redis_Restarted_Under_The_Connection()
    {
        await using RedisClient redis = client();
        await redis.SetAsync("k", "v", CancellationToken.None);
        _server.DropAll();
        await waitForAsync(() => _server.OpenConnections == 0);

        Assert.Equal("v", await redis.GetAsync("k", CancellationToken.None));
        Assert.Equal(2, _server.Commands.Count(c => c[0] == "AUTH"));
    }

    [Fact]
    public async Task Should_Time_Out_And_Drop_The_Connection_When_Redis_Stops_Answering()
    {
        // The silent GET times out whatever the bound; the bound only has to cover the answered calls around it.
        await using RedisClient redis = client(TimeSpan.FromSeconds(2));
        await redis.SetAsync("k", "v", CancellationToken.None);
        _server.Silent = true;

        await Assert.ThrowsAsync<TimeoutException>(() => redis.GetAsync("k", CancellationToken.None));
        await waitForAsync(() => _server.OpenConnections == 0);

        _server.Silent = false;
        Assert.Equal("v", await redis.GetAsync("k", CancellationToken.None));
    }

    [Fact]
    public async Task Should_Stop_At_The_Callers_Cancel_And_Answer_The_Next_Call()
    {
        await using RedisClient redis = client();
        await redis.SetAsync("k", "v", CancellationToken.None);
        _server.Silent = true;
        using CancellationTokenSource cts = new(TimeSpan.FromMilliseconds(100));

        await Assert.ThrowsAnyAsync<OperationCanceledException>(() => redis.GetAsync("k", cts.Token));
        // The abandoned command's reply may still arrive, so its connection must not serve the next one.
        await waitForAsync(() => _server.OpenConnections == 0);
        int before = _server.Commands.Count;
        _server.Silent = false;
        Assert.Equal("v", await redis.GetAsync("k", CancellationToken.None));
        Assert.Contains(_server.Commands.Skip(before), static c => c[0] == "AUTH");
    }

    [Fact]
    public async Task Should_Close_Its_Connection_On_Dispose()
    {
        RedisClient redis = client();
        await redis.SetAsync("k", "v", CancellationToken.None);
        Assert.Equal(1, _server.OpenConnections);

        await redis.DisposeAsync();
        await waitForAsync(() => _server.OpenConnections == 0);
        await Assert.ThrowsAnyAsync<OperationCanceledException>(() => redis.GetAsync("k", CancellationToken.None));
    }

    private static async Task waitForAsync(Func<bool> condition)
    {
        DateTime deadline = DateTime.UtcNow.AddSeconds(5);
        while (!condition())
        {
            Assert.True(DateTime.UtcNow < deadline, "the condition never held");
            await Task.Delay(10);
        }
    }
}
