using Stencil.TelegramBot.Domain.Editing;
using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Infrastructure.Cli;
using Stencil.TelegramBot.Infrastructure.Configuration;

namespace Stencil.TelegramBot.Tests.Cli;

/// <summary><see cref="ProcessStencilCli"/> spawning a real child — a shell stub in the CLI's place that records how it was run: the argv, the working directory and the environment of a probe and of an edit, and what the adapter makes of the stub's exit code and of a <c>wrote</c> line naming a path outside the run's directory.</summary>
public sealed class ProcessStencilCliStubTests : IDisposable
{
    private readonly string _dir = TempDirs.New("cli-stub");

    public ProcessStencilCliStubTests() => Directory.CreateDirectory(_dir);

    public void Dispose() => TempDirs.Delete(_dir);

    // The stub records its cwd, the two environment flags and its argv, one per line, then runs `body`
    // with $last holding its final argument — the output leaf.
    private ProcessStencilCli stub(string body)
    {
        string path = Path.Combine(_dir, "stencil-stub");
        File.WriteAllText(path, "#!/bin/sh\n"
            + "printf '%s\\n' \"$PWD\" \"$NO_COLOR$STENCIL_FETCH_STRICT\" \"$@\" > \"$0.seen\"\n"
            + "for last; do :; done\n" + body + "\n");
        File.SetUnixFileMode(path, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.UserExecute);
        return new ProcessStencilCli(new BotOptions { CliPath = path, DataDir = Path.Combine(_dir, "data") });
    }

    private string[] seen() => File.ReadAllLines(Path.Combine(_dir, "stencil-stub.seen"));

    private const string _writes = ": > \"$last\"; echo \"wrote $last (640x480 px)\" >&2";

    [Fact]
    public async Task Should_Probe_With_The_Input_And_A_Confined_Leaf_Then_Delete_The_Render()
    {
        if (OperatingSystem.IsWindows())
        {
            return;
        }
        string input = Path.Combine(_dir, "in put.png");

        ImageSize size = await stub(_writes).ProbeAsync(input);

        Assert.Equal(new ImageSize(640, 480), size);
        string[] run = seen();
        Assert.EndsWith(Path.Combine(Path.GetFileName(_dir), "data"), run[0]);
        Assert.Equal("11", run[1]);
        Assert.Equal(["--no-launch-links", "-i", input, "--confine-output"], run[2..6]);
        Assert.Matches("^stencil-probe-[0-9a-f]{32}\\.png$", run[6]);
        Assert.Equal(7, run.Length);
        Assert.Empty(Directory.GetFiles(Path.Combine(_dir, "data")));
    }

    [Fact]
    public async Task Should_Surface_The_Clis_Error_Line_And_Leave_No_Probe_Behind()
    {
        if (OperatingSystem.IsWindows())
        {
            return;
        }
        ProcessStencilCli cli = stub(": > \"$last\"; echo 'note: trying' >&2; echo 'error: cannot decode the image' >&2; exit 1");

        StencilCliException ex = await Assert.ThrowsAsync<StencilCliException>(() => cli.ProbeAsync(Path.Combine(_dir, "x.png")));

        Assert.Equal("error: cannot decode the image", ex.Message);
        Assert.Empty(Directory.GetFiles(Path.Combine(_dir, "data")));
    }

    [Fact]
    public async Task Should_Run_An_Edit_In_The_Outputs_Folder_And_Return_Its_Full_Path()
    {
        if (OperatingSystem.IsWindows())
        {
            return;
        }
        string output = Path.Combine(_dir, "out", "result.png");
        Directory.CreateDirectory(Path.GetDirectoryName(output)!);

        RenderResult wrote = await stub(_writes).EditAsync(new EditRequest { Input = "https://93.184.216.34/a.png", Output = output, Overwrite = true });

        Assert.Equal((output, 640, 480), (wrote.Path, wrote.Width, wrote.Height));
        Assert.True(File.Exists(output));
        string[] run = seen();
        Assert.EndsWith(Path.Combine(Path.GetFileName(_dir), "out"), run[0]);
        Assert.Equal(["--no-launch-links", "-i", "https://93.184.216.34/a.png"], run[2..5]);
        Assert.Equal(["--confine-output", "result.png"], run[^2..]);
        Assert.DoesNotContain(output, run[2..]);
    }

    [Theory]
    [InlineData("echo 'wrote /etc/passwd (1x1 px)' >&2")]
    [InlineData("echo 'wrote ../elsewhere.png (1x1 px)' >&2")]
    [InlineData("echo 'done' >&2")]
    public async Task Should_Refuse_A_Result_Outside_The_Run_Or_None_At_All(string body)
    {
        if (OperatingSystem.IsWindows())
        {
            return;
        }
        string output = Path.Combine(_dir, "out", "result.png");
        Directory.CreateDirectory(Path.GetDirectoryName(output)!);

        StencilCliException ex = await Assert.ThrowsAsync<StencilCliException>(
            () => stub(body).EditAsync(new EditRequest { Input = "a.png", Output = output, Overwrite = true }));

        Assert.NotNull(ex.OperatorDetail);
        Assert.DoesNotContain("/etc", ex.Message);
    }

    [Fact]
    public async Task Should_Not_Spawn_Over_An_Existing_Output_Unless_Told_To()
    {
        if (OperatingSystem.IsWindows())
        {
            return;
        }
        string output = Path.Combine(_dir, "taken.png");
        File.WriteAllText(output, "kept");

        await Assert.ThrowsAsync<StencilCliException>(() => stub(_writes).EditAsync(new EditRequest { Input = "a.png", Output = output }));

        Assert.Equal("kept", File.ReadAllText(output));
        Assert.False(File.Exists(Path.Combine(_dir, "stencil-stub.seen")));
    }
}
