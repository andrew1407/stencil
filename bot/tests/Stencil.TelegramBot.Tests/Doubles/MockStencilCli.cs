using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Domain.Serialization;
using Stencil.TelegramBot.Application.Llm.Plan;

namespace Stencil.TelegramBot.Tests.Doubles;

/// <summary>Records the last <see cref="EditRequest"/>, writes a stub byte to the requested output path (so callers that read the rendered file work), and returns a canned result. No real CLI binary is involved.</summary>
public sealed class MockStencilCli : IStencilCli
{
    // Variant renders run in parallel, so the recorded calls are guarded.
    private readonly List<EditRequest> _requests = [];
    private readonly Dictionary<EditRequest, string> _layouts = [];

    /// <summary>The layout JSON a request's <c>LayoutPath</c> held while the CLI ran (the file is gone after).</summary>
    public string? LayoutJson(EditRequest request) { lock (_requests) { return _layouts.GetValueOrDefault(request); } }

    /// <summary>Every request passed to <see cref="EditAsync"/>, in call order.</summary>
    public IReadOnlyList<EditRequest> Requests { get { lock (_requests) { return [.. _requests]; } } }

    /// <summary>The most recent request passed to <see cref="EditAsync"/> (null until first call).</summary>
    public EditRequest? LastRequest { get { lock (_requests) { return _requests.Count == 0 ? null : _requests[^1]; } } }

    /// <summary>How many times <see cref="EditAsync"/> ran.</summary>
    public int EditCalls { get { lock (_requests) { return _requests.Count; } } }

    /// <summary>The dimensions the mock reports for both edits and probes.</summary>
    public ImageSize CannedSize { get; set; } = new(640, 480);

    /// <summary>When set, <see cref="EditAsync"/> throws for any request this predicate matches.</summary>
    public Func<EditRequest, bool>? FailWhen { get; set; }

    /// <summary>What a <see cref="FailWhen"/> match throws; the default stands in for any failure.</summary>
    public Func<Exception> Failure { get; set; } = static () => new InvalidOperationException("canned CLI failure");

    /// <summary>When set, awaited inside every edit — a test can hold calls open to see them overlap.</summary>
    public Func<Task>? BeforeEdit { get; set; }

    /// <summary>Capture the request, materialise the output file and return a canned result.</summary>
    public async Task<RenderResult> EditAsync(EditRequest request, CancellationToken ct = default)
    {
        string? layout = request.LayoutPath is string lp && File.Exists(lp) ? await File.ReadAllTextAsync(lp, ct) : null;
        lock (_requests)
        {
            _requests.Add(request);
            if (layout is not null)
            {
                _layouts[request] = layout;
            }
        }
        if (BeforeEdit is not null)
        {
            await BeforeEdit();
        }
        if (FailWhen?.Invoke(request) == true)
        {
            throw Failure();
        }
        await File.WriteAllBytesAsync(request.Output, new byte[] { 0x89, 0x50 }, ct);
        return new RenderResult(request.Output, CannedSize.Width, CannedSize.Height);
    }

    /// <summary>How many times <see cref="ProbeAsync"/> ran (each is a whole CLI process).</summary>
    public int ProbeCalls => _probeCalls;

    private int _probeCalls;

    /// <summary>Return the canned dimensions for any probed source.</summary>
    public Task<ImageSize> ProbeAsync(string input, CancellationToken ct = default)
    {
        Interlocked.Increment(ref _probeCalls);
        return Task.FromResult(CannedSize);
    }

    /// <summary>The most recent request passed to <see cref="ScrapeAsync"/> (null until first call).</summary>
    public ScrapeRequest? LastScrapeRequest { get; private set; }

    /// <summary>How many times <see cref="ScrapeAsync"/> ran.</summary>
    public int ScrapeCalls { get; private set; }

    /// <summary>The stub files a scrape materialises under the request's output directory; a null width/height stands in for a video or unmeasured item, and the default is one image plus one video.</summary>
    public List<(string Name, int? Width, int? Height)> ScrapeStubs { get; } = new()
    {
        ("logo.png", 200, 80),
        ("clip.mp4", null, null),
    };

    /// <summary>The (scriptPath, input) pair the last <see cref="ScriptPlanAsync"/> was given.</summary>
    public (string Script, string? Input)? LastScriptCall { get; private set; }

    /// <summary>Every script file the mock was handed, in call order — read before it is deleted.</summary>
    public List<string> ScriptTexts { get; } = new();

    /// <summary>What <see cref="ScriptPlanAsync"/> returns; an empty plan by default.</summary>
    public ScriptPlan CannedScriptPlan { get; set; } = new([], []);

