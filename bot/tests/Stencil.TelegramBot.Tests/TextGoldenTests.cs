using System.Reflection;
using System.Text;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Commands;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Tests;

/// <summary>Byte-exact goldens for the bot's user-facing text: the <see cref="Replies"/> fixed strings, every inline-keyboard label + callback token in <see cref="Keyboards"/>, and the <see cref="BotCommandList"/> menu. Rewrite with <c>BOT_UPDATE_GOLDENS=1 dotnet test</c>.</summary>
public sealed class TextGoldenTests
{
    [Fact]
    public void Should_Match_The_Golden_For_Replies_Fixed_Strings() =>
        TextGolden.Check("replies.txt", buildReplies());

    [Fact]
    public void Should_Match_The_Golden_For_Keyboard_Labels_And_Tokens() =>
        TextGolden.Check("keyboards.txt", buildKeyboards());

    [Fact]
    public void Should_Match_The_Golden_For_The_Bot_Command_Menu() =>
        TextGolden.Check("commands.txt", buildCommands());

    /// <summary>Every no-argument public string builder on <see cref="Replies"/>, enumerated by reflection so a new one shows up here instead of going unpinned, plus the handful whose only argument is a flag.</summary>
    private static string buildReplies()
    {
        StringBuilder sb = new();
        foreach (Replies.Tone tone in Enum.GetValues<Replies.Tone>().OrderBy(Replies.ToneKey, StringComparer.Ordinal))
        {
            section(sb, $"Glyph({Replies.ToneKey(tone)})", Replies.Glyph(tone));
        }
        MethodInfo[] fixedStrings = typeof(Replies)
            .GetMethods(BindingFlags.Public | BindingFlags.Static)
            .Where(m => m.ReturnType == typeof(string) && m.GetParameters().Length == 0)
            .OrderBy(m => m.Name, StringComparer.Ordinal)
            .ToArray();
        Assert.NotEmpty(fixedStrings);
        foreach (MethodInfo m in fixedStrings)
        {
            section(sb, $"{m.Name}()", (string)m.Invoke(null, null)!);
        }
        foreach (bool flag in new[] { false, true })
        {
            section(sb, $"ChatHistoryCleared({flagText(flag)})", Replies.ChatHistoryCleared(flag));
            section(sb, $"ChatSaveStatus({flagText(flag)})", Replies.ChatSaveStatus(flag));
        }
        section(sb, "ChatRestored(1)", Replies.ChatRestored(1));
        section(sb, "ChatRestored(3)", Replies.ChatRestored(3));
        section(sb, "ConnectionsText([])", Replies.ConnectionsText([]));
        section(sb, "ConnectionsText([], \"admin\")", Replies.ConnectionsText([], "admin"));
        section(sb, "ProjectsText([])", Replies.ProjectsText([]));
        section(sb, "ExpiryPrompt(0)", Replies.ExpiryPrompt(0));
        section(sb, "ExpiryPrompt(1767225600000)", Replies.ExpiryPrompt(1767225600000));
        section(sb, "DeleteConfirmPrompt(\"Poster\", null)", Replies.DeleteConfirmPrompt("Poster", null));
        section(sb, "DeleteConfirmPrompt(\"Poster\", \"http://localhost:8090\")",
            Replies.DeleteConfirmPrompt("Poster", "http://localhost:8090"));
        section(sb, "DesktopLink(\"Poster\", \"https://s/launch.html\", loopback: false)",
            Replies.DesktopLink("Poster", "https://s/launch.html", false));
        section(sb, "DesktopLink(\"Poster\", \"http://localhost:8080/launch.html\", loopback: true)",
            Replies.DesktopLink("Poster", "http://localhost:8080/launch.html", true));
        foreach (string value in new[] { "", "#ff5623" })
        {
            section(sb, $"ProjectColorSet(\"{value}\")", Replies.ProjectColorSet(value));
            section(sb, $"BlankColorCurrent(\"{value}\")", Replies.BlankColorCurrent(value));
            section(sb, $"BlankColorSet(\"{value}\")", Replies.BlankColorSet(value));
        }
        foreach (string value in new[] { "", "Poster draft" })
        {
            section(sb, $"ProjectDescriptionSet(\"{value}\")", Replies.ProjectDescriptionSet(value));
            section(sb, $"DescriptionHeld(\"{value}\")", Replies.DescriptionHeld(value));
            section(sb, $"DescriptionAsk(\"{value}\")", Replies.DescriptionAsk(value));
        }
        section(sb, "PictureCaption(2, 3)", Replies.PictureCaption(2, 3));
        section(sb, "PictureOpened(\"Poster (generated)\")", Replies.PictureOpened("Poster (generated)"));
        section(sb, "PictureSavedLocal(\"Generated image\")", Replies.PictureSavedLocal("Generated image"));
        section(sb, "PictureSavedLocal(\"Poster (generated)\", described)", Replies.PictureSavedLocal("Poster (generated)", "Generated from \"Poster\""));
        section(sb, "PictureSavedServer(\"Poster (generated) 2\", \"https://stencil.example\")",
            Replies.PictureSavedServer("Poster (generated) 2", "https://stencil.example"));
        section(sb, "PictureSaveFailed(\"Connect to a server first.\")", Replies.PictureSaveFailed("Connect to a server first."));
        section(sb, "ClipNoFrame(\"image/gif\")", Replies.ClipNoFrame("image/gif"));
        section(sb, "ClipNoFrame(\"video/mp4\")", Replies.ClipNoFrame("video/mp4"));
        section(sb, "ExpirySet(0, \"\")", Replies.ExpirySet(0, ""));
        section(sb, "ExpirySet(1767225600000, \"3 days\")", Replies.ExpirySet(1767225600000, "3 days"));
        return sb.ToString();
    }

