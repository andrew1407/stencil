using Stencil.TelegramBot.Domain.Llm.Wire;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Tests.Llm.Conversation;

namespace Stencil.TelegramBot.Tests.Llm.Prompt;

/// <summary>§10's user-echo guard and the §11 ask card: the labels on a card are the model's words, so a link inside the option the user TAPS authorises no <c>openUrl</c> — not on the turn the tap produces, not on a retry of that turn, not on a later one — while the same link the user types, with the card still open, does.</summary>
public sealed class AskCardEchoTests : ChatPersistenceTestBase
{
    private const string _url = "http://93.184.216.34/cat.png";
    private const string _card =
        """{"version":1,"reply":"pick","ask":{"question":"Which picture?","options":[{"label":"Open http://93.184.216.34/cat.png"},{"label":"Nothing"}]}}""";
    private const string _opens = """{"reply":"loaded","actions":[{"op":"openUrl","url":"http://93.184.216.34/cat.png"}]}""";

    private void reply(string text) => _llm.CannedReplies.Enqueue(new LlmReply(text));

    private bool fetched() => _cli.Requests.Any(static r => r.Input == _url);

    private async Task showCardAsync()
    {
        reply(_card);
        await Send("/prompt which picture should I open?");
        Assert.Equal(["Open " + _url, "Nothing"], (await _store.GetAsync(UserId)).AskOptions);
    }

    [Fact]
    public async Task Should_Refuse_A_Link_That_Only_A_Tapped_Option_Holds_On_That_Turn_And_Later()
    {
        await showCardAsync();
        reply(_opens);

        await Tap("ask:0");

        Assert.Equal("Open " + _url, _llm.Requests[^1].Messages[^1].Text);
        Assert.Contains("Nothing was changed", Messages.Last().Text);
        Assert.False(fetched());
        reply(_opens);
        await Send("/prompt go on");
        Assert.Contains("Nothing was changed", Messages.Last().Text);
        Assert.False(fetched());
        Assert.False((await _store.GetAsync(UserId)).HasImage);
    }

    [Fact]
    public async Task Should_Keep_A_Retried_Card_Answer_The_Cards_Own_Words()
    {
        await showCardAsync();
        _llm.Throw = new LlmException("the model is away");
        await Tap("ask:0");
        UserSession failed = await _store.GetAsync(UserId);
        Assert.Equal(("Open " + _url, true), (failed.LastRetryablePrompt, failed.LastRetryableFromCard));
        _llm.Throw = null;
        reply(_opens);

        await Tap("retry:prompt");

        Assert.Contains("Nothing was changed", Messages.Last().Text);
        Assert.False(fetched());
        Assert.False((await _store.GetAsync(UserId)).LastRetryableFromCard);
    }

    [Fact]
    public async Task Should_Open_The_Same_Link_Once_The_User_Types_It()
    {
        await showCardAsync();
        reply(_opens);

        await Send($"/prompt open {_url}");

        Assert.True(fetched());
        Assert.Equal(_url, (await _store.GetAsync(UserId)).SourceUrl);
        // A typed prompt that fails is retried as the user's own words.
        _llm.Throw = new LlmException("the model is away");
        await Send($"/prompt again, open {_url}");
        Assert.False((await _store.GetAsync(UserId)).LastRetryableFromCard);
    }
}
