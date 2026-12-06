using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Application.Llm.Pictures;
using Stencil.TelegramBot.Domain.Llm;

namespace Stencil.TelegramBot.Application.Llm;

public sealed record PromptRender(string Label, RenderResult Result);

// The same bytes/name/caption /json and /project send; one document per action.
public sealed record PromptExport(string FileName, byte[] Bytes, string Caption);

// Applied is false on every refusal; Mutated is about pixels, so a save-only plan is applied without
// mutating. On Mutated the caller renders the result, not this record.
public sealed record PromptOutcome(
    string Reply,
    IReadOnlyList<string> Warnings,
    IReadOnlyList<PromptRender> Renders,
    AskCard? Ask = null,
    bool Mutated = false,
    IReadOnlyList<PromptExport>? Exports = null,
    bool ClearChatRequested = false,
    bool Applied = false)
{
    public IReadOnlyList<PromptExport> Exports { get; init; } = Exports ?? [];

    // The reply's pictures (llm-chat.md §14.5), sent under its text; the dropped line rides Warnings.
    public IReadOnlyList<ReplyPicture> Pictures { get; init; } = [];
}