    /// <summary>Every keyboard, row by row, as <c>label => callback token</c>.</summary>
    private static string buildKeyboards()
    {
        LlmProfile[] profiles =
        [
            new() { Name = "local", Label = "Local (Ollama)", Options = new LlmOptions { Provider = "ollama", BaseUrl = "http://localhost:11434", Model = "llama3" } },
            new() { Name = "studio", Label = "LM Studio", Options = new LlmOptions { Provider = "openai-compat", BaseUrl = "http://localhost:1234/v1", Model = "gpt-oss" } },
        ];
        StringBuilder sb = new();
        keyboard(sb, "AskCardKeyboard([\"Left\", \"Right\"], multi: false, picked: [], allowCustom: false)",
            Keyboards.AskCardKeyboard(["Left", "Right"], false, [], false));
        keyboard(sb, "AskCardKeyboard([\"Left\", \"Right\"], multi: true, picked: [1], allowCustom: true)",
            Keyboards.AskCardKeyboard(["Left", "Right"], true, [1], true));
        keyboard(sb, "ChatApiMenu(profiles, \"studio\")", Keyboards.ChatApiMenu(profiles, "studio"));
        keyboard(sb, "ChatModeMenu(saveChats: false)", Keyboards.ChatModeMenu(false));
        keyboard(sb, "ChatModeMenu(saveChats: true)", Keyboards.ChatModeMenu(true));
        keyboard(sb, "ClearChatConfirmMenu()", Keyboards.ClearChatConfirmMenu());
        keyboard(sb, "DeleteConfirmMenu()", Keyboards.DeleteConfirmMenu());
        keyboard(sb, "DownloadSubmenu(hasEdits: false)", Keyboards.DownloadSubmenu(false));
        keyboard(sb, "DownloadSubmenu(hasEdits: true)", Keyboards.DownloadSubmenu(true));
        keyboard(sb, "DrawSubmenu()", Keyboards.DrawSubmenu());
        keyboard(sb, "EditMenu(hasActiveProject: false)", Keyboards.EditMenu(false));
        keyboard(sb, "EditMenu(hasActiveProject: true)", Keyboards.EditMenu(true));
        keyboard(sb, "EditSubmenu()", Keyboards.EditSubmenu());
        keyboard(sb, "EditSubmenu(pageFit: fitPortrait)", Keyboards.EditSubmenu("fitPortrait"));
        keyboard(sb, "ExpirationMenu()", Keyboards.ExpirationMenu());
        keyboard(sb, "FilterSubmenu()", Keyboards.FilterSubmenu());
        keyboard(sb, "MainMenu()", Keyboards.MainMenu());
        keyboard(sb, "PageFitSubmenu(crop)", Keyboards.PageFitSubmenu(null, null));
        keyboard(sb, "PageFitSubmenu(placePortrait, topLeft)", Keyboards.PageFitSubmenu("placePortrait", "topLeft"));
        keyboard(sb, "PictureMenu(\"0a1b2c3d\", 2)", Keyboards.PictureMenu("0a1b2c3d", 2));
        keyboard(sb, "PictureDestinations(\"0a1b2c3d\", 2, [two servers])",
            Keyboards.PictureDestinations("0a1b2c3d", 2, ["https://stencil.example", "http://localhost:8090"]));
        keyboard(sb, "RetryPrompt()", Keyboards.RetryPrompt());
        keyboard(sb, "StatusMenu(hasActiveProject: false)", Keyboards.StatusMenu(false));
        keyboard(sb, "StatusMenu(hasActiveProject: true)", Keyboards.StatusMenu(true));
        keyboard(sb, "StopPrompt()", Keyboards.StopPrompt());
        return sb.ToString();
    }

