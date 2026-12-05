using System.Text;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Application.Llm.Prompt;

// One model round's request per llm-contract.md: the replayed history, the edge map, the server the
// round runs through and the §4 context suffix.
internal sealed class TurnBuilder
{
    private readonly ChatHistory _history;
    private readonly EditingService _editing;
    private readonly LlmOptions _options;
    private readonly IStencilServerClientFactory _servers;
    private readonly LlmAttachmentLoader? _attachments;
    private readonly IServerService? _projects;
    private readonly IReadOnlyList<LlmProfile> _profiles;

    public TurnBuilder(ChatHistory history, EditingService editing, LlmOptions options,
        IStencilServerClientFactory servers, LlmAttachmentLoader? attachments, IServerService? projects,
        IReadOnlyList<LlmProfile> profiles)
    {
        _history = history;
        _editing = editing;
        _options = options;
        _servers = servers;
        _attachments = attachments;
        _projects = projects;
        _profiles = profiles;
    }

    // A /chatapi profile since removed falls back to the operator's own rather than failing the
    // turn.
    private LlmOptions optionsFor(UserSession session) =>
        session.LlmProfile is not string name
            ? _options
            : _profiles.FirstOrDefault(p => string.Equals(p.Name, name, StringComparison.OrdinalIgnoreCase))?.Options
                ?? _options;

    // The §7 image-replay rule: only the most recent prior image survives; an edgeMap rides only
    // the current turn.
    public LlmChatRequest BuildTurn(
        long userId, UserSession session, string text, LlmImage? image, LlmImage? edgeMap = null,
        IReadOnlyList<ServerProjectInfo>? projects = null)
    {
        List<LlmMessage> history = _history.SnapshotHistory(userId);
        int lastWithImage = history.FindLastIndex(m => m.Images.Count > 0);
        List<LlmMessage> messages = new(history.Count + 1);
        for (int i = 0; i < history.Count; i++)
        {
            LlmMessage message = history[i];
            messages.Add(i == lastWithImage
                ? message with { Images = [message.Images[^1]] }
                : message with { Images = [] });
        }
        List<LlmImage> images = image is null ? [] : edgeMap is null ? [image] : [image, edgeMap];
        messages.Add(new LlmMessage(LlmMessage.ROLE_USER, text, images));
        LlmOptions options = optionsFor(session);
        (string? serverUrl, string? serverToken, bool fromUser) = resolveServer(session, options);
        string system = PromptService.ChatSystemPrompt + contextSuffix(session, projects);
        if (image is not null && edgeMap is not null)
        {
            system += " " + PromptService.EdgeMapSentence;
        }
        return new LlmChatRequest
        {
            System = system,
            Messages = messages,
            ServerUrl = serverUrl,
            ServerToken = serverToken,
            ServerFromUser = fromUser,
            Options = options,
        };
    }

    // §7: the working image through the CLI's contour filter. Null silently — the turn must never
    // fail on it.
    public async Task<LlmImage?> BuildEdgeMapAsync(long userId, UserSession session, LlmImage? image, CancellationToken ct)
    {
        if (image is null || _attachments is null || session.OriginalImagePath is null)
        {
            return null;
        }
        try
        {
            RenderResult render = await _editing.RenderContourAsync(userId, session.OriginalImagePath, ct);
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
            return null;
        }
    }

