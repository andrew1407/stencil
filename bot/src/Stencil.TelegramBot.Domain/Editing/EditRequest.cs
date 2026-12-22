namespace Stencil.TelegramBot.Domain.Editing;

// One CLI command line as data; the adapter maps it to argv, mirroring mcp/src/args/ build_argv.
public sealed record EditRequest
{
    public string? Input { get; init; }
    public BlankSpec? Blank { get; init; }
    public int? Frame { get; init; }
    public string? CropSpec { get; init; }
    public bool Landscape { get; init; }
    public int? Rotate { get; init; }
    public bool Flip { get; init; }

    // After the rotate, before the layout and the filter (--tilt, --tilt-at).
    public TiltSpec? Tilt { get; init; }

    public string? LayoutPath { get; init; }
    public string? Filter { get; init; }

    // PageFits names; the default mode, or an anchor outside a place mode, adds no flag.
    public string? PageFit { get; init; }
    public string? PageAnchor { get; init; }

    // A missing/unknown extension is auto-filled by the CLI.
    public required string Output { get; init; }

    public bool Overwrite { get; init; }
}
