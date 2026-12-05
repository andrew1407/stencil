using Stencil.TelegramBot.Application.Llm;
using Stencil.TelegramBot.Application.Llm.Plan;
using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Infrastructure.Cli;

namespace Stencil.TelegramBot.Tests.Llm;

/// <summary>The <c>--script-plan</c> envelope's <c>registry</c> pair (cli/CONTRACT.md §4.3): a script lowered and judged by a CLI built from another <c>opRegistry.json</c>, or by one that names none, is refused whole before any chunk runs, as a model reply is.</summary>
public sealed class ScriptRegistryTests : ScriptServiceTestBase
{
    private const string _bare = """{"version":1,"script":"s.stc","diagnostics":[],"blocks":[]}""";

    [Fact]
    public void Should_Read_The_Registry_Pair()
    {
        ScriptPlan plan = CliOutcomeParser.ParseScriptPlan(
            """{"version":1,"registry":{"bytes":80359,"fnv1a64":"4526a9d034ee5b00"},"script":"s.stc","diagnostics":[],"blocks":[]}""");

        Assert.Equal(80359, plan.RegistryBytes);
        Assert.Equal("4526a9d034ee5b00", plan.RegistryFnv1a64);
    }

    [Theory]
    [InlineData(_bare)]
    [InlineData("""{"version":1,"registry":{"bytes":"80359","fnv1a64":"4526a9d034ee5b00"},"diagnostics":[],"blocks":[]}""")]
    [InlineData("""{"version":1,"registry":{"bytes":80359},"diagnostics":[],"blocks":[]}""")]
    public void Should_Read_A_Missing_Or_Malformed_Pair_As_None(string stdout)
    {
        ScriptPlan plan = CliOutcomeParser.ParseScriptPlan(stdout);

        Assert.Null(plan.RegistryBytes);
        Assert.False(OpRegistryAsset.Matches(plan));
    }

    [Fact]
    public async Task Should_Refuse_A_Script_Planned_On_Another_Registry()
    {
        await Adopt();
        _cli.CannedScriptPlan = Plan(ScriptBlock.KIND_PROJECT, "", """[{"op":"filter","mode":"bw"}]""")
            with { RegistryBytes = OpRegistryAsset.Bytes.Length + 1, RegistryFnv1a64 = OpRegistryAsset.Fnv1a64 };

        StencilCliException ex = await Assert.ThrowsAsync<StencilCliException>(
            () => _service.RunAsync(UserId, "@filter bw\n"));

        Assert.Equal(OpPlanParser.SCRIPT_REGISTRY_SKEW_MESSAGE, ex.Message);
        Assert.Contains("op registry skew", ex.OperatorDetail);
        Assert.Null((await _store.GetAsync(UserId)).Edits.Filter);
    }

    [Fact]
    public async Task Should_Refuse_A_Script_Whose_Envelope_Names_No_Registry()
    {
        await Adopt();
        _cli.StampRegistry = false;
        _cli.CannedScriptPlan = Plan(ScriptBlock.KIND_PROJECT, "", """[{"op":"filter","mode":"bw"}]""");

        await Assert.ThrowsAsync<StencilCliException>(() => _service.RunAsync(UserId, "@filter bw\n"));

        Assert.Null((await _store.GetAsync(UserId)).Edits.Filter);
    }

    [Fact]
    public async Task Should_Run_A_Script_Planned_On_The_Bots_Own_Registry()
    {
        await Adopt();
        _cli.StampRegistry = false;
        _cli.CannedScriptPlan = Plan(ScriptBlock.KIND_PROJECT, "", """[{"op":"filter","mode":"bw"}]""")
            with { RegistryBytes = OpRegistryAsset.Bytes.Length, RegistryFnv1a64 = OpRegistryAsset.Fnv1a64 };

        ScriptOutcome outcome = await _service.RunAsync(UserId, "@filter bw\n");

        Assert.Equal("Script ran: 1 op.", outcome.Reply);
        Assert.Equal("bw", (await _store.GetAsync(UserId)).Edits.Filter);
    }
}