    // An explicit STENCIL_LLM_SERVER_URL wins (reusing the user's stored token), else the first
    // connected server.
    private (string? Url, string? Token, bool FromUser) resolveServer(UserSession session, LlmOptions options)
    {
        if (options.Provider != LlmOptions.PROVIDER_STENCIL_SERVER)
        {
            return (null, null, false);
        }
        if (options.ServerUrl is string configured && configured.Trim().Length > 0)
        {
            // Normalise like ServerService stores, so a bare-host or trailing-slash configured URL
            // still finds its token.
            string url = _servers.NormalizeUrl(configured);
            ServerConnectionInfo? match = session.Connections
                .FirstOrDefault(c => string.Equals(c.Url, url, StringComparison.OrdinalIgnoreCase));
            // An empty bearer would come back as the server's bare "missing or invalid token",
            // which reads as a bot bug.
            string token = match?.Token is string own && own.Length > 0 ? own : options.ServerToken;
            if (token.Length == 0)
            {
                throw new InvalidOperationException(
                    $"The AI assistant runs through {url} — /connect {url} <token> first.");
            }
            return (url, token, false);
        }
        ServerConnectionInfo? first = session.Connections.FirstOrDefault();
        if (first is null)
        {
            throw new InvalidOperationException(
                "The AI assistant runs through a Stencil server — /connect <url> first.");
        }
        return (first.Url, first.Token, true);
    }

    // Best-effort: null omits the line (the cli's unreachable rule); a turn must never fail on
    // this.
    public async Task<IReadOnlyList<ServerProjectInfo>?> ListContextProjectsAsync(
        long userId, UserSession session, CancellationToken ct)
    {
        if (_projects is null || session.Connections.Count == 0)
        {
            return null;
        }
        try
        {
            return await _projects.ListRecentProjectsAsync(userId, PromptService.MAX_CONTEXT_PROJECTS + 1, ct);
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            return null;
        }
    }

    // The short dynamic suffix §4 allows, plus the bot's §10 connections line (the cli console's
    // rule).
    private static string contextSuffix(UserSession session, IReadOnlyList<ServerProjectInfo>? projects = null)
    {
        string suffix = session.HasImage
            ? $"\n\nCurrent working image: {session.OriginalWidth}x{session.OriginalHeight} pixels."
            : "\n\nThere is no working image loaded yet.";
        if (session.VideoSourcePath is not null)
        {
            suffix += " The current input is a video, so \"frame\" ops are valid.";
        }
        return suffix + penSuffix(session) + connectionsSuffix(session) + projectsSuffix(projects);
    }

    private static string penSuffix(UserSession session)
    {
        LineStyle pen = session.Edits.Pen;
        return "\n\nPen defaults for new lines: color " + pen.Color
            + ", thickness " + pen.Thickness.ToString(System.Globalization.CultureInfo.InvariantCulture)
            + ", point size " + pen.PointSize.ToString(System.Globalization.CultureInfo.InvariantCulture)
            + $", style {pen.Style}, fill {pen.FillColor}."
            + $" Pending edits: {session.EditHistory.Count} undoable step(s), {session.EditRedo.Count} redoable.";
    }

    // URLs only — a stored token NEVER enters the prompt.
    private static string connectionsSuffix(UserSession session)
    {
        if (session.Connections.Count == 0)
        {
            return "\n\nThe user has no collaboration-server connections (one is added with /connect <url>).";
        }
        string suffix = "\n\nThe user's connected collaboration servers: "
            + string.Join(", ", session.Connections.Select(static c => c.Url)) + ".";
        return suffix + (session.ActiveProjectId is not null && session.ActiveServerUrl is not null
            ? $" Active server project: \"{session.ActiveProjectName}\" on {session.ActiveServerUrl}."
            : " No active server project.");
    }

    // At most MAX_CONTEXT_PROJECTS names per server; one more listed only proves there are more, so
    // the count the cli console prints is unknown here.
    private static string projectsSuffix(IReadOnlyList<ServerProjectInfo>? projects)
    {
        if (projects is null)
        {
            return "";
        }
        StringBuilder sb = new();
        foreach (IGrouping<string, ServerProjectInfo> server in projects.GroupBy(static p => p.ServerUrl))
        {
            List<string> names = server.Select(static p => p.Record.Name).ToList();
            sb.Append($"\nProjects on {server.Key}: ");
            int shown = Math.Min(names.Count, PromptService.MAX_CONTEXT_PROJECTS);
            sb.Append(string.Join(", ", names.Take(shown)));
            if (names.Count > shown)
            {
                sb.Append(" (+more)");
            }
            sb.Append('.');
        }
        return sb.ToString();
    }
}
