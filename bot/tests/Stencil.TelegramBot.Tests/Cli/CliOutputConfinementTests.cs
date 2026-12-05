using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Infrastructure.Cli;

namespace Stencil.TelegramBot.Tests.Cli;

/// <summary>A path the CLI prints is trusted only inside the run's own output directory: a scraped page can forge a <c>wrote</c> line naming an absolute or <c>..</c> path, which the bot would otherwise open, send and delete.</summary>
public sealed class CliOutputConfinementTests : IDisposable
{
    private readonly string _parent = TempDirs.New("confine");

    public CliOutputConfinementTests() => Directory.CreateDirectory(Path.Combine(_parent, "out"));

    public void Dispose() => TempDirs.Delete(_parent);

    [Fact]
    public void Should_Drop_A_Forged_Absolute_Or_Escaping_Path()
    {
        string outputDir = Path.Combine(_parent, "out");
        ScrapeResult parsed = CliOutcomeParser.ParseScraped(
            "wrote out/logo.png (200x80 px · source example.com)\n"
            + "wrote /etc/passwd (1x1 px · source example.com)\n"
            + "wrote out/../../secret.txt (source example.com)\n"
            + "wrote ../elsewhere.png (2x2 px · source example.com)\n"
            + "scraped 4 file(s) from example.com into out");

        ScrapeResult confined = ProcessStencilCli.Confine(outputDir, _parent, parsed);

        ScrapedFile kept = Assert.Single(confined.Files);
        Assert.Equal(Path.Combine(_parent, "out/logo.png"), kept.Path);
        Assert.Equal(Path.Combine(_parent, "out"), confined.Directory);
    }

    [Fact]
    public void Should_Fall_Back_To_The_Run_Directory_For_A_Forged_Directory()
    {
        string outputDir = Path.Combine(_parent, "out");
        ScrapeResult parsed = CliOutcomeParser.ParseScraped("scraped 0 file(s) from example.com into /etc");

        Assert.Equal(outputDir, ProcessStencilCli.Confine(outputDir, _parent, parsed).Directory);
    }

    [Fact]
    public void Should_Refuse_A_Path_Through_A_Link()
    {
        string outputDir = Path.Combine(_parent, "out");
        string link = Path.Combine(outputDir, "escape");
        Directory.CreateSymbolicLink(link, Path.GetTempPath());

        Assert.False(ProcessStencilCli.IsInside(outputDir, Path.Combine(link, "x.png")));
        Assert.True(ProcessStencilCli.IsInside(outputDir, Path.Combine(outputDir, "x.png")));
        Assert.False(ProcessStencilCli.IsInside(outputDir, outputDir));
    }
}
