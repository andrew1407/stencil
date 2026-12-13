using Stencil.TelegramBot.Infrastructure.Llm;
using Stencil.TelegramBot.Tests.Doubles;
using static Stencil.TelegramBot.Tests.Llm.Wire.LlmWireRig;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Tests.Llm.Wire;

/// <summary>What the shared wire corpus cannot pin: the operator detail an unresolved server URL or an unreachable endpoint logs, kept out of the chat. Shapes, stop reasons and HTTP errors are the corpus's (<see cref="ProviderWireFixtureWalkerTests"/>).</summary>
public sealed class HttpLlmOperatorDetailTests
{
    [Fact]
    public async Task Should_Throw_For_Stencil_Server_Without_A_Resolved_Url()
    {
        HttpLlmClient client = Client(
            new CannedHttpMessageHandler((_, _) => CannedHttpMessageHandler.Json("{}")),
            new LlmOptions { Provider = LlmOptions.PROVIDER_STENCIL_SERVER });

        LlmException ex = await Assert.ThrowsAsync<LlmException>(() => client.ChatAsync(Request()));
        // The chat wording is the corpus's (server.json); the env var is operator detail alone.
        Assert.DoesNotContain("STENCIL_", ex.Message);
        Assert.Contains("STENCIL_LLM_SERVER_URL", ex.OperatorDetail);
    }

    // An unreachable/slow endpoint is the operator's URL, never one the user typed: the chat
    // hears only that the service is down, the log gets the endpoint and the transport error.
    [Fact]
    public async Task Should_Keep_The_Url_Out_Of_The_Message_For_An_Unreachable_Endpoint()
    {
        HttpLlmClient client = Client(
            new CannedHttpMessageHandler((_, _) => throw new HttpRequestException("connection refused")),
            new LlmOptions { BaseUrl = "http://ollama.internal:11434" });

        LlmException ex = await Assert.ThrowsAsync<LlmException>(() => client.ChatAsync(Request()));
        Assert.Equal("Could not reach the AI service.", ex.Message);
        Assert.DoesNotContain("ollama.internal", ex.Message);
        Assert.Contains("ollama.internal:11434", ex.OperatorDetail);
        Assert.Contains("connection refused", ex.OperatorDetail);
    }
}
