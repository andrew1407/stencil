using System.Net;
using System.Text;
using System.Text.Json;
using Stencil.TelegramBot.Domain.Projects;
using Stencil.TelegramBot.Domain.Serialization;
using Stencil.TelegramBot.Infrastructure.Server;
using Stencil.TelegramBot.Tests.Doubles;

namespace Stencil.TelegramBot.Tests.Server;

/// <summary>The shared server corpus <c>common/fixtures/server/exchanges.json</c> (its <c>_schema.md</c>) played through a <see cref="CannedHttpMessageHandler"/>: each step's request is held to what the client sent, then answered with the step's response.</summary>
internal static class ServerCorpus
{
    public const string BASE = "http://corpus.test";

    // ProjectRecord fields the bot does not model: the keyword list and the two flags the server derives.
    private static readonly HashSet<string> _unmodeled = new(StringComparer.Ordinal) { "keywords", "blank", "hasResult" };

    private static readonly Lazy<JsonDocument> _doc = new(() =>
        SharedFixtures.Load(SharedFixtures.PathOf("common", "fixtures", "server", "exchanges.json")));

    public static JsonElement Root => _doc.Value.RootElement;

    public static string Token => Root.GetProperty("token").GetString()!;

    public static IEnumerable<string> CaseNames =>
        Root.GetProperty("cases").EnumerateArray().Select(c => c.GetProperty("name").GetString()!);

    public static string SeedId(int i) =>
        Root.GetProperty("seed")[i].GetProperty("record").GetProperty("id").GetString()!;

    public static List<JsonElement> Steps(params string[] names) =>
        [.. names.SelectMany(n => Case(n).GetProperty("steps").EnumerateArray())];

    public static JsonElement Request(string name) => Steps(name)[0].GetProperty("request");

    public static JsonElement Answer(string name) => Steps(name)[0].GetProperty("response");

    private static JsonElement Case(string name) =>
        Root.GetProperty("cases").EnumerateArray().First(c => c.GetProperty("name").GetString() == name);

    /// <summary>A client over a handler that plays <paramref name="steps"/>; <c>queue</c> empties once every one was asked.</summary>
    public static HttpStencilServerClient Client(List<JsonElement> steps, out Queue<JsonElement> queue, string? token = null, int listLimit = 200)
    {
        Queue<JsonElement> pending = new(steps);
        queue = pending;
        CannedHttpMessageHandler handler = new((req, body) => answer(pending, req, body));
        return new HttpStencilServerClient(new HttpClient(handler), BASE, token ?? Token) { ProjectListLimit = listLimit };
    }

    private static HttpResponseMessage answer(Queue<JsonElement> pending, HttpRequestMessage req, byte[] body)
    {
        Assert.True(pending.Count > 0, $"unexpected {req.Method} {req.RequestUri}");
        JsonElement step = pending.Dequeue();
        JsonElement r = step.GetProperty("request");
        JsonElement a = step.GetProperty("response");
        Uri uri = req.RequestUri!;
        Assert.Equal(r.GetProperty("method").GetString(), req.Method.Method);
        Assert.Equal(BASE + r.GetProperty("path").GetString(), uri.GetLeftPart(UriPartial.Path));
        Dictionary<string, string> wantQuery = r.TryGetProperty("query", out JsonElement q)
            ? q.EnumerateObject().ToDictionary(p => p.Name, p => p.Value.GetString()!)
            : [];
        Dictionary<string, string> gotQuery = uri.Query.TrimStart('?').Split('&', StringSplitOptions.RemoveEmptyEntries)
            .Select(kv => kv.Split('=', 2))
            .ToDictionary(kv => Uri.UnescapeDataString(kv[0]), kv => Uri.UnescapeDataString(kv.ElementAtOrDefault(1) ?? ""));
        Assert.Equal(wantQuery.OrderBy(p => p.Key), gotQuery.OrderBy(p => p.Key));
        string auth = r.TryGetProperty("auth", out JsonElement au) ? au.GetString()! : "token";
        if (auth != "none")
        {
            string bearer = auth switch { "admin" => Root.GetProperty("admin").GetString()!, "wrong" => "tok-wrong", _ => Token };
            Assert.Equal("Bearer " + bearer, req.Headers.Authorization?.ToString());
        }
        if (r.TryGetProperty("json", out JsonElement json))
        {
            Assert.True(JsonElement.DeepEquals(json, JsonDocument.Parse(body).RootElement), Encoding.UTF8.GetString(body));
        }
        else
        {
            Assert.Equal(r.TryGetProperty("bodyHex", out JsonElement hex) ? hex.GetString() : "", Convert.ToHexStringLower(body));
        }
        HttpResponseMessage resp = new((HttpStatusCode)a.GetProperty("status").GetInt32());
        if (a.TryGetProperty("json", out JsonElement answerJson))
        {
            resp.Content = new StringContent(answerJson.GetRawText(), Encoding.UTF8, "application/json");
        }
        else
        {
            resp.Content = new ByteArrayContent(a.TryGetProperty("bodyHex", out JsonElement bytes)
                ? Convert.FromHexString(bytes.GetString()!) : []);
        }
        return resp;
    }

    /// <summary>The decoded record holds every modeled corpus field, and nothing the corpus does not say.</summary>
    public static void AssertRecord(JsonElement want, ProjectRecord got)
    {
        JsonElement mine = StencilJson.ToElement(got);
        foreach (JsonProperty p in want.EnumerateObject().Where(p => !_unmodeled.Contains(p.Name)))
        {
            Assert.True(mine.TryGetProperty(p.Name, out JsonElement v), $"{p.Name} was dropped");
            Assert.True(JsonElement.DeepEquals(p.Value, v), $"{p.Name}: want {p.Value}, got {v}");
        }
        foreach (JsonProperty p in mine.EnumerateObject().Where(p => !want.TryGetProperty(p.Name, out _)))
        {
            Assert.True(p.Value.ValueKind is JsonValueKind.False or JsonValueKind.Null
                || p.Value.ToString() is "0" or "", $"{p.Name} = {p.Value} is not in the answer");
        }
    }
}
