namespace Stencil.TelegramBot.Application.Llm.Pictures;

// llm-chat.md §14.3 names and description, and §14's dropped line; twin of
// browser/js/llm/generatedPictures.js.
public static class PictureNames
{
    public const string GENERATED_IMAGE = "Generated image";

    // `source` is the open project's name, else the working image's label, else null.
    public static string Generated(string? source) =>
        string.IsNullOrWhiteSpace(source) ? GENERATED_IMAGE : $"{source.Trim()} (generated)";

    public static string Description(string? source) =>
        string.IsNullOrWhiteSpace(source) ? "" : $"Generated from \"{source.Trim()}\"";

    // `name`, `name 2`, … free among `taken`, trimmed and case-insensitive (freeProjectName).
    public static string Free(string wanted, IEnumerable<string> taken)
    {
        HashSet<string> names = new(taken.Select(static n => n.Trim()), StringComparer.OrdinalIgnoreCase);
        if (!names.Contains(wanted.Trim()))
        {
            return wanted;
        }
        for (int n = 2; n < 1000; n++)
        {
            string candidate = $"{wanted} {n}";
            if (!names.Contains(candidate))
            {
                return candidate;
            }
        }
        return wanted;
    }

    // One line however many were dropped, its count spelled per case.
    public static string DroppedNote(int n) => n <= 0
        ? ""
        : $"{n} picture{(n == 1 ? "" : "s")} from the model {(n == 1 ? "was" : "were")} dropped (unsupported or too large)";
}
