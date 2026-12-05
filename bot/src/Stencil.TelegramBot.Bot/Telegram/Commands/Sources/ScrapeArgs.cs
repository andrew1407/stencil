using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Bot.Telegram.Messaging;

namespace Stencil.TelegramBot.Bot.Telegram.Commands.Sources;

// The argument forms of /sourcesite and /sourceupload, read into the CLI's scrape request; a
// refused token comes back as the reply that names it.
public static class ScrapeArgs
{
    // A bare integer is the item count, everything else a key=value option.
    public static bool TryParseSite(string url, IReadOnlyList<string> args, out ScrapeRequest request, out string? error)
    {
        error = null;
        request = new ScrapeRequest { Url = url };
        int? count = null, group = null, minW = null, maxW = null, minH = null, maxH = null;
        string? filter = null, format = null, name = null;
        for (int i = 1; i < args.Count; i++)
        {
            string token = args[i];
            int eq = token.IndexOf('=');
            if (eq < 0)
            {
                if (int.TryParse(token, out int bare) && bare >= 0)
                {
                    count = bare;
                    continue;
                }
                error = Replies.OptionUnknown(token);
                return false;
            }
            string key = token[..eq].ToLowerInvariant();
            string value = token[(eq + 1)..];
            switch (key)
            {
                case "count": if (!setInt(ref count, value, key, out error)) return false; break;
                case "group": if (!setInt(ref group, value, key, out error)) return false; break;
                case "minw" or "minwidth": if (!setInt(ref minW, value, key, out error)) return false; break;
                case "maxw" or "maxwidth": if (!setInt(ref maxW, value, key, out error)) return false; break;
                case "minh" or "minheight": if (!setInt(ref minH, value, key, out error)) return false; break;
                case "maxh" or "maxheight": if (!setInt(ref maxH, value, key, out error)) return false; break;
                case "filter": filter = value; break;
                case "format": format = value; break;
                case "name": name = value; break;
                default:
                    error = Replies.OptionUnknown(key);
                    return false;
            }
        }
        request = new ScrapeRequest
        {
            Url = url,
            // No count defaults to 5 (a chat-sized page); an explicit 0 rides through as
            // --source-count 0 = every match.
            Count = count ?? 5,
            Group = group,
            Filter = filter,
            Format = format,
            Name = name,
            MinWidth = minW,
            MaxWidth = maxW,
            MinHeight = minH,
            MaxHeight = maxH,
        };
        return true;
    }

    // Stills only, Count = 1, Group = index so the CLI's paging window isolates one still.
    public static bool TryParseUpload(string url, IReadOnlyList<string> args, out ScrapeRequest request, out int index, out string? error)
    {
        error = null;
        index = 0;
        request = new ScrapeRequest { Url = url };
        int? minW = null, maxW = null, minH = null, maxH = null;
        string? format = null, name = null;
        for (int i = 1; i < args.Count; i++)
        {
            string token = args[i];
            int eq = token.IndexOf('=');
            if (eq < 0)
            {
                if (int.TryParse(token, out int bare) && bare >= 0)
                {
                    index = bare;
                    continue;
                }
                error = Replies.OptionUnknown(token);
                return false;
            }
            string key = token[..eq].ToLowerInvariant();
            string value = token[(eq + 1)..];
            switch (key)
            {
                case "index":
                    int? idx = null;
                    if (!setInt(ref idx, value, key, out error)) return false;
                    index = idx!.Value;
                    break;
                case "minw" or "minwidth": if (!setInt(ref minW, value, key, out error)) return false; break;
                case "maxw" or "maxwidth": if (!setInt(ref maxW, value, key, out error)) return false; break;
                case "minh" or "minheight": if (!setInt(ref minH, value, key, out error)) return false; break;
                case "maxh" or "maxheight": if (!setInt(ref maxH, value, key, out error)) return false; break;
                case "format": format = value; break;
                case "name": name = value; break;
                default:
                    error = Replies.OptionUnknown(key);
                    return false;
            }
        }
        request = new ScrapeRequest
        {
            Url = url,
            Filter = "img|background|poster",
            Format = format,
            Name = name,
            Count = 1,
            Group = index,
            MinWidth = minW,
            MaxWidth = maxW,
            MinHeight = minH,
            MaxHeight = maxH,
        };
        return true;
    }

    private static bool setInt(ref int? target, string value, string key, out string? error)
    {
        if (int.TryParse(value, out int parsed) && parsed >= 0)
        {
            target = parsed;
            error = null;
            return true;
        }
        error = Replies.OptionNotCount(key, value);
        return false;
    }
}
