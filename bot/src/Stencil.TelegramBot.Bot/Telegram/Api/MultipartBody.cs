using System.Net;
using System.Net.Http.Headers;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace Stencil.TelegramBot.Bot.Telegram.Api;

// A request as multipart/form-data: each JSON field a part (a string raw, anything else as JSON),
// each file a streamed part that leaves the caller's stream open for its owner to dispose.
public static class MultipartBody
{
    public static MultipartFormDataContent Build(
        object request, IReadOnlyList<(string Name, InputFile File)> files, params (string Name, string Value)[] extra)
    {
        MultipartFormDataContent form = new();
        JsonObject fields = JsonSerializer.SerializeToNode(request, request.GetType(), ApiJson.Options)!.AsObject();
        foreach ((string name, JsonNode? value) in fields)
        {
            if (value is not null)
            {
                form.Add(new StringContent(value is JsonValue v && v.TryGetValue(out string? s) ? s : value.ToJsonString()), name);
            }
        }
        foreach ((string name, string value) in extra)
        {
            form.Add(new StringContent(value), name);
        }
        foreach ((string name, InputFile file) in files)
        {
            form.Add(makeFilePart(file, name));
        }
        return form;
    }

    // The file name travels as raw UTF-8 (header bytes are Latin-1): Telegram reads neither the RFC 2047
    // word nor the filename* that .NET writes for a non-ASCII name, and would show them verbatim.
    private static InputStreamContent makeFilePart(InputFile file, string name)
    {
        string fileName = (file.FileName ?? name).Replace('"', '\'');
        InputStreamContent part = new(file);
        part.Headers.ContentType = new MediaTypeHeaderValue("application/octet-stream");
        part.Headers.Add(
            "Content-Disposition",
            $"form-data; name=\"{name}\"; filename=\"{Encoding.Latin1.GetString(Encoding.UTF8.GetBytes(fileName))}\"");
        return part;
    }

    // Seeks back to the stream's origin first, so a 429 retry sends the whole file again.
    private sealed class InputStreamContent(InputFile file) : HttpContent
    {
        protected override Task SerializeToStreamAsync(Stream stream, TransportContext? context) =>
            SerializeToStreamAsync(stream, context, CancellationToken.None);

        protected override async Task SerializeToStreamAsync(Stream stream, TransportContext? context, CancellationToken cancellationToken)
        {
            if (file.IsRewindable)
            {
                file.Content.Position = file.Origin;
            }
            await file.Content.CopyToAsync(stream, cancellationToken).ConfigureAwait(false);
        }

        protected override bool TryComputeLength(out long length)
        {
            length = file.IsRewindable ? file.Content.Length - file.Origin : 0;
            return file.IsRewindable;
        }
    }
}
