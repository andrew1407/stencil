using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Domain.Llm.Wire;
using Stencil.TelegramBot.Tests.Telegram;

namespace Stencil.TelegramBot.Tests.Llm.Conversation;

/// <summary>The <c>/chatapi</c> picker: listing the operator's configured chat APIs, selecting one per user (by command or button), and that the selection is what the next turn calls.</summary>
public sealed class ChatApiTests : IDisposable
{
    private const long _userId = 91;
    private const long _chatId = 92;

    private static readonly LlmProfile _local = new()
    {
        Name = "llama",
        Label = "Llama (local)",
        Options = new LlmOptions
        {
            Provider = LlmOptions.PROVIDER_OLLAMA,
            BaseUrl = "http://192.168.1.9:11434",
            Model = "llama3.2-vision",
        },
    };

    private static readonly LlmProfile _studio = new()
    {
        Name = "lmstudio",
        Label = "LM Studio",
        Options = new LlmOptions
        {
            Provider = LlmOptions.PROVIDER_OPEN_AI_COMPAT,
            BaseUrl = "http://localhost:1234/v1",
        },
    };

    private readonly HandlerRig _rig = new("bot-chatapi", _userId, _chatId, new BotOptions { LlmProfiles = [_local, _studio] },
        profiles: [_local, _studio]);

    public void Dispose() => _rig.Dispose();

    [Fact]
    public async Task Should_List_Every_Configured_Api_With_A_Button_Each_On_Bare_Chat_Api()
    {
        await _rig.Dispatch("/chatapi");

        SendMessageRequest list = Assert.Single(_rig.Messages);
        Assert.Contains("Llama (local)", list.Text);
        Assert.Contains("llama3.2-vision", list.Text);
        Assert.Contains("LM Studio", list.Text);
        // Nothing picked yet, so the bot's own configuration is what's in use.
        Assert.Contains("the bot's default", list.Text);
        InlineKeyboardMarkup keyboard = Assert.IsType<InlineKeyboardMarkup>(list.ReplyMarkup);
        Assert.Equal(
            new[] { "api:llama", "api:lmstudio" },
            keyboard.InlineKeyboard.Select(r => r.Single().CallbackData));
    }

    [Fact]
    public async Task Should_Store_The_Pick_Per_User_And_Call_It_On_The_Next_Turn()
    {
        await _rig.Tap("api:llama");

        Assert.Equal("llama", (await _rig.Store.GetAsync(_userId)).LlmProfile);
        Assert.Contains("Llama (local)", _rig.Messages.Last().Text);

        await _rig.Dispatch("/blank");
        await _rig.Dispatch("/prompt make it sepia");

        // The turn ran against the picked profile, not the bot's default.
        LlmOptions used = Assert.Single(_rig.Llm.Requests).Options!;
        Assert.Equal(LlmOptions.PROVIDER_OLLAMA, used.Provider);
        Assert.Equal("http://192.168.1.9:11434", used.BaseUrl);
        Assert.Equal("llama3.2-vision", used.Model);
    }

    [Fact]
    public async Task Should_Tick_The_Current_Api_And_Select_By_Name()
    {
        await _rig.Dispatch("/chatapi lmstudio");
        Assert.Equal("lmstudio", (await _rig.Store.GetAsync(_userId)).LlmProfile);

        await _rig.Dispatch("/chatapi");

        SendMessageRequest list = _rig.Messages.Last();
        Assert.Contains("Now using: LM Studio", list.Text);
        InlineKeyboardMarkup keyboard = Assert.IsType<InlineKeyboardMarkup>(list.ReplyMarkup);
        Assert.Contains("✅", keyboard.InlineKeyboard.Last().Single().Text);
    }

    [Fact]
    public async Task Should_Name_The_Existing_Apis_For_An_Unknown_Name()
    {
        await _rig.Dispatch("/chatapi gpt5");

        SendMessageRequest reply = Assert.Single(_rig.Messages);
        Assert.Contains("No chat API called", reply.Text);
        Assert.Contains("llama", reply.Text);
        Assert.Contains("lmstudio", reply.Text);
        Assert.Null((await _rig.Store.GetAsync(_userId)).LlmProfile);
    }

    [Fact]
    public async Task Should_Fall_Back_To_The_Default_Instead_Of_Failing_For_A_Profile_The_Operator_Removed()
    {
        // A session left pointing at a profile that is no longer configured (an env change
        // between restarts) must still get a working turn.
        await _rig.Store.SaveAsync((await _rig.Store.GetAsync(_userId)) with { LlmProfile = "gone" });

        await _rig.Dispatch("/blank");
        await _rig.Dispatch("/prompt make it sepia");

        LlmOptions used = Assert.Single(_rig.Llm.Requests).Options!;
        Assert.Equal(new LlmOptions().Provider, used.Provider);
    }
}
