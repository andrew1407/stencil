using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Domain.Llm.Wire;
using Stencil.TelegramBot.Application.Llm.Plan;
using Stencil.TelegramBot.Application.Llm.Prompt;
using Stencil.TelegramBot.Application.Llm.Pictures;

namespace Stencil.TelegramBot.Application.Llm;

// The /prompt engine: one turn per llm-contract.md over its owned parts — the history, the turn
// builder and the plan executor, which folds every action onto the EditingService methods the slash
// commands use.
public sealed class PromptService
{
    // The contract's §7 history bound.
    public const int MAX_HISTORY_MESSAGES = ChatHistory.MAX_HISTORY_MESSAGES;

    // Beyond it the least-recently-active conversation is forgotten.
    public const int MAX_TRACKED_USERS = ChatHistory.MAX_TRACKED_USERS;

    // The cli console's cap.
    public const int MAX_CONTEXT_PROJECTS = 20;

    private readonly ILlmClient _llm;
    // Judges every model plan (`--plan-check`); the bot validates none itself.
    private readonly IStencilCli _cli;
    private readonly EditingService _editing;
    private readonly ISessionStore _store;
    // Re-encodes the working image for the §7 auto-continuation; null = no continuation.
    private readonly LlmAttachmentLoader? _attachments;
    // The process-wide in-flight cap. Null (no DI registration) = unlimited.
    private readonly LlmGate _gate;
    private readonly ChatHistory _history = new();
    private readonly TurnBuilder _turns;
    private readonly PlanExecutor _executor;

    public PromptService(
        ILlmClient llm,
        IStencilCli cli,
        EditingService editing,
        ISessionStore store,
        LlmOptions options,
        IStencilServerClientFactory servers,
        LlmAttachmentLoader? attachments = null,
        IServerService? projects = null,
        IReadOnlyList<LlmProfile>? profiles = null,
        LlmGate? gate = null)
    {
        _llm = llm;
        _cli = cli;
        _editing = editing;
        _store = store;
        _attachments = attachments;
        _gate = gate ?? new LlmGate(0);
        _turns = new TurnBuilder(_history, editing, options, servers, attachments, projects, profiles ?? []);
        _executor = new PlanExecutor(store, _history, new PlanActions(editing, store, projects), new VariantRenderer(editing));
    }

    public const string BUSY_REPLY = "The assistant is busy right now — please try again in a moment.";

    // LlmExceptions bubble up — a truncated/refused reply is never parsed.
    public async Task<PromptOutcome> PromptAsync(long userId, string text, LlmImage? image, CancellationToken ct = default, bool typed = true)
    {
        // Full ⇒ busy NOW (the server's llmGate rule); the slot spans the whole turn, continuation
        // round included.
        if (!_gate.TryEnter())
        {
            throw new LlmException(BUSY_REPLY);
        }
        try
        {
            return await gatedPromptAsync(userId, text, image, typed, ct);
        }
        finally
        {
            _gate.Exit();
        }
    }

    private async Task<PromptOutcome> gatedPromptAsync(long userId, string text, LlmImage? image, bool typed, CancellationToken ct)
    {
        (PromptOutcome outcome, OpPlan? plan) = await roundAsync(userId, text, image, ct, typed);
        // §7 auto-continuation: a plan that LOADED a picture planned blind, so re-send ONCE with the fresh
        // image. A plan that drew a layout committed to its coordinates and is not continued.
        if (plan is null || !continuablePlan(plan)) return outcome;
        LlmImage? fresh = await renderForVisionAsync(userId, ct);
        if (fresh is null) return outcome;
        // ChatDocument.CONTINUATION_NOTE, so this writer and the §12.1 gate that refuses it can
        // never drift apart.
        string note = text + "\n\n" + ChatDocument.CONTINUATION_NOTE;
        (PromptOutcome next, _) = await roundAsync(userId, note, fresh, ct, typed: false);
        return next with
        {
            Warnings = [.. outcome.Warnings, .. next.Warnings],
            Renders = [.. outcome.Renders, .. next.Renders],
            Exports = [.. outcome.Exports, .. next.Exports],
            Pictures = [.. outcome.Pictures, .. next.Pictures],
            Mutated = outcome.Mutated || next.Mutated,
            ClearChatRequested = outcome.ClearChatRequested || next.ClearChatRequested,
        };
    }

