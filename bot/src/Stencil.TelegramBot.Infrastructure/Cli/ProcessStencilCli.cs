using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Domain.Layout;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Infrastructure.Processes;
using Stencil.TelegramBot.Infrastructure.Workspace;

namespace Stencil.TelegramBot.Infrastructure.Cli;

// A port of mcp/src/pipeline/: spawns the Zig CLI with NO_COLOR=1. A process-wide semaphore
// (BotOptions.MaxConcurrentCli) caps concurrent spawns; this adapter is a DI singleton.
public sealed class ProcessStencilCli : IStencilCli
{
    private readonly BotOptions _options;
    private readonly SemaphoreSlim _spawnGate;

    public ProcessStencilCli(BotOptions options)
    {
        _options = options;
        _spawnGate = new SemaphoreSlim(options.MaxConcurrentCli, options.MaxConcurrentCli);
    }

    public async Task<RenderResult> EditAsync(EditRequest request, CancellationToken ct = default)
    {
        if (!request.Overwrite && File.Exists(request.Output))
        {
            throw StencilCliException.Deployment(
                "Couldn't save the result — please try that again.",
                $"output '{request.Output}' already exists; pass overwrite=true to replace it");
        }

        // --confine-output refuses an ABSOLUTE destination, so the child runs in the output's own folder with
        // only the leaf; paths in its output come back relative and are re-rooted below.
        (string dir, string leaf) = confine(request.Output);
        IReadOnlyList<string> argv = CliArgvBuilder.BuildArgv(request with { Output = leaf });
        CliOutput output = await spawnAsync(argv, ct, dir).ConfigureAwait(false);
        if (!output.Success)
        {
            throw new StencilCliException(CliOutcomeParser.ExtractErrors(output.Stderr));
        }

        RenderResult? wrote = CliOutcomeParser.ParseWrote(output.Stderr);
        if (wrote is null)
        {
            throw StencilCliException.Deployment(
                "The image engine didn't produce a result. Please try again.",
                "the stencil CLI reported success but printed no 'wrote' line:\n" + output.Stderr.Trim());
        }
        string written = Path.Combine(dir, wrote.Path);
        if (!IsInside(dir, written))
        {
            throw StencilCliException.Deployment(
                "The image engine didn't produce a result. Please try again.",
                $"the stencil CLI named an output outside {dir}; refused: {written}");
        }
        return wrote with { Path = written };
    }

    // A throwaway render under the data directory: the CLI has no read-only metadata mode.
    public async Task<ImageSize> ProbeAsync(string input, CancellationToken ct = default)
    {
        Directory.CreateDirectory(_options.DataDir);
        string outPath = Path.Combine(_options.DataDir, $"stencil-probe-{Guid.NewGuid():N}.png");
        try
        {
            (string dir, string leaf) = confine(outPath);
            IReadOnlyList<string> argv = new[] { "-i", input, "--confine-output", leaf };
            CliOutput output = await spawnAsync(argv, ct, dir).ConfigureAwait(false);
            if (!output.Success)
            {
                throw new StencilCliException(CliOutcomeParser.ExtractErrors(output.Stderr));
            }
            RenderResult? wrote = CliOutcomeParser.ParseWrote(output.Stderr);
            if (wrote is null)
            {
                throw new StencilCliException("could not determine the image dimensions from the CLI output");
            }
            return wrote.Size;
        }
        finally
        {
            TempFiles.TryDelete(outPath);
        }
    }

    // A non-zero exit (e.g. nothing matched) surfaces as a StencilCliException carrying the CLI's
    // error: line.
    public async Task<ScrapeResult> ScrapeAsync(ScrapeRequest request, CancellationToken ct = default)
    {
        // Same confinement as an edit: the child runs in the destination's PARENT with the leaf
        // directory name.
        (string parent, string leaf) = confine(request.OutputDir.TrimEnd('/', '\\'));
        IReadOnlyList<string> argv = CliArgvBuilder.BuildScrapeArgv(request with { OutputDir = leaf });
        CliOutput output = await spawnAsync(argv, ct, parent).ConfigureAwait(false);
        if (!output.Success)
        {
            throw new StencilCliException(CliOutcomeParser.ExtractErrors(output.Stderr));
        }
        return Confine(request.OutputDir, parent, CliOutcomeParser.ParseScraped(output.Stderr));
    }

    // A scraped page can make the CLI print a forged `wrote` line, so a file is kept only when it resolves
    // inside the run's own output directory; the directory falls back to that one likewise.
    public static ScrapeResult Confine(string outputDir, string parent, ScrapeResult scraped)
    {
        string directory = Path.Combine(parent, scraped.Directory);
        return new ScrapeResult(
            IsInside(outputDir, directory) || samePath(outputDir, directory) ? directory : outputDir,
            [.. scraped.Files.Select(f => f with { Path = Path.Combine(parent, f.Path) }).Where(f => IsInside(outputDir, f.Path))]);
    }

    // True when path, `..` resolved, lies strictly below root and no component between them is a link.
    public static bool IsInside(string root, string path)
    {
        string top = Path.TrimEndingDirectorySeparator(Path.GetFullPath(root));
        string full = Path.GetFullPath(path);
        if (!full.StartsWith(top + Path.DirectorySeparatorChar, StringComparison.Ordinal))
        {
            return false;
        }
        for (string? at = full; at is not null && at.Length > top.Length; at = Path.GetDirectoryName(at))
        {
            FileSystemInfo node = Directory.Exists(at) ? new DirectoryInfo(at) : new FileInfo(at);
            if (node.Exists && node.LinkTarget is not null)
            {
                return false;
            }
        }
        return true;
    }

