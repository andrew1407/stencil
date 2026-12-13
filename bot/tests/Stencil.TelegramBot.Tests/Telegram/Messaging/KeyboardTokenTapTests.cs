using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Tests.Llm.Conversation;

namespace Stencil.TelegramBot.Tests.Telegram.Messaging;

/// <summary>Every button the keyboards golden lists, tapped through the real <see cref="CallbackAction"/> with a project open: the tap reaches a handler that answers in the chat — never the unknown-command reply, never an exception. The families that need a pending card, a stored picture or a running turn (<c>ask:</c>, <c>api:</c>, <c>pic:</c>, <c>retry:</c>, <c>stop:</c>) are tapped by their own suites.</summary>
public sealed class KeyboardTokenTapTests : ChatPersistenceTestBase
{
    private static readonly string[] _stateful = ["ask:", "api:", "pic:", "retry:", "stop:"];

    public static TheoryData<string> Tokens()
    {
        string golden = File.ReadAllText(SharedFixtures.PathOf(
            "bot", "tests", "Stencil.TelegramBot.Tests", "Goldens", "keyboards.txt"));
        return [.. golden.Split('\n')
            .Where(static line => !line.StartsWith("==", StringComparison.Ordinal) && line.Contains(" => ", StringComparison.Ordinal))
            .SelectMany(static line => line.Split("  |  "))
            .Select(static button => button[(button.LastIndexOf(" => ", StringComparison.Ordinal) + 4)..].Trim())
            .Where(static token => !_stateful.Any(family => token.StartsWith(family, StringComparison.Ordinal)))
            .Distinct(StringComparer.Ordinal).Order(StringComparer.Ordinal)];
    }

    [Fact]
    public void Should_Walk_Every_Stateless_Token_Of_The_Golden() =>
        Assert.True(Tokens().Count >= 60, $"only {Tokens().Count} tokens read from the golden");

    [Theory]
    [MemberData(nameof(Tokens))]
    public async Task Should_Answer_A_Tap_On_Every_Button(string token)
    {
        await OpenProjectAsync();
        int before = _bot.Requests.Count;

        await Tap(token);

        object[] answers = [.. _bot.Requests.Skip(before).Where(static r => r is not AnswerCallbackQueryRequest)];
        Assert.NotEmpty(answers);
        Assert.DoesNotContain(answers.OfType<SendMessageRequest>(), m => m.Text == Replies.UnknownCommand());
    }
}
