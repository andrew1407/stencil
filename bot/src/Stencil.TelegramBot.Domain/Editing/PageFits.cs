using System.Text.Json;

namespace Stencil.TelegramBot.Domain.Editing;

// How image pixels map onto the page in cm (the image is never resampled): PAGE_FIT in the embedded
// common/config/constants.json, the CLI's --page-fit / --page-anchor vocabulary. Order is the JSON's own.
public static class PageFits
{
    private const string _resourceName = "Stencil.TelegramBot.Domain.Assets.constants.json";

    private sealed record Table(
        IReadOnlyList<(string Name, string Label)> Modes,
        IReadOnlyList<(string Name, string Label)> Anchors,
        string DefaultMode,
        string DefaultAnchor);

    private static readonly Lazy<Table> _table = new(load);

    public static IReadOnlyList<(string Name, string Label)> Modes => _table.Value.Modes;

    public static IReadOnlyList<(string Name, string Label)> Anchors => _table.Value.Anchors;

    public static string DefaultMode => _table.Value.DefaultMode;

    public static string DefaultAnchor => _table.Value.DefaultAnchor;

    // Case-insensitive (fitportrait → fitPortrait); false for anything the table lacks.
    public static bool TryMode(string? value, out string canonical) => tryFind(Modes, value, out canonical);

    public static bool TryAnchor(string? value, out string canonical) => tryFind(Anchors, value, out canonical);

    // The anchor is read only by the place modes (placePortrait, placeLandscape).
    public static bool IsPlace(string? mode) =>
        mode is not null && mode.StartsWith("place", StringComparison.Ordinal);

    public static string ModeLabel(string mode) => labelOf(Modes, mode);

    public static string AnchorLabel(string anchor) => labelOf(Anchors, anchor);

    private static string labelOf(IReadOnlyList<(string Name, string Label)> list, string name) =>
        list.FirstOrDefault(e => e.Name == name).Label ?? name;

    private static bool tryFind(IReadOnlyList<(string Name, string Label)> list, string? value, out string canonical)
    {
        foreach (var (name, _) in list)
        {
            if (name.Equals(value?.Trim(), StringComparison.OrdinalIgnoreCase))
            {
                canonical = name;
                return true;
            }
        }
        canonical = "";
        return false;
    }

    private static Table load()
    {
        using Stream stream = typeof(PageFits).Assembly.GetManifestResourceStream(_resourceName)
            ?? throw new InvalidOperationException($"embedded resource {_resourceName} is missing");
        using JsonDocument doc = JsonDocument.Parse(stream);
        JsonElement fit = doc.RootElement.GetProperty("PAGE_FIT");
        List<(string, string)> modes = [.. fit.GetProperty("modes").EnumerateObject()
            .Select(static m => (m.Name, m.Value.GetString()!))];
        JsonElement labels = fit.GetProperty("anchorLabels");
        List<(string, string)> anchors = [.. fit.GetProperty("anchors").EnumerateObject()
            .Select(a => (a.Name, labels.GetProperty(a.Name).GetString()!))];
        return new Table(modes, anchors, fit.GetProperty("default").GetString()!, fit.GetProperty("defaultAnchor").GetString()!);
    }
}