    private static bool samePath(string a, string b) => string.Equals(
        Path.TrimEndingDirectorySeparator(Path.GetFullPath(a)),
        Path.TrimEndingDirectorySeparator(Path.GetFullPath(b)), StringComparison.Ordinal);

    // Plan mode fetches, decodes and writes nothing, so it carries no --confine-output; the child still runs
    // in the script's own folder with the leaf, keeping the workspace path out of the envelope.
    public async Task<ScriptPlan> ScriptPlanAsync(
        string scriptPath, string? input = null, CancellationToken ct = default)
    {
        (string dir, string leaf) = confine(scriptPath);
        IReadOnlyList<string> argv = CliArgvBuilder.BuildScriptPlanArgv(leaf, beside(dir, input));
        CliOutput output = await spawnAsync(argv, ct, dir).ConfigureAwait(false);
        // A script with an error exits 1 but still prints its envelope, so only a missing one fails.
        if (output.Stdout.Trim().Length == 0)
        {
            throw new StencilCliException(CliOutcomeParser.ExtractErrors(output.Stderr));
        }
        return CliOutcomeParser.ParseScriptPlan(output.Stdout);
    }

    // The reply rides stdin and nothing is written; an invalid plan exits 1 but still prints its verdict.
    public async Task<PlanCheck> PlanCheckAsync(string reply, CancellationToken ct = default)
    {
        CliOutput output = await spawnAsync(CliArgvBuilder.BuildPlanCheckArgv(), ct, "", reply).ConfigureAwait(false);
        if (output.Stdout.Trim().Length == 0)
        {
            throw new StencilCliException(CliOutcomeParser.ExtractErrors(output.Stderr));
        }
        return CliOutcomeParser.ParsePlanCheck(output.Stdout);
    }

    // Report mode: the line sets ride stdin and nothing is written, so no --confine-output.
    public async Task<LineMerge> MergeLinesAsync(IReadOnlyList<LayoutLine> peer, IReadOnlyList<LayoutLine> local,
        IReadOnlyList<LayoutLine> seen, CancellationToken ct = default)
    {
        string input = CliArgvBuilder.BuildMergeLinesInput(peer, local, seen);
        CliOutput output = await spawnAsync(CliArgvBuilder.BuildMergeLinesArgv(), ct, "", input).ConfigureAwait(false);
        if (!output.Success)
        {
            throw new StencilCliException(CliOutcomeParser.ExtractErrors(output.Stderr));
        }
        return CliOutcomeParser.ParseMergeLines(output.Stdout);
    }

    // An input already sitting beside the script is passed as its leaf, so no workspace path can
    // ride into the envelope's save targets.
    private static string? beside(string dir, string? input) =>
        input is null || !string.Equals(Path.GetDirectoryName(input), dir, StringComparison.Ordinal)
            ? input
            : Path.GetFileName(input);

    // A bare name keeps the caller's own working directory.
    private static (string Dir, string Leaf) confine(string destination)
    {
        string dir = Path.GetDirectoryName(destination) ?? "";
        return (dir.Length == 0 ? Directory.GetCurrentDirectory() : dir, Path.GetFileName(destination));
    }

    // Bounded by the spawn gate and by BotOptions.CliTimeout, so a hung run can't pin a scarce slot
    // forever.
    private async Task<CliOutput> spawnAsync(
        IReadOnlyList<string> argv, CancellationToken ct, string workingDirectory, string? stdin = null)
    {
        await _spawnGate.WaitAsync(ct).ConfigureAwait(false);
        try
        {
            string bin = StencilCliLocator.FindCli(_options.CliPath);
            ProcessOutcome outcome = await ProcessRunner
                .RunAsync(bin, [_flagNoLaunchLinks, .. argv], _options.CliTimeout, ct, _noColor, workingDirectory, stdin)
                .ConfigureAwait(false);
            return outcome switch
            {
                ProcessCompleted completed => new CliOutput(completed.ExitCode == 0, completed.Stderr, completed.Stdout),
                ProcessStartFailed failed => throw StencilCliException.Deployment(
                    StencilCliLocator.UNAVAILABLE_MESSAGE,
                    $"failed to run the stencil CLI ({bin}): {failed.Message}"),
                _ => throw new StencilCliException(
                    $"the stencil CLI timed out after {_options.CliTimeout.TotalSeconds:0}s and was terminated"),
            };
        }
        finally
        {
            _spawnGate.Release();
        }
    }

    // The CLI prints ANSI-coloured errors unless told not to. STENCIL_FETCH_STRICT keeps the bot's own
    // loopback refusal (RemoteImageUrl) through the CLI: a chat's URL is never the operator's own.
    private static readonly IReadOnlyDictionary<string, string> _noColor =
        new Dictionary<string, string> { ["NO_COLOR"] = "1", ["STENCIL_FETCH_STRICT"] = "1" };

    // Leads every argv: a launch link a chat hands over is refused, never read as a server to open.
    private const string _flagNoLaunchLinks = "--no-launch-links";

    private readonly record struct CliOutput(bool Success, string Stderr, string Stdout);
}
