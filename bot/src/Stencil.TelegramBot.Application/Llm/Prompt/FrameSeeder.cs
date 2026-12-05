using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Application.Llm.Plan;

namespace Stencil.TelegramBot.Application.Llm.Prompt;

// Re-seeds a plan's frame mapper after an action changed the frame its later coordinates live in.
internal sealed class FrameSeeder
{
    private readonly ISessionStore _store;

    public FrameSeeder(ISessionStore store)
    {
        _store = store;
    }

    public async Task ResetMapperAsync(long userId, PlanFrameMapper mapper, CancellationToken ct)
    {
        UserSession fresh = await _store.GetAsync(userId, ct);
        mapper.Reset(fresh.OriginalWidth, fresh.OriginalHeight);
    }

    // Undo/redo/reset stepped the SESSION's crop/rotate — reseed at the frame it now resolves to.
    public async Task ReseedMapperAsync(long userId, PlanFrameMapper mapper, CancellationToken ct)
    {
        UserSession fresh = await _store.GetAsync(userId, ct);
        PlanFrameMapper seeded = PlanFrameMapper.ForSession(fresh);
        mapper.Reset(seeded.Width, seeded.Height);
    }
}
