using System.Text;
using Stencil.TelegramBot.Bot.Telegram;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Tests.Doubles;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Editing.Script;

/// <summary>A <c>.stc</c> upload is the file form of <c>/script</c>: it lands beside <c>.stencil</c> and <c>.json</c> in <see cref="DocumentIntake"/> and runs the moment it arrives.</summary>
public sealed class ScriptDocumentTests : IDisposable
{
    private const long _userId = 55;
    private const long _chatId = 66;

    private readonly ScriptBotClient _bot = new();
    private readonly HandlerRig _rig;

    public ScriptDocumentTests() =>
        _rig = new HandlerRig("bot-stc", _userId, _chatId, new BotOptions { AllowedUsers = new HashSet<long> { _userId } }, bot: _bot);

    public void Dispose() => _rig.Dispose();

    private void canned() =>
        _rig.Cli.CannedScriptPlan = new ScriptPlan([], [
            new ScriptBlock(0, "", ScriptBlock.KIND_PROJECT, [PlanCheckRecordings.ScriptChunk("""[{"op":"filter","mode":"bw"}]""")]),
        ]);

    private static Message documentFrom(string fileName) =>
        new()
        {
            MessageId = 1,
            Chat = new Chat { Id = _chatId },
            From = new User { Id = _userId },
            Document = new Document { FileId = "d1", FileName = fileName },
        };

    [Fact]
    public async Task Should_Run_An_Uploaded_Stc_As_A_Script()
    {
        _bot.Payload = Encoding.UTF8.GetBytes("@filter bw\n");
        UpdateRouter router = _rig.Router;
        await _rig.Editing.BlankAsync(_userId, new BlankSpec());
        canned();

        await router.HandleMessageAsync(documentFrom("shots.stc"), CancellationToken.None);

        Assert.Equal("@filter bw\n", Assert.Single(_rig.Cli.ScriptTexts));
        Assert.Equal("bw", (await _rig.Store.GetAsync(_userId)).Edits.Filter);
    }

    /// <summary>A .STC is the same file; the extension match is case-insensitive like the others.</summary>
    [Fact]
    public async Task Should_Match_The_Extension_Whatever_Its_Case()
    {
        _bot.Payload = Encoding.UTF8.GetBytes("@filter bw\n");
        UpdateRouter router = _rig.Router;
        await _rig.Editing.BlankAsync(_userId, new BlankSpec());
        canned();

        await router.HandleMessageAsync(documentFrom("SHOTS.STC"), CancellationToken.None);

        Assert.Single(_rig.Cli.ScriptTexts);
    }

    /// <summary>An editor's BOM would otherwise reach the lexer as a stray token on line 1.</summary>
    [Fact]
    public async Task Should_Strip_A_Utf8_Byte_Order_Mark()
    {
        _bot.Payload = [.. Encoding.UTF8.GetPreamble(), .. Encoding.UTF8.GetBytes("@filter bw\n")];
        UpdateRouter router = _rig.Router;
        await _rig.Editing.BlankAsync(_userId, new BlankSpec());
        canned();

        await router.HandleMessageAsync(documentFrom("shots.stc"), CancellationToken.None);

        Assert.Equal("@filter bw\n", Assert.Single(_rig.Cli.ScriptTexts));
    }

    /// <summary>The same "send a photo first" gate the typed command has.</summary>
    [Fact]
    public async Task Should_Ask_For_A_Photo_When_The_Uploaded_Script_Brings_No_Source()
    {
        _bot.Payload = Encoding.UTF8.GetBytes("@filter bw\n");
        UpdateRouter router = _rig.Router;

        await router.HandleMessageAsync(documentFrom("shots.stc"), CancellationToken.None);

        Assert.Contains("send a photo first", _rig.LastText);
        Assert.Empty(_rig.Cli.ScriptTexts);
    }

    /// <summary>The unsupported-file sentence names every kind the bot does take.</summary>
    [Fact]
    public async Task Should_Name_The_Stc_Among_The_Accepted_Kinds()
    {
        UpdateRouter router = _rig.Router;

        await router.HandleMessageAsync(documentFrom("notes.txt"), CancellationToken.None);

        Assert.Contains(".stc script", _rig.LastText);
        Assert.Contains(".stencil project", _rig.LastText);
        Assert.Contains(".json layout", _rig.LastText);
    }

    private sealed class ScriptBotClient : MockBotClient
    {
        public byte[] Payload { get; set; } = [];

        public override Task DownloadFile(string filePath, Stream destination, CancellationToken cancellationToken = default) =>
            destination.WriteAsync(Payload, cancellationToken).AsTask();
    }
}
