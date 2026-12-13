using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using Stencil.TelegramBot.Infrastructure.Redis;

namespace Stencil.TelegramBot.Tests.Redis;

/// <summary>Walks <c>common/fixtures/redis/commands.json</c> and <c>replies.json</c> (the same frames the Go
/// server's bus walks) through <c>RespWire</c>; a <c>pastCap</c> case is refused with <c>PastCap</c> set, an
/// <c>invalid</c> one without it.</summary>
public sealed class RespCorpusTests
{
    private static readonly string _commands = Path.Combine(SharedFixtures.ConfigFixtureDir("redis"), "commands.json");
    private static readonly string _replies = Path.Combine(SharedFixtures.ConfigFixtureDir("redis"), "replies.json");

    public static TheoryData<string> Commands => SharedFixtures.TheoryNames(SharedFixtures.CaseNames(_commands));

    public static TheoryData<string> Replies => SharedFixtures.TheoryNames(SharedFixtures.CaseNames(_replies));

    [Theory]
    [MemberData(nameof(Commands))]
    public void Should_Encode_Each_Command_As_The_Corpus_Expects(string name)
    {
        using JsonDocument doc = SharedFixtures.Case(_commands, name);
        string[] args = [.. doc.RootElement.GetProperty("args").EnumerateArray().Select(a => a.GetString()!)];

        Assert.Equal(doc.RootElement.GetProperty("wire").GetString(), Encoding.UTF8.GetString(RespWire.Encode(args)));
    }

    [Theory]
    [MemberData(nameof(Replies))]
    public async Task Should_Decode_Each_Reply_As_The_Corpus_Expects(string name)
    {
        using JsonDocument doc = SharedFixtures.Case(_replies, name);
        RespWire wire = new(new MemoryStream(WireOf(doc.RootElement.GetProperty("wire"))));

        bool pastCap = doc.RootElement.TryGetProperty("pastCap", out _);
        if (pastCap || doc.RootElement.TryGetProperty("invalid", out _))
        {
            IOException refused = await Assert.ThrowsAnyAsync<IOException>(() => wire.ReadAsync(CancellationToken.None));
            Assert.Equal(pastCap, refused is RedisProtocolException { PastCap: true });
            return;
        }
        RespReply reply = await wire.ReadAsync(CancellationToken.None);
        JsonNode expect = JsonNode.Parse(doc.RootElement.GetProperty("expect").GetRawText())!;
        Assert.True(JsonNode.DeepEquals(expect, asCorpus(reply)), $"decoded {asCorpus(reply)?.ToJsonString()}");
    }

    /// <summary>A bulk at its cap fits the reply's byte budget, framed by an array.</summary>
    [Fact]
    public async Task Should_Read_A_Bulk_At_Its_Cap_Inside_The_Reply_Budget()
    {
        string wire = $"*1\r\n${RespWire.MAX_BULK_BYTES}\r\n" + new string('x', RespWire.MAX_BULK_BYTES) + "\r\n";
        RespReply reply = await new RespWire(new MemoryStream(Encoding.ASCII.GetBytes(wire))).ReadAsync(CancellationToken.None);

        Assert.Equal(RespWire.MAX_BULK_BYTES, reply.Elements![0].Text!.Length);
    }

    /// <summary>A replies.json `wire`: a string, or parts — strings and <c>{repeat, times}</c> runs — joined.</summary>
    internal static byte[] WireOf(JsonElement wire)
    {
        if (wire.ValueKind == JsonValueKind.String)
        {
            return Encoding.UTF8.GetBytes(wire.GetString()!);
        }
        StringBuilder joined = new();
        foreach (JsonElement part in wire.EnumerateArray())
        {
            if (part.ValueKind == JsonValueKind.String)
            {
                joined.Append(part.GetString());
            }
            else
            {
                joined.Insert(joined.Length, part.GetProperty("repeat").GetString(), part.GetProperty("times").GetInt32());
            }
        }
        return Encoding.UTF8.GetBytes(joined.ToString());
    }

    // A reply in the corpus's `expect` shape.
    private static JsonNode? asCorpus(RespReply reply) => reply.Kind switch
    {
        '+' => new JsonObject { ["simple"] = reply.Text },
        '-' => new JsonObject { ["error"] = reply.Text },
        ':' => new JsonObject { ["int"] = reply.Number },
        '$' => new JsonObject { ["bulk"] = reply.IsNull ? null : reply.Text },
        _ => new JsonObject
        {
            ["array"] = reply.IsNull ? null : new JsonArray([.. reply.Elements!.Select(asCorpus)]),
        },
    };
}
