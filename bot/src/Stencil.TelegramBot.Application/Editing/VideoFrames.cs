using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Editing;

namespace Stencil.TelegramBot.Application.Editing;

// The only pixel path that is not a replay of the working image (CLI -i video -f n).
internal sealed class VideoFrames
{
    private readonly IStencilCli _cli;
    private readonly IUserWorkspace _workspace;

    public VideoFrames(IStencilCli cli, IUserWorkspace workspace)
    {
        _cli = cli;
        _workspace = workspace;
    }

    public string Store(long userId, string videoSourcePath)
    {
        string ext = Path.GetExtension(videoSourcePath);
        string stored = _workspace.NewFilePath(userId, ext.Length == 0 ? ".mp4" : ext);
        File.Copy(videoSourcePath, stored, overwrite: true);
        return stored;
    }

    public Task<RenderResult> GrabAsync(long userId, string videoPath, int frame, CancellationToken ct) =>
        _cli.EditAsync(new EditRequest
        {
            Input = videoPath,
            Frame = frame,
            Output = _workspace.NewFilePath(userId, ".png"),
            Overwrite = true,
        }, ct);

    // A clip's frame 0 as PNG bytes and its size; the clip and the frame are scratch, discarded on every path.
    public async Task<(byte[] Png, ImageSize Size)> FirstFrameAsync(long userId, byte[] clip, string extension, CancellationToken ct)
    {
        string source = await _workspace.WriteAsync(userId, clip, extension, ct);
        string? frame = null;
        try
        {
            RenderResult result = await GrabAsync(userId, source, 0, ct);
            frame = result.Path;
            return (await File.ReadAllBytesAsync(frame, ct), result.Size);
        }
        finally
        {
            _workspace.Discard(source);
            if (frame is not null)
            {
                _workspace.Discard(frame);
            }
        }
    }
}
