using System.Collections.Concurrent;
using System.Net;
using System.Net.Sockets;
using System.Text;
using Stencil.TelegramBot.Infrastructure.Redis;

namespace Stencil.TelegramBot.Tests.Doubles;

/// <summary>An in-process Redis on a loopback port for <c>RedisClient</c>: AUTH, SELECT, GET, SET and DEL over
/// RESP2, every command recorded, the open connections counted, and a way to drop them all or stop answering.</summary>
public sealed class FakeRedisServer : IAsyncDisposable
{
    private readonly TcpListener _listener = new(IPAddress.Loopback, 0);
    private readonly CancellationTokenSource _stop = new();
    private readonly ConcurrentDictionary<TcpClient, bool> _open = new();
    private readonly string _password;

    public ConcurrentDictionary<string, string> Values { get; } = new();

    public ConcurrentQueue<string[]> Commands { get; } = new();

    /// <summary>When set, commands are read but never answered.</summary>
    public bool Silent { get; set; }

    public FakeRedisServer(string password = "")
    {
        _password = password;
        _listener.Start();
        _ = acceptAsync();
    }

    public int Port => ((IPEndPoint)_listener.LocalEndpoint).Port;

    public int OpenConnections => _open.Count;

    public RedisEndpoint Endpoint(string user = "", string password = "", int database = 0) =>
        new("127.0.0.1", Port, false, user, password, database);

    /// <summary>Closes every connection, as a Redis restart does.</summary>
    public void DropAll()
    {
        foreach (TcpClient client in _open.Keys)
        {
            client.Dispose();
        }
    }

    private async Task acceptAsync()
    {
        while (!_stop.IsCancellationRequested)
        {
            TcpClient client;
            try
            {
                client = await _listener.AcceptTcpClientAsync(_stop.Token);
            }
            catch (Exception)
            {
                return;
            }
            _open[client] = true;
            _ = serveAsync(client);
        }
    }

    private async Task serveAsync(TcpClient client)
    {
        try
        {
            NetworkStream stream = client.GetStream();
            RespWire wire = new(stream);
            bool authed = _password.Length == 0;
            while (!_stop.IsCancellationRequested)
            {
                RespReply command = await wire.ReadAsync(_stop.Token);
                string[] args = [.. command.Elements!.Select(e => e.Text ?? "")];
                Commands.Enqueue(args);
                if (Silent)
                {
                    continue;
                }
                string answer = this.answer(args, ref authed);
                await stream.WriteAsync(Encoding.UTF8.GetBytes(answer), _stop.Token);
            }
        }
        catch (Exception)
        {
            // A dropped or finished connection ends its loop.
        }
        finally
        {
            _open.TryRemove(client, out _);
            client.Dispose();
        }
    }

    private string answer(string[] args, ref bool authed)
    {
        switch (args[0])
        {
            case "AUTH" when args[^1] == _password:
                authed = true;
                return "+OK\r\n";
            case "AUTH":
                return "-WRONGPASS invalid username-password pair\r\n";
            case var _ when !authed:
                return "-NOAUTH Authentication required.\r\n";
            case "SELECT":
                return "+OK\r\n";
            case "GET":
                return Values.TryGetValue(args[1], out string? value)
                    ? $"${Encoding.UTF8.GetByteCount(value)}\r\n{value}\r\n"
                    : "$-1\r\n";
            case "SET":
                Values[args[1]] = args[2];
                return "+OK\r\n";
            case "DEL":
                return Values.TryRemove(args[1], out _) ? ":1\r\n" : ":0\r\n";
            default:
                return "-ERR unknown command\r\n";
        }
    }

    public ValueTask DisposeAsync()
    {
        _stop.Cancel();
        _listener.Stop();
        DropAll();
        return ValueTask.CompletedTask;
    }
}
