using System.Text;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Domain.Project;
using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Domain.Sessions;

namespace Stencil.TelegramBot.Application.Llm.Pictures;

// A local save is the .stencil bundle sent into the chat, ready to open on any surface.
public sealed record PictureFile(string Name, string FileName, byte[] Bytes, string Description);

// What the bot does with a reply picture (llm-chat.md §14.5): Open & replace makes it the working
// image; Save a copy and Save as project make a new project at a live destination — the bot's local
// store (a .stencil bundle into the chat) or a connected server — leaving the session untouched. Each acts
// on a still: the picture itself, or a clip's first frame (§14.6).
public sealed class PictureService
{
    private readonly EditingService _editing;
    private readonly IServerService _servers;
    private readonly ISessionStore _store;

    public PictureService(EditingService editing, IServerService servers, ISessionStore store, ReplyPictureStore? pictures = null)
    {
        _editing = editing;
        _servers = servers;
        _store = store;
        Pictures = pictures ?? new ReplyPictureStore();
    }

    public ReplyPictureStore Pictures { get; }

    // §14.3's source and the copy's home are what was open when the reply came.
    public async Task<ReplyPictureStore.Entry> RememberAsync(long userId, IReadOnlyList<ReplyPicture> pictures, CancellationToken ct)
    {
        UserSession session = await _store.GetAsync(userId, ct);
        string? source = session.ActiveProjectId is not null ? session.ActiveProjectName
            : session.HasImage ? session.ImageLabel : null;
        return Pictures.Add(userId, pictures, source, session.ActiveProjectId is not null ? session.ActiveServerUrl : null);
    }

    // The picture itself, or a clip's first frame as PNG through the CLI; null when no frame can be had.
    public async Task<ReplyPicture?> StillAsync(long userId, ReplyPictureStore.Entry entry, int index, CancellationToken ct)
    {
        ReplyPicture picture = entry.Pictures[index];
        if (!picture.IsClip)
        {
            return picture;
        }
        try
        {
            (byte[] png, ImageSize size) = await _editing.ClipFrameAsync(userId, picture.Bytes, "." + picture.Extension, ct);
            return new ReplyPicture("image/png", png, size.Width, size.Height);
        }
        catch (StencilCliException)
        {
            return null;
        }
    }

    // Returns the working image's new label.
    public async Task<string> OpenAsync(long userId, ReplyPictureStore.Entry entry, ReplyPicture picture, CancellationToken ct)
    {
        string name = PictureNames.Generated(entry.Source);
        await _editing.SetImageFromBytesAsync(userId, picture.Bytes, "." + picture.Extension, name, ct);
        return name;
    }

    // The live server destinations, in connection order.
    public async Task<IReadOnlyList<string>> ServersAsync(long userId, CancellationToken ct) =>
        [.. (await _store.GetAsync(userId, ct)).Connections.Select(static c => c.Url)];

    // Save a copy's destination: the open project's server while it is still connected, else null (local).
    public async Task<string?> CopyHomeAsync(long userId, ReplyPictureStore.Entry entry, CancellationToken ct) =>
        entry.Home is string home && (await ServersAsync(userId, ct)).Contains(home, StringComparer.Ordinal) ? home : null;

    public PictureFile SaveLocal(ReplyPictureStore.Entry entry, ReplyPicture picture)
    {
        string name = PictureNames.Generated(entry.Source);
        byte[] bytes = StencilProjectFile.BuildUtf8(new StencilProject
        {
            Name = name,
            ImageBytes = picture.Bytes,
            ImageExt = picture.Extension,
            ImageWidth = picture.Width,
            ImageHeight = picture.Height,
        });
        return new PictureFile(name, fileNameOf(name) + ".stencil", bytes, PictureNames.Description(entry.Source));
    }

    public Task<ProjectRecord> SaveToServerAsync(long userId, ReplyPictureStore.Entry entry, ReplyPicture picture, string url,
        CancellationToken ct) =>
        _servers.CreatePictureProjectAsync(userId, url, new PictureProject(
            PictureNames.Generated(entry.Source), PictureNames.Description(entry.Source),
            picture.Bytes, picture.Extension, picture.Width, picture.Height), ct);

    private static string fileNameOf(string name)
    {
        StringBuilder sb = new();
        foreach (char c in name)
        {
            sb.Append(char.IsLetterOrDigit(c) || c is '-' or '_' ? c : '_');
        }
        string cleaned = sb.ToString().Trim('_');
        return cleaned.Length == 0 ? "picture" : cleaned;
    }
}
