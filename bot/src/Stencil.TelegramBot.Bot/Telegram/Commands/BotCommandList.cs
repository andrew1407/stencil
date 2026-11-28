using Stencil.TelegramBot.Bot.Telegram.Api;

namespace Stencil.TelegramBot.Bot.Telegram.Commands;

// Registered with Telegram on startup so "/" autocomplete matches botCommands.json. Telegram wants
// lowercase, hyphen-free names; hyphenated spellings are aliases.
public static class BotCommandList
{
    public static IReadOnlyList<MenuCommand> All() =>
        BotCommands.All.Where(c => c.Menu is not null).Select(c => new MenuCommand(c.Verb, c.Menu!)).ToList();
}
