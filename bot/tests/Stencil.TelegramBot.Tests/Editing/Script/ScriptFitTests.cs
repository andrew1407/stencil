using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Infrastructure.Sessions;
using Stencil.TelegramBot.Infrastructure.Workspace;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Editing.Script;

/// <summary><c>@fit</c> in a script: <c>--script-plan</c> writes it as a <c>pageFit</c> action, which sets the session's page fit as <c>/pagefit</c> does — no edit, so an <c>@undo</c> walks past it.</summary>
public sealed class ScriptFitTests : IDisposable
{
    private const long _userId = 57;
    private const long _chatId = 68;

    private readonly string _dataDir;
    private readonly MockStencilCli _cli = new();
    private readonly MockBotClient _bot = new();
    private readonly InMemorySessionStore _store = new();
    private readonly EditingService _editing;
    private readonly CommandHandlers _handlers;

    public ScriptFitTests()
    {
        _dataDir = TempDirs.New("bot-script-fit");
        BotOptions options = new() { DataDir = _dataDir };
        _editing = new EditingService(_cli, new UserWorkspace(options), _store);
        _handlers = TestHandlers.Create(options, _store, _cli, _bot, editing: _editing);
    }

    public void Dispose()
    {
        TempDirs.Delete(_dataDir);
    }

    private Task dispatch(string text) =>
        _handlers.DispatchAsync(_userId, _chatId, CommandParser.Parse(text), CancellationToken.None);

    private void canned(string actionsJson) =>
        _cli.CannedScriptPlan = new ScriptPlan([], [new ScriptBlock(0, "", ScriptBlock.KIND_PROJECT,
            [PlanCheckRecordings.ScriptChunk(actionsJson)])]);

    [Fact]
    public async Task Should_Set_The_Sessions_Page_Fit_Keeping_The_Anchor_A_Fit_Leaves_Out()
    {
        await _editing.BlankAsync(_userId, new BlankSpec());
        canned("""[{"op":"pageFit","fit":"placePortrait","anchor":"bottomLeft"},{"op":"filter","mode":"bw"},{"op":"pageFit","fit":"placeLandscape"}]""");

        await dispatch("/script @fit placePortrait bottomLeft\n@filter bw\n@fit placeLandscape");

        var edits = (await _store.GetAsync(_userId)).Edits;
        Assert.Equal("placeLandscape", edits.PageFit);
        Assert.Equal("bottomLeft", edits.PageAnchor);
        Assert.Equal("bw", edits.Filter);
    }

    [Fact]
    public async Task Should_Undo_The_Edit_Before_A_Fit_And_Keep_The_Fit()
    {
        await _editing.BlankAsync(_userId, new BlankSpec());
        canned("""[{"op":"filter","mode":"bw"},{"op":"pageFit","fit":"fitPortrait"},{"op":"undo","steps":1}]""");

        await dispatch("/script @filter bw\n@fit fitPortrait\n@undo");

        var edits = (await _store.GetAsync(_userId)).Edits;
        Assert.Null(edits.Filter);
        Assert.Equal("fitPortrait", edits.PageFit);
    }
}
