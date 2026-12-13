namespace Stencil.TelegramBot.Application.Llm.Plan;

// The §10 user-echo guard's reading of one piece of the user's own text (llm-profiles.md, "The
// user-echo guard"); port of cli/src/llm/plan/guards.zig `wholeWordIn`, pinned by
// common/fixtures/llm/userEcho. The bot runs no path op, so only the URL half is here.
public static class UserEcho
{
    private const string _opening = "([{";
    private const string _closing = ")]}.,;:!?";

    // `value` stands in `text` as a whole word: after the text's start or a separator, before its end
    // or one, opening brackets ahead and closing ones or sentence punctuation behind. Ordinal.
    public static bool WholeWordIn(string text, string value)
    {
        if (value.Length == 0)
        {
            return false;
        }
        for (int at = text.IndexOf(value, StringComparison.Ordinal); at >= 0;
            at = text.IndexOf(value, at + 1, StringComparison.Ordinal))
        {
            int open = at;
            while (open > 0 && _opening.Contains(text[open - 1]))
            {
                open--;
            }
            if (open != 0 && !separates(text[open - 1]))
            {
                continue;
            }
            int close = at + value.Length;
            while (close < text.Length && _closing.Contains(text[close]))
            {
                close++;
            }
            if (close == text.Length || separates(text[close]))
            {
                return true;
            }
        }
        return false;
    }

    // ASCII whitespace, a quote or an angle bracket.
    private static bool separates(char c) =>
        c is ' ' or '\t' or '\n' or '\r' or '\v' or '\f' or '<' or '>' or '"' or '\'' or '`';
}
