using System.Text.Json;
using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Domain.Sessions;
using Stencil.TelegramBot.Infrastructure.Server;
using static Stencil.TelegramBot.Tests.Server.ServerCorpus;

namespace Stencil.TelegramBot.Tests.Server;

/// <summary><see cref="HttpStencilServerClient"/> walked over <c>common/fixtures/server/exchanges.json</c>: each call builds the corpus request exactly and decodes the corpus answer into the bot's own types without loss.</summary>
public sealed class ServerCorpusTests
{
    private const string LLM = "the /llm client is common/fixtures/llm/providerWire/server.json";

    private static readonly Dictionary<string, string> _notMade = new()
    {
        ["token-mint"] = "a supplied token mints only after its probe is refused (session-refused)",
        ["token-mint-invite"] = "the bot mints no invites",
        ["list"] = "every list asks pages of ProjectListLimit (list-limit)",
        ["list-paged"] = "every list asks pages of ProjectListLimit (list-limit)",
        ["get-not-modified"] = "a project read never revalidates",
        ["create-from-page"] = "a project is created with its size",
        ["create-from-file"] = "a project is created with its size",
        ["update-keywords"] = "UpdateProjectRequest carries no keywords",
        ["llm-info"] = LLM, ["llm-chat"] = LLM, ["llm-chat-foreign-prompt"] = LLM, ["llm-off"] = LLM,
    };

    private static readonly string[] _walked =
    [
        "session", "session-refused", "token-refused", "list-limit", "get", "get-blank", "get-missing", "create",
        "update", "update-layout", "update-name", "update-color", "update-color-clear", "update-description", "update-expiry",
        "update-blank-color", "update-conflict", "update-missing", "delete", "delete-missing", "file-get",
        "file-get-result", "file-get-chat", "file-get-missing", "file-put-original", "file-put-result",
        "file-put-chat", "file-delete", "file-delete-refused",
    ];

    private static readonly string _p1 = SeedId(0);
    private static readonly string _p2 = SeedId(1);

    private static async Task<T> walk<T>(Func<HttpStencilServerClient, Task<T>> run, string[] names, string? token = null, int listLimit = 200)
    {
        HttpStencilServerClient client = Client(Steps(names), out Queue<JsonElement> queue, token, listLimit);
        T result = await run(client);
        Assert.Empty(queue);
        return result;
    }

    private static Task walk(Func<HttpStencilServerClient, Task> run, string name) =>
        walk(async c => { await run(c); return 0; }, [name]);

    private static async Task refused(Func<HttpStencilServerClient, Task> run, string name)
    {
        ServerException ex = await Assert.ThrowsAsync<ServerException>(() => walk(run, name));
        JsonElement a = Answer(name);
        Assert.Equal(a.GetProperty("status").GetInt32(), ex.Status);
        JsonElement e = a.GetProperty("json");
        Assert.Equal(e.GetProperty("code").GetString(), ex.Code);
        Assert.Equal($"{e.GetProperty("code").GetString()}: {e.GetProperty("message").GetString()}", ex.Message);
    }

    private static (string Id, string Kind) fileOf(string name)
    {
        string[] seg = Request(name).GetProperty("path").GetString()!.Split('/');
        return (seg[2], seg[4]);
    }

    [Fact]
    public void Should_Walk_Or_Name_Every_Exchange_Case() =>
        Assert.Equal(CaseNames.Order(), _walked.Concat(_notMade.Keys).Distinct().Order());

    [Fact]
    public async Task Should_Probe_A_Session_And_Refuse_A_Dead_Token_After_One_Mint()
    {
        ServerHandshake ok = await walk(c => c.ConnectAsync(null), ["session"]);
        Assert.Equal(CredentialKind.SESSION, ok.CredentialKind);
        ServerException ex = await Assert.ThrowsAsync<ServerException>(
            () => walk(c => c.ConnectAsync(null), ["session-refused", "token-refused"], token: "tok-wrong"));
        Assert.Equal(401, ex.Status);
    }

    [Fact]
    public async Task Should_Walk_Every_Page_Of_A_Limited_List()
    {
        IReadOnlyList<ProjectRecord> got = await walk(c => c.ListProjectsAsync(), ["list-limit"], listLimit: 1);
        List<JsonElement> want = [.. Steps("list-limit").SelectMany(s =>
            s.GetProperty("response").GetProperty("json").GetProperty("projects").EnumerateArray())];
        Assert.Equal(want.Count, got.Count);
        for (int i = 0; i < want.Count; i++)
        {
            AssertRecord(want[i], got[i]);
        }
    }

