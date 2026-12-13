using System.Runtime.CompilerServices;
using System.Text.Json;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Infrastructure.Cli;

namespace Stencil.TelegramBot.Tests.Cli;

/// <summary><c>ParseScraped</c> over a source-site run's multi-file stderr (source-site contract §3), pinned against the shared <c>common/fixtures/cli/scrape.json</c> corpus.</summary>
public sealed class CliScrapeOutcomeTests
{
    /// <summary>The shared <c>common/fixtures/cli/scrape.json</c> goldens: the CLI must emit these exact line shapes and this parser must recover the files/dirs, so a drift on either side goes red.</summary>
    [Fact]
    public void Should_Match_The_Scrape_Golden_Fixtures()
    {
        string json = File.ReadAllText(scrapeFixturesPath());
        using JsonDocument doc = JsonDocument.Parse(json);
        Assert.True(doc.RootElement.GetProperty("cases").GetArrayLength() >= 4, "the scrape corpus collapsed");
        foreach (JsonElement c in doc.RootElement.GetProperty("cases").EnumerateArray())
        {
            string name = c.GetProperty("name").GetString()!;
            string stderr = c.GetProperty("stderr").GetString()!;
            ScrapeResult got = CliOutcomeParser.ParseScraped(stderr);

            JsonElement expectedFiles = c.GetProperty("files");
            Assert.Equal(expectedFiles.GetArrayLength(), got.Files.Count);
            int i = 0;
            foreach (JsonElement ef in expectedFiles.EnumerateArray())
            {
                Assert.Equal(ef.GetProperty("path").GetString(), got.Files[i].Path);
                Assert.Equal(nullableInt(ef.GetProperty("width")), got.Files[i].Width);
                Assert.Equal(nullableInt(ef.GetProperty("height")), got.Files[i].Height);
                i++;
            }

            // The summary's directory is recovered when present (null for the error case).
            if (c.GetProperty("dir").ValueKind != JsonValueKind.Null)
            {
                Assert.Equal(c.GetProperty("dir").GetString(), got.Directory);
            }

            // The error case has no wrote lines but ExtractErrors still surfaces the message.
            JsonElement error = c.GetProperty("error");
            if (error.ValueKind != JsonValueKind.Null)
            {
                Assert.Contains(error.GetString()!, CliOutcomeParser.ExtractErrors(stderr));
            }
        }
    }

    private static int? nullableInt(JsonElement e) =>
        e.ValueKind == JsonValueKind.Null ? null : e.GetInt32();

    /// <summary>Locate the shared fixtures relative to THIS test source (compile-time path).</summary>
    private static string scrapeFixturesPath([CallerFilePath] string thisFile = "")
    {
        string dir = Path.GetDirectoryName(thisFile)!;
        // .../bot/tests/Stencil.TelegramBot.Tests -> repo root is three levels up.
        return Path.GetFullPath(
            Path.Combine(dir, "..", "..", "..", "..", "common", "fixtures", "cli", "scrape.json"));
    }
}
