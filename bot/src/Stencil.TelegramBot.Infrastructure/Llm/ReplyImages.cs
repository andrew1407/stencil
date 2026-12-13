using System.Buffers.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using Stencil.TelegramBot.Domain.Llm.Wire;

namespace Stencil.TelegramBot.Infrastructure.Llm;

// A reply's pictures and clips (llm-providers.md §6.6): each wire's candidates checked against providers.json →
// replyImages into a canonical LlmImage, the rest dropped and counted. Port of browser/js/llm/replyImages.js;
// a picture is only ever inline bytes, never a fetched URL.
internal static class ReplyImages
{
    // Each type's leading bytes; -1 matches any byte (WebP is RIFF, a 4-byte size, then WEBP; MP4 is a
    // box size, then ftyp and a major brand checked against Mp4Brands).
    private static readonly IReadOnlyDictionary<string, int[]> _signatures = new Dictionary<string, int[]>(StringComparer.Ordinal)
    {
        ["image/png"] = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a],
        ["image/jpeg"] = [0xff, 0xd8, 0xff],
        ["image/webp"] = [0x52, 0x49, 0x46, 0x46, -1, -1, -1, -1, 0x57, 0x45, 0x42, 0x50],
        ["image/gif"] = [0x47, 0x49, 0x46, 0x38, -1, 0x61],
        ["video/mp4"] = [-1, -1, -1, -1, 0x66, 0x74, 0x79, 0x70],
        ["video/webm"] = [0x1a, 0x45, 0xdf, 0xa3],
    };

    private static readonly Regex _dataUrl = new(@"^data:([a-z]+/[a-z0-9.+-]+);base64,(.*)$",
        RegexOptions.Compiled | RegexOptions.IgnoreCase | RegexOptions.Singleline);

    private static readonly Regex _whitespace = new(@"\s+", RegexOptions.Compiled);

    // One candidate as the canonical picture, or null; a declared type must agree with the bytes.
    public static LlmImage? Of(string? declared, string? data, ReplyImageCaps caps)
    {
        string b64 = _whitespace.Replace(data ?? "", "");
        if (b64.Length < 16 || b64.Length % 4 != 0)
        {
            return null;
        }
        int padding = b64[^1] != '=' ? 0 : b64[^2] != '=' ? 1 : 2;
        long decoded = (long)b64.Length / 4 * 3 - padding;
        // Checked in place, and only the head decoded: a clip is megabytes, decoded once where it is kept.
        if (decoded > caps.MaxClipBytes || !Base64.IsValid(b64))
        {
            return null;
        }
        byte[] head = Convert.FromBase64String(b64[..16]);
        string? sniffed = sniff(head, caps);
        if (sniffed is null || (!string.IsNullOrEmpty(declared) && !string.Equals(declared, sniffed, StringComparison.OrdinalIgnoreCase)))
        {
            return null;
        }
        return !caps.IsClip(sniffed) && decoded > caps.MaxBytes ? null : new LlmImage(sniffed, b64);
    }

    // Only a data: URL yields a picture; any other URL is dropped, never fetched.
    public static LlmImage? OfUrl(string? url, ReplyImageCaps caps)
    {
        Match m = _dataUrl.Match((url ?? "").Trim());
        return m.Success ? Of(m.Groups[1].Value, m.Groups[2].Value, caps) : null;
    }

    // The readable candidates, at most MaxCount in reply order; every other candidate is counted.
    public static LlmReply Keep(LlmReply reply, IReadOnlyList<LlmImage?> candidates, ReplyImageCaps caps)
    {
        List<LlmImage> kept = new();
        foreach (LlmImage? candidate in candidates)
        {
            if (candidate is not null && kept.Count < caps.MaxCount)
            {
                kept.Add(candidate);
            }
        }
        return reply with { Images = kept, DroppedImages = candidates.Count - kept.Count };
    }

    // A JSON array's entries; anything else is none, as a malformed part is a dropped one.
    public static IEnumerable<JsonElement> ListOf(JsonElement parent, string name) =>
        parent.ValueKind == JsonValueKind.Object && parent.TryGetProperty(name, out JsonElement list)
            && list.ValueKind == JsonValueKind.Array
            ? list.EnumerateArray()
            : [];

    public static string? StringOf(JsonElement parent, string name) =>
        parent.ValueKind == JsonValueKind.Object && parent.TryGetProperty(name, out JsonElement value)
            && value.ValueKind == JsonValueKind.String
            ? value.GetString()
            : null;

    private static string? sniff(byte[] head, ReplyImageCaps caps)
    {
        foreach (string type in caps.MediaTypes)
        {
            if (_signatures.TryGetValue(type, out int[]? sig) && head.Length >= sig.Length
                && sig.Select((b, i) => b < 0 || head[i] == b).All(static ok => ok) && signed(type, head, caps))
            {
                return type;
            }
        }
        return null;
    }

    // An MP4 counts only with a listed major brand (an HEIC still or a QuickTime file is not one); a GIF is 87a or 89a.
    private static bool signed(string type, byte[] head, ReplyImageCaps caps) => type switch
    {
        "video/mp4" => head.Length >= 12
            && caps.Mp4Brands.Contains(System.Text.Encoding.Latin1.GetString(head, 8, 4), StringComparer.Ordinal),
        "image/gif" => head[4] is 0x37 or 0x39,
        _ => true,
    };
}
