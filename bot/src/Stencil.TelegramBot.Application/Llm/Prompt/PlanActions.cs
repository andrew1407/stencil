using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Abstractions;

namespace Stencil.TelegramBot.Application.Llm.Prompt;

// The receiver every OpRegistry handler executes on: one owned group per kind of op, each folding
// onto the EditingService and IServerService methods the slash commands use.
public sealed class PlanActions
{
    internal EditActions Edits { get; }
    internal SessionActions Session { get; }
    internal ProfileActions Profile { get; }
    internal MetadataActions Metadata { get; }
    internal ConnectionActions Connections { get; }

    internal PlanActions(EditingService editing, ISessionStore store, IServerService? projects)
    {
        FrameSeeder frames = new(store);
        Edits = new EditActions(editing, store, frames);
        Session = new SessionActions(store, editing, projects, frames);
        Profile = new ProfileActions(store, editing, frames);
        Metadata = new MetadataActions(store, projects);
        Connections = new ConnectionActions(store, projects);
    }
}