    /// <summary>When set, <see cref="ScriptPlanAsync"/> throws it instead of returning a plan.</summary>
    public Exception? ScriptFailure { get; set; }

    /// <summary>Record the call (and the script's bytes) and hand back the canned plan.</summary>
    public async Task<ScriptPlan> ScriptPlanAsync(string scriptPath, string? input = null, CancellationToken ct = default)
    {
        LastScriptCall = (scriptPath, input);
        ScriptTexts.Add(await File.ReadAllTextAsync(scriptPath, ct));
        if (ScriptFailure is not null)
        {
            throw ScriptFailure;
        }
        return StampRegistry && CannedScriptPlan.RegistryBytes is null
            ? CannedScriptPlan with { RegistryBytes = OpRegistryAsset.Bytes.Length, RegistryFnv1a64 = OpRegistryAsset.Fnv1a64 }
            : CannedScriptPlan;
    }

    /// <summary>A canned plan that names no registry is stamped with the bot's own, as the live CLI's would be; off, it is returned bare.</summary>
    public bool StampRegistry { get; set; } = true;

    /// <summary>How many times <see cref="PlanCheckAsync"/> ran (each is a whole CLI process).</summary>
    public int PlanCheckCalls => _planCheckCalls;

    private int _planCheckCalls;

    /// <summary>When set, <see cref="PlanCheckAsync"/> throws it instead of judging the reply.</summary>
    public Exception? PlanCheckFailure { get; set; }

    /// <summary>When set, every verdict reports a CLI built from another opRegistry.json.</summary>
    public bool SkewedRegistry { get; set; }

    /// <summary>Core's recorded verdict on the reply — see <see cref="PlanCheckRecordings"/>.</summary>
    public async Task<PlanCheck> PlanCheckAsync(string reply, CancellationToken ct = default)
    {
        Interlocked.Increment(ref _planCheckCalls);
        if (PlanCheckFailure is not null)
        {
            throw PlanCheckFailure;
        }
        PlanCheck check = await PlanCheckRecordings.CheckAsync(reply, ct);
        return SkewedRegistry ? check with { RegistryFnv1a64 = "0000000000000000" } : check;
    }

    /// <summary>Every <see cref="MergeLinesAsync"/> call's (peer, local, seen), in order.</summary>
    public List<(IReadOnlyList<LayoutLine> Peer, IReadOnlyList<LayoutLine> Local, IReadOnlyList<LayoutLine> Seen)> Merges { get; } = new();

    /// <summary>core's mergeLines in miniature: the peer's lines, then each local line keyed like none
    /// of <c>seen</c>, the peer's or an earlier local one (the key is every field, as core's is).</summary>
    public Task<LineMerge> MergeLinesAsync(IReadOnlyList<LayoutLine> peer, IReadOnlyList<LayoutLine> local,
        IReadOnlyList<LayoutLine> seen, CancellationToken ct = default)
    {
        Merges.Add((peer, local, seen));
        HashSet<string> dropped = [.. seen.Select(StencilJson.Serialize)];
        HashSet<string> keys = [.. peer.Select(StencilJson.Serialize)];
        List<LayoutLine> kept = [.. local.Where(l => !dropped.Contains(StencilJson.Serialize(l)) && keys.Add(StencilJson.Serialize(l)))];
        bool peerAdded = peer.Any(p => !local.Select(StencilJson.Serialize).Contains(StencilJson.Serialize(p)));
        return Task.FromResult(new LineMerge([.. peer, .. kept], peerAdded));
    }

    public async Task<ScrapeResult> ScrapeAsync(ScrapeRequest request, CancellationToken ct = default)
    {
        LastScrapeRequest = request;
        ScrapeCalls++;
        Directory.CreateDirectory(request.OutputDir);
        // Mirrors the CLI's paging window: a set count selects filtered[Group*Count : +Count] (no group ⇒ page 0),
        // an absent count takes every stub.
        IEnumerable<(string Name, int? Width, int? Height)> selected = ScrapeStubs;
        if (request.Count is int count)
        {
            int group = request.Group ?? 0;
            selected = ScrapeStubs.Skip(group * count).Take(count);
        }
        List<ScrapedFile> files = new();
        foreach ((string name, int? width, int? height) in selected)
        {
            string path = Path.Combine(request.OutputDir, name);
            await File.WriteAllBytesAsync(path, new byte[] { 0x89, 0x50 }, ct);
            files.Add(new ScrapedFile(path, width, height));
        }
        return new ScrapeResult(request.OutputDir, files);
    }
}
