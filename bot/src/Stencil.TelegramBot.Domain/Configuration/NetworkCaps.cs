using System.Text.Json;

namespace Stencil.TelegramBot.Domain.Configuration;

// The network caps every surface shares: common/config/constants.json NETWORK, embedded, parsed once.
public static class NetworkCaps
{
    private const string _resourceName = "Stencil.TelegramBot.Domain.Assets.constants.json";

    private static readonly Lazy<(long FetchBodyMaxBytes, int ListPagesMax)> _parsed = new(load);

    // Bytes one fetched body or server reply may hold.
    public static long FetchBodyMaxBytes => _parsed.Value.FetchBodyMaxBytes;

    // Pages a project listing walks before a server still handing out cursors is cut off.
    public static int ListPagesMax => _parsed.Value.ListPagesMax;

    private static (long, int) load()
    {
        using Stream stream = typeof(NetworkCaps).Assembly.GetManifestResourceStream(_resourceName)
            ?? throw new InvalidOperationException($"embedded resource {_resourceName} is missing");
        using JsonDocument doc = JsonDocument.Parse(stream);
        JsonElement network = doc.RootElement.GetProperty("NETWORK");
        return (network.GetProperty("fetchBodyMaxBytes").GetInt64(), network.GetProperty("listPagesMax").GetInt32());
    }
}
