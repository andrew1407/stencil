using System.Text.Json;
using Stencil.TelegramBot.Domain.Exceptions;
using Stencil.TelegramBot.Domain.Llm;

namespace Stencil.TelegramBot.Infrastructure.Cli;

public static partial class CliOutcomeParser
{
    private const string _notAScriptPlan = "the stencil CLI did not return a script plan";

    // cli/CONTRACT.md §4.3: `--script-plan` prints one JSON object to STDOUT, one trailing newline, nothing
    // else. The envelope's `script` label is dropped: it is this adapter's temp leaf, not a user's name.
    public static ScriptPlan ParseScriptPlan(string stdout)
    {
        using JsonDocument doc = parseEnvelope(stdout);
        JsonElement root = doc.RootElement;
        if (root.ValueKind != JsonValueKind.Object)
        {
            throw new StencilCliException(_notAScriptPlan);
        }
        (long? bytes, string? fnv) = readRegistry(root);
        return new ScriptPlan(readDiagnostics(root), readBlocks(root)) { RegistryBytes = bytes, RegistryFnv1a64 = fnv };
    }

    // `registry: {bytes, fnv1a64}`; a missing or malformed pair reads as none, which the skew check refuses.
    private static (long? Bytes, string? Fnv1a64) readRegistry(JsonElement root)
    {
        if (!root.TryGetProperty("registry", out JsonElement r) || r.ValueKind != JsonValueKind.Object
            || !r.TryGetProperty("bytes", out JsonElement b) || b.ValueKind != JsonValueKind.Number || !b.TryGetInt64(out long bytes)
            || !r.TryGetProperty("fnv1a64", out JsonElement f) || f.ValueKind != JsonValueKind.String)
        {
            return (null, null);
        }
        return (bytes, f.GetString());
    }

    private static JsonDocument parseEnvelope(string stdout)
    {
        try
        {
            return JsonDocument.Parse(stdout);
        }
        catch (JsonException)
        {
            throw new StencilCliException(_notAScriptPlan);
        }
    }

    private static IReadOnlyList<ScriptDiagnostic> readDiagnostics(JsonElement root)
    {
        List<ScriptDiagnostic> diagnostics = new();
        foreach (JsonElement d in array(root, "diagnostics"))
        {
            diagnostics.Add(new ScriptDiagnostic(
                text(d, "severity", ScriptDiagnostic.SEVERITY_ERROR),
                text(d, "code", ""),
                number(d, "line"),
                number(d, "col"),
                text(d, "message", "")));
        }
        return diagnostics;
    }

    private static IReadOnlyList<ScriptBlock> readBlocks(JsonElement root)
    {
        List<ScriptBlock> blocks = new();
        foreach (JsonElement b in array(root, "blocks"))
        {
            List<string> checks = new();
            foreach (JsonElement plan in array(b, "plans"))
            {
                // A chunk without core's verdict would run unjudged, so the whole envelope is refused.
                if (!plan.TryGetProperty("check", out JsonElement check) || check.ValueKind != JsonValueKind.Object)
                {
                    throw new StencilCliException(_notAScriptPlan);
                }
                checks.Add(check.GetRawText());
            }
            blocks.Add(new ScriptBlock(
                number(b, "index"),
                text(b, "source", ""),
                text(b, "sourceKind", ScriptBlock.KIND_PROJECT),
                checks));
        }
        return blocks;
    }

    private static IEnumerable<JsonElement> array(JsonElement parent, string name) =>
        parent.TryGetProperty(name, out JsonElement value) && value.ValueKind == JsonValueKind.Array
            ? value.EnumerateArray()
            : [];

    private static string text(JsonElement parent, string name, string fallback) =>
        parent.TryGetProperty(name, out JsonElement value) && value.ValueKind == JsonValueKind.String
            ? value.GetString()!
            : fallback;

    private static int number(JsonElement parent, string name) =>
        parent.TryGetProperty(name, out JsonElement value)
        && value.ValueKind == JsonValueKind.Number
        && value.TryGetInt32(out int parsed)
            ? parsed
            : 0;
}
