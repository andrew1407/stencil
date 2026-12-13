using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Editing.Script;

/// <summary><c>@fit</c> in a script: <c>--script-plan</c> writes it as a <c>pageFit</c> action, which sets the session's page fit as <c>/pagefit</c> does — no edit, so an <c>@undo</c> walks past it.</summary>
public sealed class ScriptFitTests : IDisposable
{
    private const long _userId = 57;
    private const long _chatId = 68;

    private readonly HandlerRig _rig = new("bot-script-fit", _userId, _chatId);

    public void Dispose() => _rig.Dispose();

    private void canned(string actionsJson) =>
        _rig.Cli.CannedScriptPlan = new ScriptPlan([], [new ScriptBlock(0, "", ScriptBlock.KIND_PROJECT,
            [PlanCheckRecordings.ScriptChunk(actionsJson)])]);

    [Fact]
    public async Task Should_Set_The_Sessions_Page_Fit_Keeping_The_Anchor_A_Fit_Leaves_Out()
    {
        await _rig.Editing.BlankAsync(_userId, new BlankSpec());
        canned("""[{"op":"pageFit","fit":"placePortrait","anchor":"bottomLeft"},{"op":"filter","mode":"bw"},{"op":"pageFit","fit":"placeLandscape"}]""");

        await _rig.Dispatch("/script @fit place-portrait bottom-left\n@filter bw\n@fit place-landscape");

        var edits = (await _rig.Store.GetAsync(_userId)).Edits;
        Assert.Equal("placeLandscape", edits.PageFit);
        Assert.Equal("bottomLeft", edits.PageAnchor);
        Assert.Equal("bw", edits.Filter);
    }

    [Fact]
    public async Task Should_Undo_The_Edit_Before_A_Fit_And_Keep_The_Fit()
    {
        await _rig.Editing.BlankAsync(_userId, new BlankSpec());
        canned("""[{"op":"filter","mode":"bw"},{"op":"pageFit","fit":"fitPortrait"},{"op":"undo","steps":1}]""");

        await _rig.Dispatch("/script @filter bw\n@fit fit-portrait\n@undo");

        var edits = (await _rig.Store.GetAsync(_userId)).Edits;
        Assert.Null(edits.Filter);
        Assert.Equal("fitPortrait", edits.PageFit);
    }
}
