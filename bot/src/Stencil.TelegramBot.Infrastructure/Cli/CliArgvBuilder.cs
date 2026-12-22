using System.Globalization;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Exceptions;

namespace Stencil.TelegramBot.Infrastructure.Cli;

// A port of mcp's build_argv, with the same validation invariants; argv order is cosmetic, the
// pipeline order is the CLI's own.
public static partial class CliArgvBuilder
{
    // The exact option strings of cli/src/args.zig (cli/CONTRACT.md §1) — the peer of mcp's FLAG_*
    // consts.
    private const string _flagInput = "-i";
    private const string _flagBlank = "--blank";
    private const string _flagFrame = "-f";
    private const string _flagCrop = "-c";
    private const string _flagLandscape = "--landscape";
    private const string _flagRotate = "-r";
    private const string _flagFlip = "--flip";
    private const string _flagTilt = "--tilt";
    private const string _flagTiltAt = "--tilt-at";
    private const string _flagLayout = "-l";
    private const string _flagFilter = "--filter";
    private const string _flagPageFit = "--page-fit";
    private const string _flagPageAnchor = "--page-anchor";
    private const string _flagConfineOutput = "--confine-output";
    public static IReadOnlyList<string> BuildArgv(EditRequest req)
    {
        bool hasInput = req.Input is not null;
        bool hasBlank = req.Blank is not null;
        if (hasInput && hasBlank)
        {
            throw new StencilCliException("`input` and `blank` are mutually exclusive — pass only one");
        }
        if (!hasInput && !hasBlank)
        {
            throw new StencilCliException(
                "no source — pass `input` (a path/URL) or `blank`");
        }
        if (string.IsNullOrWhiteSpace(req.Output))
        {
            throw new StencilCliException("`output` must not be empty");
        }
        // Flag-injection guard (mcp build_argv): no `--` terminator, so an output like `--landscape`
        // would parse as a flag.
        if (req.Output.StartsWith('-'))
        {
            throw new StencilCliException(
                $"`output` must not start with '-' (got \"{req.Output}\") — a dash-leading value " +
                "would be parsed as a CLI flag, not the output path");
        }

        List<string> argv = new();

        if (req.Input is not null)
        {
            argv.Add(_flagInput);
            argv.Add(req.Input);
        }

        if (req.Blank is BlankSpec blank)
        {
            argv.Add(_flagBlank);
            bool hasWidth = blank.Width is not null;
            bool hasHeight = blank.Height is not null;
            if (blank.Page is not null && (hasWidth || hasHeight))
            {
                throw new StencilCliException(
                    "`blank.page` and `blank.width`/`blank.height` are mutually exclusive — " +
                    "name a page format or give pixel dims, not both");
            }
            if (blank.Page is not null)
            {
                argv.Add(blank.Page);
            }
            else if (hasWidth && hasHeight)
            {
                argv.Add(blank.Width!.Value.ToString());
                argv.Add(blank.Height!.Value.ToString());
            }
            else if (hasWidth || hasHeight)
            {
                throw new StencilCliException(
                    "`blank.width` and `blank.height` must be given together (or omit both for A4)");
            }
            if (blank.Color is not null)
            {
                // The CLI SKIPS a colour it can't parse (the blank would come out white), so reject
                // it here like mcp does.
                if (!ColorSpec.IsValid(blank.Color))
                {
                    throw new StencilCliException(
                        $"`blank.color` isn't a colour the CLI understands (got \"{blank.Color}\") — " +
                        "use #rgb/#rrggbb/#rrggbbaa, a CSS colour name, or transparent");
                }
                argv.Add(blank.Color);
            }
        }

        if (req.Frame is int frame)
        {
            argv.AddRange([_flagFrame, frame.ToString()]);
        }

        if (req.CropSpec is not null)
        {
            string spec = req.CropSpec.Trim();
            if (spec.Length != 0)
            {
                argv.Add(_flagCrop);
                argv.Add(spec);
            }
        }

        if (req.Landscape)
        {
            argv.Add(_flagLandscape);
        }

        if (req.Flip)
        {
            argv.Add(_flagFlip);
        }

        if (req.Rotate is int rotate)
        {
            argv.AddRange([_flagRotate, rotate.ToString()]);
        }

        addTilt(argv, req.Tilt);

        if (req.LayoutPath is not null)
        {
            argv.AddRange([_flagLayout, req.LayoutPath]);
        }

        if (req.Filter is not null)
        {
            argv.AddRange([_flagFilter, req.Filter]);
        }

        addPageFit(argv, req.PageFit, req.PageAnchor);

        // The adapter forwards paths it did not author; ProcessStencilCli picks the working
        // directory and passes the leaf.
        argv.Add(_flagConfineOutput);
        argv.Add(req.Output);
        return argv;
    }

    // Numbers in their shortest round-trip form (7.5, 30, -12.25), as mcp writes them.
    private static void addTilt(List<string> argv, TiltSpec? tilt)
    {
        if (tilt is null)
        {
            return;
        }
        if (!(tilt.Degrees is >= -360 and <= 360))
        {
            throw new StencilCliException($"`tilt` {number(tilt.Degrees)} is out of range — pass degrees in -360..360");
        }
        argv.AddRange([_flagTilt, number(tilt.Degrees)]);
        if (tilt.X is double x && tilt.Y is double y)
        {
            argv.AddRange([_flagTiltAt, $"{number(x)},{number(y)}"]);
        }
    }

    private static string number(double v) => v.ToString("R", CultureInfo.InvariantCulture);

    // The CLI refuses an unknown value, so it is refused here first, like a bad colour.
    private static void addPageFit(List<string> argv, string? fit, string? anchor)
    {
        if (fit is null)
        {
            return;
        }
        if (!PageFits.TryMode(fit, out string mode))
        {
            throw new StencilCliException($"`pageFit` isn't a page-fit mode (got \"{fit}\")");
        }
        if (mode != PageFits.DefaultMode)
        {
            argv.AddRange([_flagPageFit, mode]);
        }
        if (anchor is null || !PageFits.IsPlace(mode))
        {
            return;
        }
        if (!PageFits.TryAnchor(anchor, out string canonical))
        {
            throw new StencilCliException($"`pageAnchor` isn't a page anchor (got \"{anchor}\")");
        }
        if (canonical != PageFits.DefaultAnchor)
        {
            argv.AddRange([_flagPageAnchor, canonical]);
        }
    }
}
