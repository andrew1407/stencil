namespace Stencil.TelegramBot.Application.Llm;

// The statement split of contracts/stc/stc-contract.md §1, enough to tell whether a script opens its own
// image: a newline or a ';' ends a statement, a quoted string runs to its closing quote, and a '#' that
// starts a token (and is no hex colour) comments out the rest of its line.
public static class ScriptStatements
{
    public static bool BringsOwnSource(string text)
    {
        foreach (string statement in split(text))
        {
            string trimmed = statement.TrimStart();
            if (trimmed.StartsWith("@source", StringComparison.OrdinalIgnoreCase)
                && (trimmed.Length == 7 || !isWordChar(trimmed[7])))
            {
                return true;
            }
        }
        return false;
    }

    private static IEnumerable<string> split(string text)
    {
        System.Text.StringBuilder current = new();
        bool quoted = false;
        for (int i = 0; i < text.Length; i++)
        {
            char c = text[i];
            if (quoted)
            {
                current.Append(c);
                if (c == '\\' && i + 1 < text.Length)
                {
                    current.Append(text[++i]);
                }
                else if (c == '"')
                {
                    quoted = false;
                }
                continue;
            }
            if (c == '\n' || c == ';')
            {
                yield return current.ToString();
                current.Clear();
                continue;
            }
            if (c == '#' && (i == 0 || isSpace(text[i - 1]) || text[i - 1] == ';') && !isHexColour(text, i))
            {
                while (i + 1 < text.Length && text[i + 1] != '\n')
                {
                    i++;
                }
                continue;
            }
            quoted = c == '"';
            current.Append(c);
        }
        yield return current.ToString();
    }

    // #rgb, #rgba, #rrggbb or #rrggbbaa, ending the token.
    private static bool isHexColour(string text, int hash)
    {
        int end = hash + 1;
        while (end < text.Length && Uri.IsHexDigit(text[end]))
        {
            end++;
        }
        int digits = end - hash - 1;
        return digits is 3 or 4 or 6 or 8 && (end == text.Length || isSpace(text[end]) || text[end] == ';');
    }

    private static bool isSpace(char c) => c is ' ' or '\t' or '\r' or '\n' or '\v' or '\f';

    private static bool isWordChar(char c) => char.IsAsciiLetterOrDigit(c) || c == '-';
}
