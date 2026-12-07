using System.Text.Json;
using Stencil.TelegramBot.Infrastructure.Redis;

namespace Stencil.TelegramBot.Tests.Redis;

/// <summary><c>REDIS_URL</c> parsing over <c>common/fixtures/redis/urls.json</c>, the forms the Go server reads
/// the same way; a refusal never quotes the value, which may carry a password.</summary>
public sealed class RedisEndpointTests
{
    private static readonly string _path = Path.Combine(SharedFixtures.ConfigFixtureDir("redis"), "urls.json");

    public static TheoryData<string> Names => SharedFixtures.TheoryNames(SharedFixtures.CaseNames(_path));

    [Theory]
    [MemberData(nameof(Names))]
    public void Should_Read_Each_Url_As_The_Corpus_Expects(string name)
    {
        using JsonDocument doc = SharedFixtures.Case(_path, name);
        string url = doc.RootElement.GetProperty("url").GetString()!;
        if (doc.RootElement.TryGetProperty("invalid", out _))
        {
            ArgumentException ex = Assert.Throws<ArgumentException>(() => RedisEndpoint.Parse(url));
            Assert.True(url.Length == 0 || !ex.Message.Contains(url, StringComparison.Ordinal), ex.Message);
            return;
        }
        JsonElement e = doc.RootElement.GetProperty("expect");
        RedisEndpoint want = new(e.GetProperty("host").GetString()!, e.GetProperty("port").GetInt32(),
            e.GetProperty("tls").GetBoolean(), e.GetProperty("user").GetString()!, e.GetProperty("password").GetString()!,
            e.GetProperty("db").GetInt32());

        Assert.Equal(want, RedisEndpoint.Parse(url));
    }

    [Fact]
    public void Should_Never_Print_The_Password()
    {
        RedisEndpoint endpoint = RedisEndpoint.Parse("redis://alice:hunter2@cache:6380/1");
        Assert.DoesNotContain("hunter2", endpoint.ToString());
        Assert.Equal("redis://cache:6380/1", endpoint.ToString());
    }
}
