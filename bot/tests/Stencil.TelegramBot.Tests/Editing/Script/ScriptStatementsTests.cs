using Stencil.TelegramBot.Application.Llm;

namespace Stencil.TelegramBot.Tests.Editing.Script;

/// <summary>Whether a script opens its own image, split into statements as the <c>.stc</c> contract does: a <c>;</c> ends one like a newline, while a string or a comment hides what it holds.</summary>
public sealed class ScriptStatementsTests
{
    [Theory]
    [InlineData("@source https://example.com/a.png:\n  @save", true)]
    [InlineData("@use %; @source https://example.com/a.png: @filter bw", true)]
    [InlineData("  @SOURCE https://example.com/a.png:", true)]
    [InlineData("@filter #ccc; @source https://example.com/a.png:", true)]
    [InlineData("@filter bw", false)]
    [InlineData("@filter bw # ; @source https://example.com/a.png:", false)]
    [InlineData("@text \"a; @source https://example.com/a.png:\"", false)]
    [InlineData("@sources x", false)]
    public void Should_Find_A_Source_Block_At_Any_Statement_Start(string script, bool expected)
    {
        Assert.Equal(expected, ScriptStatements.BringsOwnSource(script));
    }
}
