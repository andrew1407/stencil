using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Editing.Script;

/// <summary><c>/script</c>: the usage line, the "send a photo first" gate, and the result going out through the SAME render-and-send path every slash command uses.</summary>
public sealed class ScriptCommandTests : IDisposable
{
    private const long _userId = 55;
    private const long _chatId = 66;

    private readonly HandlerRig _rig = new("bot-script", _userId, _chatId);

    public void Dispose() => _rig.Dispose();

    private void canned(params string[] actionArrays) =>
        _rig.Cli.CannedScriptPlan = new ScriptPlan(
            [], [new ScriptBlock(0, "", ScriptBlock.KIND_PROJECT, [.. actionArrays.Select(PlanCheckRecordings.ScriptChunk)])]);

    [Fact]
    public async Task Should_Answer_A_Bare_Script_With_The_Usage_Line()
    {
        await _rig.Dispatch("/script");

        Assert.Contains("Usage: /script", _rig.LastText);
        Assert.Null(_rig.Cli.LastScriptCall);
    }

    [Fact]
    public async Task Should_Ask_For_A_Photo_When_The_Script_Brings_No_Source()
    {
        await _rig.Dispatch("/script @filter bw");

        Assert.Contains("send a photo first", _rig.LastText);
        Assert.Null(_rig.Cli.LastScriptCall);
    }

    /// <summary>A <c>;</c> ends a statement, so a source block after one still counts.</summary>
    [Fact]
    public async Task Should_Run_A_Source_Block_That_Follows_A_Semicolon()
    {
        _rig.Cli.CannedScriptPlan = new ScriptPlan([], []);

        await _rig.Dispatch("/script @use %; @source https://example.com/a.png: @save");

        Assert.NotNull(_rig.Cli.LastScriptCall);
    }

    /// <summary>A script that opens its own image needs no working one.</summary>
    [Fact]
    public async Task Should_Run_A_Sourced_Script_Without_A_Working_Image()
    {
        _rig.Cli.CannedScriptPlan = new ScriptPlan([], [
            new ScriptBlock(0, "http://93.184.216.34/a.png", ScriptBlock.KIND_URL,
                [PlanCheckRecordings.ScriptChunk("""[{"op":"openUrl","url":"http://93.184.216.34/a.png"}]""")]),
        ]);

        await _rig.Dispatch("/script @source http://93.184.216.34/a.png:\n  @save");

        Assert.NotNull(_rig.Cli.LastScriptCall);
        Assert.True((await _rig.Store.GetAsync(_userId)).HasImage);
    }

    [Fact]
    public async Task Should_Send_The_Result_Through_The_Usual_Render_Path()
    {
        await _rig.Editing.BlankAsync(_userId, new BlankSpec());
        canned("""[{"op":"filter","mode":"sepia"}]""");

        await _rig.Dispatch("/script @filter sepia");

        Assert.Single(_rig.Bot.Requests.OfType<SendPhotoRequest>());
        Assert.Equal("sepia", (await _rig.Store.GetAsync(_userId)).Edits.Filter);
    }

    /// <summary>Multi-line scripts survive the command parser, newlines and all.</summary>
    [Fact]
    public async Task Should_Keep_The_Whole_Multi_Line_Script()
    {
        await _rig.Editing.BlankAsync(_userId, new BlankSpec());
        canned("""[{"op":"filter","mode":"bw"}]""");

        await _rig.Dispatch("/script @crop 10%\n@filter bw");

        Assert.Equal("@crop 10%\n@filter bw", Assert.Single(_rig.Cli.ScriptTexts));
    }

    [Fact]
    public async Task Should_Report_A_Script_Error_Without_Sending_A_Picture()
    {
        await _rig.Editing.BlankAsync(_userId, new BlankSpec());
        _rig.Cli.CannedScriptPlan = new ScriptPlan(
            [new ScriptDiagnostic("error", "E_MISSING_COLON", 1, 8, "a block header needs ':'")], []);

        await _rig.Dispatch("/script @source a.png");

        Assert.Contains("Line 1:8 — a block header needs ':' [E_MISSING_COLON]", _rig.LastText);
        Assert.Empty(_rig.Bot.Requests.OfType<SendPhotoRequest>());
    }

    /// <summary>The progress notice goes up and is deleted again, like the /prompt one.</summary>
    [Fact]
    public async Task Should_Raise_And_Clear_A_Progress_Notice()
    {
        await _rig.Editing.BlankAsync(_userId, new BlankSpec());
        canned("""[{"op":"filter","mode":"bw"}]""");

        await _rig.Dispatch("/script @filter bw");

        SendMessageRequest notice = _rig.Bot.Requests.OfType<SendMessageRequest>().First();
        Assert.Equal(ProgressNotice.Frame(0, Replies.ScriptWorking()), notice.Text);
        Assert.Single(_rig.Bot.Requests.OfType<DeleteMessageRequest>());
    }

    /// <summary>A script's ops are ordinary edits, so /undo walks them back one at a time.</summary>
    [Fact]
    public async Task Should_Leave_A_Scripts_Edits_On_The_Normal_Undo_Stack()
    {
        await _rig.Editing.BlankAsync(_userId, new BlankSpec());
        canned("""[{"op":"filter","mode":"bw"}]""");
        await _rig.Dispatch("/script @filter bw");

        await _rig.Dispatch("/undo");

        UserSession session = await _rig.Store.GetAsync(_userId);
        Assert.Null(session.Edits.Filter);
    }
}
