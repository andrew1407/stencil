using System.Text.Json;
using Stencil.TelegramBot.Application.Llm.Plan;
using Stencil.TelegramBot.Tests.Llm.Prompt;

namespace Stencil.TelegramBot.Tests.Llm.Plan;

/// <summary>The shared §10 user-echo vectors (<c>common/fixtures/llm/userEcho/</c>) through the real guard: each text read on its own, then typed into a real <c>PromptService</c> as the current turn and as an earlier one. The bot runs no path op — it has no <c>openFile</c>, and a <c>save</c> path is noted and skipped — so the <c>path</c> vectors are not its own.</summary>
public sealed class UserEchoFixtureWalkerTests : PromptServiceTestBase
{
    private static readonly string _path = Path.Combine(SharedFixtures.LlmFixtureDir("userEcho"), "cases.json");

    public UserEchoFixtureWalkerTests(PromptServiceFixture fixture) : base(fixture) { }

    private static IEnumerable<string> urlCases() =>
        SharedFixtures.Cases(_path).Where(static c => { using JsonDocument d = c.Parse(); return d.RootElement.GetProperty("kind").GetString() == "url"; })
            .Select(static c => c.Name);

    public static TheoryData<string> Vectors() => SharedFixtures.TheoryNames(urlCases());

    [Fact]
    public void Should_Walk_Every_Url_Vector() =>
        Assert.True(urlCases().Count() >= 17, $"the user-echo corpus collapsed to {urlCases().Count()} url vectors");

    [Theory]
    [MemberData(nameof(Vectors))]
    public async Task Should_Read_The_Users_Text_As_Each_Vector_Says(string name)
    {
        using JsonDocument doc = SharedFixtures.Case(_path, name);
        string text = doc.RootElement.GetProperty("text").GetString()!;
        string value = doc.RootElement.GetProperty("value").GetString()!;
        bool want = doc.RootElement.GetProperty("echoed").GetBoolean();

        Assert.Equal(want, UserEcho.WholeWordIn(text, value));

        await Prompt(text);
        Assert.Equal(want, _service.UserWrote(UserId, value));

        await Prompt("go on");
        Assert.Equal(want, _service.UserWrote(UserId, value));
    }
}