    private static string buildCommands()
    {
        StringBuilder sb = new();
        foreach (var c in BotCommandList.All())
        {
            sb.Append('/').Append(c.Command).Append(" — ").Append(c.Description).Append('\n');
        }
        return sb.ToString();
    }

    private static string flagText(bool value) => value ? "true" : "false";

    private static void section(StringBuilder sb, string header, string body) =>
        sb.Append("== ").Append(header).Append('\n').Append(body).Append("\n\n");

    private static void keyboard(StringBuilder sb, string header, InlineKeyboardMarkup markup)
    {
        sb.Append("== ").Append(header).Append('\n');
        foreach (IEnumerable<InlineKeyboardButton> row in markup.InlineKeyboard)
        {
            sb.Append(string.Join("  |  ", row.Select(b => $"{b.Text} => {b.CallbackData}"))).Append('\n');
        }
        sb.Append('\n');
    }
}

/// <summary>Byte-exact golden files under <c>bot/tests/Stencil.TelegramBot.Tests/Goldens/</c>, located off the repo root as <see cref="SharedFixtures"/> does. <c>BOT_UPDATE_GOLDENS=1</c> rewrites them instead of asserting.</summary>
internal static class TextGolden
{
    public static void Check(string name, string actual)
    {
        string path = SharedFixtures.PathOf("bot", "tests", "Stencil.TelegramBot.Tests", "Goldens", name);
        if (Environment.GetEnvironmentVariable("BOT_UPDATE_GOLDENS") == "1")
        {
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            File.WriteAllText(path, actual);
            return;
        }
        Assert.True(File.Exists(path), $"missing golden {path} — rerun with BOT_UPDATE_GOLDENS=1");
        string expected = File.ReadAllText(path);
        if (expected == actual)
        {
            return;
        }
        Assert.Fail($"golden {name} differs (BOT_UPDATE_GOLDENS=1 to rewrite):\n{diff(expected, actual)}");
    }

    /// <summary>The first few differing lines, so a failure names the wording that moved.</summary>
    private static string diff(string expected, string actual)
    {
        string[] want = expected.Split('\n');
        string[] got = actual.Split('\n');
        StringBuilder sb = new();
        int shown = 0;
        for (int i = 0; i < Math.Max(want.Length, got.Length) && shown < 12; i++)
        {
            string w = i < want.Length ? want[i] : "<eof>";
            string g = i < got.Length ? got[i] : "<eof>";
            if (w == g)
            {
                continue;
            }
            sb.Append($"  line {i + 1}:\n    want {w}\n    got  {g}\n");
            shown++;
        }
        if (shown == 0)
        {
            sb.Append($"  identical line-wise; lengths {expected.Length} vs {actual.Length}\n");
        }
        return sb.ToString();
    }
}