    [Theory]
    [InlineData("get", 0)]
    [InlineData("get-blank", 1)]
    public async Task Should_Decode_A_Project_And_Its_Layout(string name, int seed)
    {
        ProjectFull full = await walk(c => c.GetProjectAsync(SeedId(seed)), [name]);
        JsonElement json = Answer(name).GetProperty("json");
        AssertRecord(json.GetProperty("project"), full.Project);
        Assert.Equal(json.TryGetProperty("layout", out JsonElement layout), full.Layout is not null);
        Assert.True(full.Layout is null || JsonElement.DeepEquals(layout, full.Layout.Value));
    }

    [Fact]
    public async Task Should_Build_A_Create_And_Decode_The_Record()
    {
        JsonElement r = Request("create").GetProperty("json");
        CreateProjectRequest body = new()
        {
            Name = r.GetProperty("name").GetString(), Source = r.GetProperty("source").GetString(),
            Resource = r.GetProperty("resource").GetString(), HasImage = true,
            ImageW = r.GetProperty("imageW").GetInt32(), ImageH = r.GetProperty("imageH").GetInt32(),
        };
        AssertRecord(Answer("create").GetProperty("json"), await walk(c => c.CreateProjectAsync(body), ["create"]));
    }

    [Theory]
    [InlineData("update")]
    [InlineData("update-layout")]
    [InlineData("update-name")]
    [InlineData("update-color")]
    [InlineData("update-color-clear")]
    [InlineData("update-description")]
    [InlineData("update-expiry")]
    [InlineData("update-blank-color")]
    public async Task Should_Build_A_Guarded_Update_And_Decode_The_Record(string name)
    {
        JsonElement r = Request(name);
        UpdateProjectRequest body = JsonSerializer.Deserialize<UpdateProjectRequest>(
            r.GetProperty("json").GetRawText(), Domain.Serialization.StencilJson.Options)!;
        string id = r.GetProperty("path").GetString()!.Split('/')[2];
        AssertRecord(Answer(name).GetProperty("json"), await walk(c => c.UpdateProjectAsync(id, body), [name]));
    }

    [Fact]
    public async Task Should_Carry_The_Servers_Refusals()
    {
        await refused(c => c.GetProjectAsync("p_gone9_z"), "get-missing");
        await refused(c => c.UpdateProjectAsync(_p1, new UpdateProjectRequest { Name = "Late", Version = 2 }), "update-conflict");
        await refused(c => c.UpdateProjectAsync("p_gone9_z", new UpdateProjectRequest { Name = "Late" }), "update-missing");
        await refused(c => c.GetFileAsync(_p2, ProjectFileKind.ORIGINAL), "file-get-missing");
        await refused(c => c.DeleteFileAsync(_p1, ProjectFileKind.ORIGINAL), "file-delete-refused");
    }

    [Fact]
    public async Task Should_Delete_Projects_And_Files()
    {
        await walk(c => c.DeleteProjectAsync(_p1), "delete");
        await walk(c => c.DeleteProjectAsync("p_gone9_z"), "delete-missing");
        await walk(c => c.DeleteFileAsync(_p1, ProjectFileKind.CHAT), "file-delete");
    }

    [Theory]
    [InlineData("file-get")]
    [InlineData("file-get-result")]
    [InlineData("file-get-chat")]
    public async Task Should_Read_A_File_Whole(string name)
    {
        (string id, string kind) = fileOf(name);
        byte[] got = await walk(c => c.GetFileAsync(id, kind), [name]);
        Assert.Equal(Answer(name).GetProperty("bodyHex").GetString(), Convert.ToHexStringLower(got));
    }

    [Theory]
    [InlineData("file-put-original")]
    [InlineData("file-put-result")]
    [InlineData("file-put-chat")]
    public async Task Should_Upload_A_File_And_Decode_The_Write(string name)
    {
        (string id, string kind) = fileOf(name);
        JsonElement r = Request(name);
        JsonElement q = r.GetProperty("query");
        FileWriteResult got = await walk(c => c.PutFileAsync(id, kind, Convert.FromHexString(r.GetProperty("bodyHex").GetString()!),
            q.GetProperty("ext").GetString()!, int.Parse(q.GetProperty("w").GetString()!), int.Parse(q.GetProperty("h").GetString()!)), [name]);
        JsonElement a = Answer(name).GetProperty("json");
        Assert.Equal((a.GetProperty("path").GetString(), a.GetProperty("w").GetInt32(), a.GetProperty("h").GetInt32()),
            (got.Path, got.W, got.H));
    }
}
