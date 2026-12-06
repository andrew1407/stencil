namespace Stencil.TelegramBot.Domain.Llm.Wire;

// max_tokens/refusal surface as LlmExceptions instead, so a reply that reaches the caller is parseable.
// Images are the §6.6 pictures kept, in reply order; DroppedImages counts the candidates that failed.
public sealed record LlmReply(string Text, string StopReason = "end_turn")
{
    public IReadOnlyList<LlmImage> Images { get; init; } = [];

    public int DroppedImages { get; init; }
}