    private async Task<(PromptOutcome Outcome, OpPlan? Plan)> roundAsync(
        long userId, string text, LlmImage? image, CancellationToken ct, bool typed = true)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        LlmImage? edgeMap = await _turns.BuildEdgeMapAsync(userId, session, image, ct);
        IReadOnlyList<ServerProjectInfo>? listings = await _turns.ListContextProjectsAsync(userId, session, ct);
        LlmChatRequest request = BuildTurn(userId, session, text, image, edgeMap, listings);
        LlmReply reply = await _llm.ChatAsync(request, ct);
        (IReadOnlyList<ReplyPicture> pictures, int unreadable) = ReplyPicture.Settle(reply.Images, ProvidersAsset.ReplyImages);
        string dropped = PictureNames.DroppedNote(reply.DroppedImages + unreadable);
        (PromptOutcome outcome, OpPlan? plan) = await planRoundAsync(userId, text, image, reply, typed, ct);
        return (outcome with
        {
            Pictures = pictures,
            Warnings = dropped.Length == 0 ? outcome.Warnings : [.. outcome.Warnings, dropped],
        }, plan);
    }

    // §14: a reply of pictures alone has no plan to check.
    private async Task<(PromptOutcome Outcome, OpPlan? Plan)> planRoundAsync(
        long userId, string text, LlmImage? image, LlmReply reply, bool typed, CancellationToken ct)
    {
        if (reply.Images.Count > 0 && string.IsNullOrWhiteSpace(reply.Text))
        {
            _history.RecordTurn(userId, text, image, reply.Text, reply.Text, typed);
            return (new PromptOutcome("", [], []), null);
        }
        OpPlanParseResult? parsed = null;
        try
        {
            parsed = await OpPlanParser.ParseAsync(_cli, reply.Text, ct);
        }
        finally
        {
            // Recorded even when the check fails, so a bad plan keeps the conversation coherent.
            _history.RecordTurn(userId, text, image, reply.Text, parsed?.Plan is OpPlan shown && shown.Reply.Length > 0 ? shown.Reply : reply.Text, typed);
        }
        if (parsed.Plan is not OpPlan plan)
        {
            return (new PromptOutcome($"The AI answered with an invalid plan — {parsed.Error}. Nothing was changed.", parsed.Warnings, []), null);
        }
        return (await _executor.ExecuteAsync(userId, plan, parsed.Warnings, ct), plan);
    }

    // §7: the plan loaded pixels and drew no layout, so the model has yet to see what it produced.
    private static bool continuablePlan(OpPlan plan) =>
        plan.Variants.Count == 0 && plan.Ask is null
        && plan.Actions.Any(a => a is BlankAction or FrameAction or OpenUrlAction)
        && !plan.Actions.Any(a => a is LayoutAction);

    private async Task<LlmImage?> renderForVisionAsync(long userId, CancellationToken ct)
    {
        if (_attachments is null) return null;
        try
        {
            RenderResult render = await _editing.RenderAsync(userId, ct);
            try
            {
                return await _attachments.LoadAsync(render.Path, ct);
            }
            finally
            {
                _editing.Discard(render);
            }
        }
        catch (Exception)
        {
            return null;   // no snapshot → the first round's answer stands
        }
    }

    public LlmChatRequest BuildTurn(
        long userId, UserSession session, string text, LlmImage? image, LlmImage? edgeMap = null,
        IReadOnlyList<ServerProjectInfo>? projects = null) =>
        _turns.BuildTurn(userId, session, text, image, edgeMap, projects);

    // A plan the user WROTE rather than a model's: `echoSource` is the text its openUrl hosts must
    // appear in, and it runs through the same pre-flight, executor and mapper as a model plan.
    internal Task<PromptOutcome> RunPlanAsync(
        long userId, OpPlan plan, IReadOnlyList<string> warnings, string echoSource, CancellationToken ct) =>
        _executor.ExecuteAsync(userId, plan, warnings, ct, echoSource);

    // §13's executor-level gate over top-level AND variant actions. Null = the plan may run.
    public static string? ForbiddenOpError(OpPlan plan) => PlanExecutor.ForbiddenOpError(plan);

    public void ClearHistory(long userId) => _history.ClearHistory(userId);

    public ChatDocument? BuildChatDocument(long userId) => _history.BuildChatDocument(userId);

    public int SeedHistory(long userId, ChatDocument doc) => _history.SeedHistory(userId, doc);

    // §10's echo guard: `value` stands as a whole word in a turn this user typed in this session.
    public bool UserWrote(long userId, string value) => _history.UserWrote(userId, value);

    // Contract prose, not a bullet, so it comes from the shared asset.
    private static string BotOpsFooter => SystemPromptAsset.Text("botOpsFooter");

    // Shared prose around an "Available ops" section assembled from OpRegistry.
    public static readonly string SystemPrompt =
        SystemPromptAsset.Head + OpRegistry.CoreOpsSection + SystemPromptAsset.Tail;

    // One bullet per §10-scoped op, spliced at the end of §4's op list where the GUI editors splice
    // theirs.
    public static readonly string BotOpsPrompt =
        OpRegistry.ProfileOpsSection + "\n" + BotOpsFooter;

    // The anchor is verified, so rewording §4 fails loudly instead of shipping a prompt with the
    // block missing.
    public static readonly string ChatSystemPrompt = buildChatSystemPrompt();

    private const string _botOpsSpliceAnchor = "\n\nWhen a choice is genuinely";

    private static string buildChatSystemPrompt()
    {
        int at = SystemPrompt.IndexOf(_botOpsSpliceAnchor, StringComparison.Ordinal);
        return at >= 0
            ? SystemPrompt.Insert(at, "\n" + BotOpsPrompt)
            : throw new InvalidOperationException("SystemPrompt no longer contains the bot-ops splice anchor");
    }

    // Appended only when the edge map is actually attached.
    public static string EdgeMapSentence => SystemPromptAsset.Text("edgeMapSentence");
}
