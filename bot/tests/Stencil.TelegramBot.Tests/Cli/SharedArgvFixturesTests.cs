using System.Text.Json;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Infrastructure.Cli;

namespace Stencil.TelegramBot.Tests.Cli;

/// <summary>Replays the shared request → argv corpus <c>common/fixtures/cli/argv.json</c> through <see cref="CliArgvBuilder"/>; mcp's <c>tests/argv_fixtures_test.rs</c> replays the same file through its <c>build_argv</c>, so the two command lines cannot drift.</summary>
public sealed class SharedArgvFixturesTests
{
    private static readonly string _path = SharedFixtures.PathOf("common", "fixtures", "cli", "argv.json");

    private static readonly Lazy<Dictionary<string, string>> _cases = new(() =>
    {
        using JsonDocument doc = SharedFixtures.Load(_path);
        return doc.RootElement.GetProperty("cases").EnumerateArray()
            .ToDictionary(c => c.GetProperty("name").GetString()!, c => c.GetRawText());
    });

    public static TheoryData<string> Names => SharedFixtures.TheoryNames(_cases.Value.Keys);

    [Theory]
    [MemberData(nameof(Names))]
    public void Should_Build_The_Corpus_Argv_Or_Refuse_As_The_Corpus_Says(string name)
    {
        using JsonDocument doc = JsonDocument.Parse(_cases.Value[name]);
        JsonElement c = doc.RootElement;
        EditRequest req = requestOf(c.GetProperty("request"));
        if (c.TryGetProperty("refused", out JsonElement refused))
        {
            StencilCliException ex = Assert.Throws<StencilCliException>(() => CliArgvBuilder.BuildArgv(req));
            Assert.Contains(refused.GetString()!, ex.Message);
            return;
        }
        List<string> argv = [.. CliArgvBuilder.BuildArgv(req)];
        // The bot's own switch rides just before the output; the corpus leaves it out.
        Assert.Equal("--confine-output", argv[^2]);
        argv.RemoveAt(argv.Count - 2);
        Assert.Equal(c.GetProperty("argv").EnumerateArray().Select(t => t.GetString()!), argv);
    }

    private static EditRequest requestOf(JsonElement r)
    {
        string? text(string key) => r.TryGetProperty(key, out JsonElement v) ? v.GetString() : null;
        int? number(string key) => r.TryGetProperty(key, out JsonElement v) ? v.GetInt32() : null;
        bool flag(string key) => r.TryGetProperty(key, out JsonElement v) && v.GetBoolean();
        BlankSpec? blank = null;
        if (r.TryGetProperty("blank", out JsonElement b))
        {
            int? dim(string key) => b.TryGetProperty(key, out JsonElement v) ? v.GetInt32() : null;
            string? word(string key) => b.TryGetProperty(key, out JsonElement v) ? v.GetString() : null;
            blank = new BlankSpec(dim("width"), dim("height"), word("color"), word("page"));
        }
        TiltSpec? tilt = null;
        if (r.TryGetProperty("tilt", out JsonElement t))
        {
            double? at(string key) => t.TryGetProperty(key, out JsonElement v) ? v.GetDouble() : null;
            tilt = new TiltSpec(t.GetProperty("degrees").GetDouble(), at("x"), at("y"));
        }
        return new EditRequest
        {
            Input = text("input"),
            Blank = blank,
            Frame = number("frame"),
            CropSpec = text("crop"),
            Landscape = flag("landscape"),
            Flip = flag("flip"),
            Rotate = number("rotate"),
            Tilt = tilt,
            LayoutPath = text("layout"),
            Filter = text("filter"),
            PageFit = text("pageFit"),
            PageAnchor = text("pageAnchor"),
            Output = text("output")!,
        };
    }
}
