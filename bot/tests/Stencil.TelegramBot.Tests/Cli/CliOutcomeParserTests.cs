using Stencil.TelegramBot.Infrastructure.Cli;

namespace Stencil.TelegramBot.Tests.Cli;

/// <summary>The one stderr shape the shared outcome corpus does not hold: a <c>wrote</c> line whose size is no <c>WxH</c>. Every other case of <c>cli/CONTRACT.md</c> §2 is walked from <c>common/fixtures/cli/outcome.json</c> by <c>SharedOutcomeFixturesTests</c>.</summary>
public sealed class CliOutcomeParserTests
{
    [Fact]
    public void Should_Return_Null_For_Malformed_Dimensions()
    {
        Assert.Null(CliOutcomeParser.ParseWrote("wrote out.png (widexhigh)"));
        Assert.Null(CliOutcomeParser.ParseWrote("wrote out.png (800-600)"));
    }
}
