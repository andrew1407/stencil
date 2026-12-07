using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using Stencil.TelegramBot.Infrastructure.Redis;

namespace Stencil.TelegramBot.Tests.Redis;

/// <summary>Walks <c>common/fixtures/redis/commands.json</c> and <c>replies.json</c> (the same frames the Go
/// server's bus walks) through <c>RespWire</c>, plus the caps only this client sets.</summary>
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
        RespWire wire = new(new MemoryStream(Encoding.UTF8.GetBytes(doc.RootElement.GetProperty("wire").GetString()!)));

        if (doc.RootElement.TryGetProperty("invalid", out _))
        {
            await Assert.ThrowsAnyAsync<IOException>(() => wire.ReadAsync(CancellationToken.None));
            return;
        }
        RespReply reply = await wire.ReadAsync(CancellationToken.None);
        JsonNode expect = JsonNode.Parse(doc.RootElement.GetProperty("expect").GetRawText())!;
        Assert.True(JsonNode.DeepEquals(expect, asCorpus(reply)), $"decoded {asCorpus(reply)?.ToJsonString()}");
    }

    public static TheoryData<string> PastTheCaps =>
    [
        $"${RespWire.MAX_BULK_BYTES + 1}\r\n",
        $"*{RespWire.MAX_ARRAY_LENGTH + 1}\r\n",
        string.Concat(Enumerable.Repeat("*1\r\n", RespWire.MAX_DEPTH + 1)) + ":1\r\n",
        "+" + new string('x', RespWire.MAX_LINE_BYTES) + "\r\n",
    ];

    [Theory]
    [MemberData(nameof(PastTheCaps))]
    public async Task Should_Refuse_A_Bulk_Array_Nesting_Or_Line_Past_Its_Cap(string wire)
    {
        RespWire reader = new(new MemoryStream(Encoding.UTF8.GetBytes(wire)));
        await Assert.ThrowsAsync<RedisProtocolException>(() => reader.ReadAsync(CancellationToken.None));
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
