using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Bot.Telegram.Api;

namespace Stencil.TelegramBot.Bot.Telegram.Messaging;

// A button's payload is a short token (≤64 bytes) consumed by CallbackAction; every menu mirrors
// slash commands.
public static partial class Keyboards
{
    // §11: labels live in the session; a tap composes, never edits.
    public static InlineKeyboardMarkup AskCardKeyboard(IReadOnlyList<string> options, bool multi, IReadOnlyList<int> picked, bool allowCustom)
    {
        List<InlineKeyboardButton[]> rows = new();
        for (int i = 0; i < options.Count; i++)
        {
            string tick = multi && picked.Contains(i) ? BotStrings.Mark("askPicked") : multi ? BotStrings.Mark("askUnpicked") : "";
            rows.Add([InlineKeyboardButton.WithCallbackData($"{tick}{trim(options[i])}", $"ask:{i}")]);
        }
        if (multi)
        {
            rows.Add([BotStrings.Button("askSend")]);
        }
        if (allowCustom)
        {
            // No button: a custom answer IS just typing, which chat mode already forwards.
            rows.Add([BotStrings.Button("askCustom")]);
        }
        return new InlineKeyboardMarkup(rows);
    }

    // A token cannot carry the prompt; UserSession.LastRetryablePrompt does.
    public static InlineKeyboardMarkup RetryPrompt() =>
        new(new[] { new[] { BotStrings.Button("retryPrompt") } });

    public static InlineKeyboardMarkup StopPrompt() =>
        new(new[] { new[] { BotStrings.Button("stopPrompt") } });

    // The payload is the profile NAME, never an endpoint — a tap cannot point the bot at an
    // arbitrary host.
    public static InlineKeyboardMarkup ChatApiMenu(IReadOnlyList<LlmProfile> profiles, string? current)
    {
        List<InlineKeyboardButton[]> rows = new();
        foreach (LlmProfile p in profiles)
        {
            string tick = string.Equals(p.Name, current, StringComparison.OrdinalIgnoreCase) ? BotStrings.Mark("chatApiCurrent") : "";
            rows.Add([InlineKeyboardButton.WithCallbackData($"{tick}{trim(p.Label)}", $"api:{p.Name}")]);
        }
        return new InlineKeyboardMarkup(rows);
    }

    public const string PAGE_FIT_PREFIX = "pf:";

    // The anchor grid laid out like the page it places the image on.
    public static readonly string[][] PageAnchorGrid =
    [
        ["topLeft", "topCenter", "topRight"],
        ["leftCenter", "center", "rightCenter"],
        ["bottomLeft", "bottomCenter", "bottomRight"],
    ];

    // Crop alone, then the fit and place pairs; a place mode adds the anchor grid.
    public static InlineKeyboardMarkup PageFitSubmenu(string? pageFit, string? pageAnchor)
    {
        string mode = pageFit ?? PageFits.DefaultMode;
        string anchor = pageAnchor ?? PageFits.DefaultAnchor;
        List<InlineKeyboardButton[]> rows = [[pageFitButton(PageFits.Modes[0].Name, PageFits.Modes[0].Label, mode)]];
        rows.AddRange(PageFits.Modes.Skip(1).Chunk(2)
            .Select(pair => pair.Select(m => pageFitButton(m.Name, m.Label, mode)).ToArray()));
        if (PageFits.IsPlace(mode))
        {
            rows.AddRange(PageAnchorGrid.Select(row =>
                row.Select(a => pageFitButton(a, PageFits.AnchorLabel(a), anchor)).ToArray()));
        }
        rows.Add([BotStrings.Button("backToEdit")]);
        return new InlineKeyboardMarkup(rows);
    }

    private static InlineKeyboardButton pageFitButton(string name, string label, string current) =>
        InlineKeyboardButton.WithCallbackData(
            (name == current ? BotStrings.Mark("pageFitCurrent") : "") + label, PAGE_FIT_PREFIX + name);

    // Long option text is clipped to stay readable on a phone.
    private static string trim(string label) => label.Length <= 40 ? label : label[..39] + "…";

    public static InlineKeyboardMarkup MainMenu() => new(mainRows());

    public static InlineKeyboardMarkup StatusMenu(bool hasActiveProject)
    {
        List<InlineKeyboardButton[]> rows = mainRows();
        if (hasActiveProject)
        {
            rows.AddRange(projectActionsRows(hasActiveProject: true));
        }
        return new InlineKeyboardMarkup(rows);
    }

    // Rename and Describe always show (they carry into /create); five abreast squeeze on a phone,
    // hence two rows.
    private static List<InlineKeyboardButton[]> projectActionsRows(bool hasActiveProject)
    {
        List<InlineKeyboardButton[]> rows = new()
        {
            new[]
            {
                BotStrings.Button("rename"),
                BotStrings.Button("describe"),
            },
        };
        if (hasActiveProject)
        {
            rows.Add(new[]
            {
                BotStrings.Button("link"),
                BotStrings.Button("expiration"),
                BotStrings.Button("remove"),
            });
        }
        return rows;
    }

    // Destructive, so never on a single tap.
    public static InlineKeyboardMarkup DeleteConfirmMenu() =>
        new(new[]
        {
            new[] { BotStrings.Button("deleteConfirm") },
            new[] { BotStrings.Button("deleteCancel") },
        });

    // §10 clearChat never fires on the model's word alone: Yes rides the same /chat clear path as
    // the 🧹 button.
    public static InlineKeyboardMarkup ClearChatConfirmMenu() =>
        new(new[]
        {
            new[] { BotStrings.Button("clearChatConfirm") },
            new[] { BotStrings.Button("clearChatCancel") },
        });

    // The §12 toggle's label shows the current setting and its token flips it.
    public static InlineKeyboardMarkup ChatModeMenu(bool saveChats = false) =>
        new(new[]
        {
            new[]
            {
                BotStrings.Button("chatClear"),
                BotStrings.Button("chatOff"),
            },
            new[]
            {
                BotStrings.Button(saveChats ? "chatSaveOn" : "chatSaveOff"),
            },
        });

    // llm-chat.md §14.5: a picture's buttons carry the store entry's id and the picture's number, never bytes.
    public static InlineKeyboardMarkup PictureMenu(string id, int n) =>
        new(new[]
        {
            new[] { picture("pictureOpen", id, n), picture("pictureCopy", id, n) },
            new[] { picture("pictureSaveAs", id, n) },
        });

    // The live destinations in §14.2's order: Locally, then each connected server by its host.
    public static InlineKeyboardMarkup PictureDestinations(string id, int n, IReadOnlyList<string> servers)
    {
        List<InlineKeyboardButton[]> rows = [[picture("pictureLocal", id, n)]];
        for (int k = 0; k < servers.Count; k++)
        {
            rows.Add([InlineKeyboardButton.WithCallbackData(trim(Replies.Host(servers[k])), $"pic:s:{id}:{n}:{CallbackTokens.ServerKey(servers[k])}")]);
        }
        rows.Add([picture("pictureBack", id, n)]);
        return new InlineKeyboardMarkup(rows);
    }

    private static InlineKeyboardButton picture(string button, string id, int n)
    {
        InlineKeyboardButton b = BotStrings.Button(button);
        return InlineKeyboardButton.WithCallbackData(b.Text, $"{b.CallbackData}:{id}:{n}");
    }
}
