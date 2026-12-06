using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Domain.Sessions;

namespace Stencil.TelegramBot.Tests.Doubles;

/// <summary>Throws on every call, for handler tests whose command never touches the collaboration server: reaching the server surface fails the test loudly instead of silently no-op'ing.</summary>
public sealed class ThrowingServerService : IServerService
{
    private static T fail<T>() => throw new NotSupportedException("the server service must not be called in this test");

    public Task<ServerConnectionInfo> ConnectAsync(long userId, string url, string? token, bool verifyTls, CancellationToken ct = default) => fail<Task<ServerConnectionInfo>>();
    public Task<bool> DisconnectAsync(long userId, string? url, CancellationToken ct = default) => fail<Task<bool>>();
    public Task<IReadOnlyList<ServerConnectionInfo>> ConnectionsAsync(long userId, CancellationToken ct = default) => fail<Task<IReadOnlyList<ServerConnectionInfo>>>();
    public Task<IReadOnlyList<ServerProjectInfo>> ListProjectsAsync(long userId, string? url, CancellationToken ct = default) => fail<Task<IReadOnlyList<ServerProjectInfo>>>();
    public Task<IReadOnlyList<ServerProjectInfo>> ListRecentProjectsAsync(long userId, int perServer, CancellationToken ct = default) => fail<Task<IReadOnlyList<ServerProjectInfo>>>();
    public Task<UserSession> FetchAsync(long userId, string nameOrId, string? url, CancellationToken ct = default) => fail<Task<UserSession>>();
    public Task<ProjectRecord> CreateProjectAsync(long userId, string? name, string? url, CancellationToken ct = default) => fail<Task<ProjectRecord>>();
    public Task<ProjectRecord> CreatePictureProjectAsync(long userId, string url, PictureProject picture, CancellationToken ct = default) => fail<Task<ProjectRecord>>();
    public Task<ProjectRecord> SaveActiveProjectAsync(long userId, RenderResult? rendered = null, CancellationToken ct = default) => fail<Task<ProjectRecord>>();
    public Task<string> SetProjectColorAsync(long userId, string color, CancellationToken ct = default) => fail<Task<string>>();
    public Task<string> SetProjectNameAsync(long userId, string name, CancellationToken ct = default) => fail<Task<string>>();
    public Task<string> SetProjectDescriptionAsync(long userId, string description, CancellationToken ct = default) => fail<Task<string>>();
    public Task<string> GetProjectBlankColorAsync(long userId, CancellationToken ct = default) => fail<Task<string>>();
    public Task<string> SetProjectBlankColorAsync(long userId, string color, CancellationToken ct = default) => fail<Task<string>>();
    public Task<long> SetProjectExpiryAsync(long userId, long expiresAtMs, CancellationToken ct = default) => fail<Task<long>>();
    public Task<string> DeleteActiveProjectAsync(long userId, CancellationToken ct = default) => fail<Task<string>>();
    public Task<long?> ActiveServerVersionAsync(long userId, CancellationToken ct = default) => fail<Task<long?>>();
    public Task<UserSession?> PullActiveAsync(long userId, CancellationToken ct = default) => fail<Task<UserSession?>>();
    public Task SaveChatAsync(long userId, string chatJson, CancellationToken ct = default) => fail<Task>();
    public Task<string?> LoadChatAsync(long userId, CancellationToken ct = default) => fail<Task<string?>>();
    public Task DeleteChatAsync(long userId, CancellationToken ct = default) => fail<Task>();
}
