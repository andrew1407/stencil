using System.Text;
using Stencil.TelegramBot.Bot.Telegram.Api;

namespace Stencil.TelegramBot.Tests.Telegram.Api;

/// <summary>The Bot API's reply envelope read on its own: a refusal carries Telegram's description, code and flood wait or falls back to the HTTP status, and a body that is no envelope — or an ok one with no result — is an <see cref="ApiRequestException"/>, never a null handed to the caller.</summary>
public sealed class ApiJsonTests
{
    private static T read<T>(string body, int status = 200) => ApiJson.ReadReply<T>(Encoding.UTF8.GetBytes(body), status);

    [Fact]
    public void Should_Read_The_Result_Of_An_Ok_Reply()
    {
        Assert.Equal(7, read<Message>("""{"ok":true,"result":{"message_id":7,"chat":{"id":1},"unknown_field":[1,2]}}""").MessageId);
        Assert.True(read<bool>("""{"ok":true,"result":true}"""));
        Assert.Empty(read<Update[]>("""{"ok":true,"result":[]}"""));
    }

    [Theory]
    [InlineData("""{"ok":false,"error_code":403,"description":"Forbidden: bot was blocked by the user"}""", 403, 403, "Forbidden: bot was blocked by the user", null)]
    [InlineData("""{"ok":false,"error_code":429,"description":"Too Many Requests","parameters":{"retry_after":7}}""", 429, 429, "Too Many Requests", 7)]
    [InlineData("""{"ok":false}""", 500, 500, "Telegram refused the request (HTTP 500)", null)]
    [InlineData("""{"ok":false,"error_code":400}""", 200, 400, "Telegram refused the request (HTTP 200)", null)]
    [InlineData("""{"result":{"message_id":7,"chat":{"id":1}}}""", 200, 200, "Telegram refused the request (HTTP 200)", null)]
    public void Should_Carry_A_Refusals_Description_Code_And_Flood_Wait(string body, int status, int code, string message, int? wait)
    {
        ApiRequestException ex = Assert.Throws<ApiRequestException>(() => read<Message>(body, status));

        Assert.Equal((code, message, wait), (ex.ErrorCode, ex.Message, ex.RetryAfter));
    }

    [Theory]
    [InlineData("")]
    [InlineData("null")]
    [InlineData("[]")]
    [InlineData("<html>502 Bad Gateway</html>")]
    [InlineData("""{"ok":"yes"}""")]
    [InlineData("""{"ok":true,"result":"not a message"}""")]
    [InlineData("""{"ok":true}""")]
    [InlineData("""{"ok":true,"result":null}""")]
    public void Should_Refuse_A_Body_That_Is_No_Envelope_Or_Holds_No_Result(string body)
    {
        ApiRequestException ex = Assert.Throws<ApiRequestException>(() => read<Message>(body, 502));

        Assert.Equal(502, ex.ErrorCode);
        Assert.DoesNotContain("Bad Gateway", ex.Message);
    }
}
