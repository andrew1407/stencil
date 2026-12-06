using System.Text.Json;
using Stencil.TelegramBot.Infrastructure.Llm;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Tests.Llm.Wire;

/// <summary>The shared §6.6 reply-picture vectors (<c>common/fixtures/llm/replyImages/</c>) through the real <see cref="HttpLlmClient"/> over a canned transport: the text, the kept pictures in order and the dropped count. The bot speaks no <c>anthropic</c> wire, so those vectors are skipped by provider.</summary>
public sealed class ReplyImagesFixtureWalkerTests
{
    private static readonly string _path = Path.Combine(SharedFixtures.LlmFixtureDir("replyImages"), "cases.json");

    private static readonly IReadOnlyDictionary<string, string> _providers = new Dictionary<string, string>
    {
        ["ollama"] = LlmOptions.PROVIDER_OLLAMA,
        ["openai"] = LlmOptions.PROVIDER_OPEN_AI_COMPAT,
        ["server"] = LlmOptions.PROVIDER_STENCIL_SERVER,
    };

    private static IEnumerable<string> botCases() =>
        SharedFixtures.Cases(_path).Where(c => { using JsonDocument d = c.Parse(); return _providers.ContainsKey(d.RootElement.GetProperty("provider").GetString()!); })
            .Select(static c => c.Name);

    public static TheoryData<string> Vectors() => SharedFixtures.TheoryNames(botCases());

    [Fact]
    public void Should_Walk_Every_Vector_On_The_Wires_The_Bot_Speaks() =>
        Assert.True(botCases().Count() >= 11, $"the reply-picture corpus collapsed to {botCases().Count()} bot vectors");

    [Theory]
    [MemberData(nameof(Vectors))]
    public async Task Should_Match_Each_Vector(string name)
    {
        using JsonDocument doc = SharedFixtures.Case(_path, name);
        JsonElement fx = doc.RootElement;
        JsonElement settings = fx.GetProperty("settings");
        LlmOptions options = new()
        {
            Provider = _providers[fx.GetProperty("provider").GetString()!],
            BaseUrl = read(settings, "baseUrl") ?? "",
            Model = read(settings, "model") ?? "",
        };
        LlmChatRequest request = new()
        {
            System = fx.GetProperty("chat").GetProperty("system").GetString()!,
            Messages = [new LlmMessage(LlmMessage.ROLE_USER, "draw a cat")],
            ServerUrl = read(settings, "serverUrl"),
            ServerToken = read(fx, "token"),
        };
        CannedHttpMessageHandler handler = new((_, _) => CannedHttpMessageHandler.Json(fx.GetProperty("response").GetRawText()));
        HttpLlmClient client = new(new HttpClient(handler), options);

        if (fx.TryGetProperty("expectError", out JsonElement expectError))
        {
            LlmException error = await Assert.ThrowsAsync<LlmException>(() => client.ChatAsync(request));
            Assert.Equal("badReply", expectError.GetProperty("kind").GetString());
            Assert.Equal(LlmFailure.ERROR, error.Failure);
            Assert.Equal(expectError.GetProperty("message").GetString(), error.Message);
            return;
        }
        LlmReply reply = await client.ChatAsync(request);
        Assert.Equal(fx.GetProperty("expectReply").GetString(), reply.Text);
        string[] want = fx.TryGetProperty("expectImages", out JsonElement images)
            ? [.. images.EnumerateArray().Select(i => $"{i.GetProperty("mediaType").GetString()} {i.GetProperty("data").GetString()}")]
            : [];
        Assert.Equal(want, reply.Images.Select(i => $"{i.MediaType} {i.Base64Data}"));
        Assert.Equal(fx.TryGetProperty("expectDropped", out JsonElement dropped) ? dropped.GetInt32() : 0, reply.DroppedImages);
    }

    private static string? read(JsonElement element, string name) =>
        element.TryGetProperty(name, out JsonElement value) && value.ValueKind == JsonValueKind.String ? value.GetString() : null;
}
