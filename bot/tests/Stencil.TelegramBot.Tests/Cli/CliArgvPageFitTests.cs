using System.Text.Json;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Infrastructure.Cli;

namespace Stencil.TelegramBot.Tests.Cli;

/// <summary>The page fit as the CLI's <c>--page-fit</c> / <c>--page-anchor</c> (default values add no flag, an anchor only rides a place mode, an unknown value never reaches argv), the <see cref="PageFits"/> table against <c>common/config/constants.json</c>, and its saved-layout round trip, which always writes the fit.</summary>
public sealed class CliArgvPageFitTests
{
    private static IReadOnlyList<string> argv(string? fit, string? anchor) =>
        CliArgvBuilder.BuildArgv(new EditRequest { Input = "a.png", Output = "out.png", PageFit = fit, PageAnchor = anchor });

    [Theory]
    [InlineData(null, null, new string[0])]
    [InlineData("crop", "topLeft", new string[0])]
    [InlineData("fitPortrait", "topLeft", new[] { "--page-fit", "fitPortrait" })]
    [InlineData("placePortrait", "center", new[] { "--page-fit", "placePortrait" })]
    [InlineData("placeLandscape", "bottomRight", new[] { "--page-fit", "placeLandscape", "--page-anchor", "bottomRight" })]
    public void Should_Map_The_Fit_To_Flags_Only_When_Non_Default(string? fit, string? anchor, string[] flags)
    {
        Assert.Equal(new[] { "-i", "a.png" }.Concat(flags).Concat(["--confine-output", "out.png"]), argv(fit, anchor));
    }

    [Theory]
    [InlineData("stretch", null)]
    [InlineData("--flip", null)]
    [InlineData("placePortrait", "middle")]
    public void Should_Refuse_A_Value_The_Table_Lacks(string fit, string? anchor)
    {
        Assert.Throws<StencilCliException>(() => argv(fit, anchor));
    }

    [Fact]
    public void Should_Read_The_Canonical_Page_Fit_Table()
    {
        using JsonDocument doc = JsonDocument.Parse(File.ReadAllText(SharedFixtures.PathOf("common", "config", "constants.json")));
        JsonElement fit = doc.RootElement.GetProperty("PAGE_FIT");

        Assert.Equal(fit.GetProperty("modes").EnumerateObject().Select(m => (m.Name, m.Value.GetString()!)), PageFits.Modes);
        Assert.Equal(fit.GetProperty("anchors").EnumerateObject().Select(a => a.Name), PageFits.Anchors.Select(a => a.Name));
        Assert.Equal(fit.GetProperty("default").GetString(), PageFits.DefaultMode);
        Assert.Equal(fit.GetProperty("defaultAnchor").GetString(), PageFits.DefaultAnchor);
        Assert.Equal(
            PageFits.Anchors.Select(a => a.Name).Order(),
            Bot.Telegram.Messaging.Keyboards.PageAnchorGrid.SelectMany(r => r).Order());
    }

    [Fact]
    public void Should_Round_Trip_The_Fit_Through_The_Saved_Layout()
    {
        EditState edits = new() { PageFit = "placeLandscape", PageAnchor = "topCenter" };
        string json = ProjectLayoutWriter.BuildJson("""{"pageFit":"fitPortrait"}""", edits, 10, 10);
        using JsonDocument written = JsonDocument.Parse(json);

        EditState read = ProjectLayoutMapper.ToEditState(written.RootElement, 10, 10);
        Assert.Equal("placeLandscape", read.PageFit);
        Assert.Equal("topCenter", read.PageAnchor);

        // A reset is written out at the defaults, never dropped, so it reaches every peer.
        using JsonDocument cleared = JsonDocument.Parse(ProjectLayoutWriter.BuildJson(json, new EditState(), 10, 10));
        Assert.Equal(PageFits.DefaultMode, cleared.RootElement.GetProperty("pageFit").GetString());
        Assert.Equal(PageFits.DefaultAnchor, cleared.RootElement.GetProperty("pageAnchor").GetString());
    }

    [Fact]
    public void Should_Drop_A_Saved_Value_The_Table_Lacks()
    {
        using JsonDocument layout = JsonDocument.Parse("""{"pageFit":"stretch","pageAnchor":"--x"}""");

        EditState read = ProjectLayoutMapper.ToEditState(layout.RootElement, 10, 10);
        Assert.Null(read.PageFit);
        Assert.Null(read.PageAnchor);
    }
}
