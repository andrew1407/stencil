using System.Globalization;
using System.Text;
using System.Text.Json;
using Stencil.TelegramBot.Infrastructure.Redis;

namespace Stencil.TelegramBot.Tests.Redis;

/// <summary>Random bytes through <c>RespWire</c>, the bot's twin of the Go bus's <c>FuzzReadReply</c>: any input is
/// refused with an <c>IOException</c> or read as a reply inside the caps that, written back canonically, reads as
/// itself — and reads the same however the stream fragments it. Seeded, so a failure repeats.</summary>
public sealed class RespRandomBytesTests
{
    private const int SEED = 0x5EED;
    private const int ROUNDS = 20_000;

    // The bytes RESP2 is written in, so a random run often gets past the type byte and its length.
    private static readonly byte[] _alphabet = Encoding.ASCII.GetBytes("+-:$*\r\n\r\n0123456789-1a");

    private static readonly byte[] _nest = Encoding.ASCII.GetBytes("*1\r\n");

    private static readonly string _replies = Path.Combine(SharedFixtures.ConfigFixtureDir("redis"), "replies.json");

    [Fact]
    public async Task Should_Refuse_Or_Read_Any_Bytes_Inside_The_Caps_However_They_Arrive()
    {
        Random rng = new(SEED);
        byte[][] seeds = corpusWires(invalid: true);
        for (int round = 0; round < ROUNDS; round++)
        {
            byte[] wire = randomWire(rng, seeds);
            RespReply? got = await readAsync(wire, new MemoryStream(wire));
            string? whole = got is null ? null : canonical(got);

            Assert.True(got is null || insideCaps(got, 0), $"round {round}: {show(wire)} read past the caps");
            if (whole is not null)
            {
                byte[] again = Encoding.UTF8.GetBytes(whole);
                RespReply? reread = await readAsync(again, new MemoryStream(again));
                Assert.True(reread is not null && canonical(reread) == whole,
                    $"round {round}: {show(wire)} read once, but its canonical form {show(again)} does not read as itself");
            }
            RespReply? fragmented = await readAsync(wire, new Dribble(wire, rng));
            Assert.True((fragmented is null ? null : canonical(fragmented)) == whole,
                $"round {round}: {show(wire)} read differently in fragments");
        }
    }

    [Fact]
    public async Task Should_Read_Replies_Back_To_Back_As_Each_Alone()
    {
        Random rng = new(SEED);
        byte[][] valid = corpusWires(invalid: false);
        for (int round = 0; round < ROUNDS / 20; round++)
        {
            byte[][] picked = [.. Enumerable.Range(0, rng.Next(2, 9)).Select(_ => valid[rng.Next(valid.Length)])];
            byte[] stream = [.. picked.SelectMany(wire => wire)];
            RespWire wire = new(new Dribble(stream, rng));
            foreach (byte[] one in picked)
            {
                RespReply alone = (await readAsync(one, new MemoryStream(one)))!;
                RespReply inLine = await wire.ReadAsync(CancellationToken.None);
                Assert.True(canonical(alone) == canonical(inLine), $"round {round}: {show(one)} read differently inside {show(stream)}");
            }
        }
    }

    // The corpus's wires: every one as a mutation seed, or only those that read.
    private static byte[][] corpusWires(bool invalid) =>
    [
        .. SharedFixtures.Cases(_replies).Select(c =>
        {
            using JsonDocument doc = c.Parse();
            bool refused = doc.RootElement.TryGetProperty("invalid", out _) || doc.RootElement.TryGetProperty("pastCap", out _);
            byte[] wire = RespCorpusTests.WireOf(doc.RootElement.GetProperty("wire"));
            return (refused && !invalid) || wire.Length > 2 * RespWire.MAX_LINE_BYTES ? null : wire;
        }).OfType<byte[]>(),
    ];

    private static byte[] randomWire(Random rng, byte[][] seeds)
    {
        switch (rng.Next(3))
        {
            case 0:
                byte[] raw = new byte[rng.Next(25)];
                rng.NextBytes(raw);
                return raw;
            case 1:
                return [.. Enumerable.Range(0, rng.Next(33)).Select(_ => _alphabet[rng.Next(_alphabet.Length)])];
            default:
                List<byte> wire = [.. seeds[rng.Next(seeds.Length)]];
                for (int edits = rng.Next(1, 4); edits > 0; edits--)
                {
                    mutate(wire, rng, seeds);
                }
                return [.. wire];
        }
    }

    // One edit a fuzzer makes: flip, insert, delete, truncate, nest in arrays, or splice another seed on.
    private static void mutate(List<byte> wire, Random rng, byte[][] seeds)
    {
        int at = rng.Next(wire.Count + 1);
        switch (rng.Next(6))
        {
            case 0 when at < wire.Count:
                wire[at] ^= (byte)(1 << rng.Next(8));
                break;
            case 1:
                wire.Insert(at, _alphabet[rng.Next(_alphabet.Length)]);
                break;
            case 2 when at < wire.Count:
                wire.RemoveAt(at);
                break;
            case 3:
                wire.RemoveRange(at, wire.Count - at);
                break;
            case 4:
                wire.InsertRange(0, Enumerable.Repeat(_nest, rng.Next(1, RespWire.MAX_DEPTH + 3)).SelectMany(nest => nest));
                break;
            default:
                wire.InsertRange(at, seeds[rng.Next(seeds.Length)]);
                break;
        }
    }

    // The reply, or null when the reader refused the bytes; any other exception fails the run.
    private static async Task<RespReply?> readAsync(byte[] wire, Stream stream)
    {
        try
        {
            return await new RespWire(stream).ReadAsync(CancellationToken.None);
        }
        catch (IOException)
        {
            return null;
        }
        catch (Exception ex)
        {
            Assert.Fail($"{show(wire)} threw {ex.GetType().Name}: {ex.Message}");
            throw;
        }
    }

    // RESP2's canonical form: no sign or leading zero a reader would drop.
    private static string canonical(RespReply reply)
    {
        string body = reply switch
        {
            { Kind: '+' or '-' } => reply.Text!,
            { Kind: ':' } => reply.Number.ToString(CultureInfo.InvariantCulture),
            { IsNull: true } => "-1",
            { Kind: '$' } => $"{Encoding.UTF8.GetByteCount(reply.Text!)}\r\n{reply.Text}",
            _ => $"{reply.Elements!.Count}\r\n{string.Concat(reply.Elements.Select(canonical))}",
        };
        return reply.Kind == '*' && !reply.IsNull ? $"*{body}" : $"{reply.Kind}{body}\r\n";
    }

    // An array header past the depth cap is outside them even when the array is null.
    private static bool insideCaps(RespReply reply, int depth) =>
        reply.Kind != '*'
        || (depth < RespWire.MAX_DEPTH && (reply.Elements is null
            || (reply.Elements.Count <= RespWire.MAX_ARRAY_LENGTH && reply.Elements.All(element => insideCaps(element, depth + 1)))));

    private static string show(byte[] wire) =>
        "\"" + string.Concat(wire.Select(b => b is >= 0x20 and < 0x7F and not (byte)'\\' ? ((char)b).ToString() : $"\\x{b:X2}")) + "\"";

    // Hands out at most three bytes a read, as a socket may.
    private sealed class Dribble(byte[] bytes, Random rng) : MemoryStream(bytes)
    {
        public override int Read(byte[] buffer, int offset, int count) =>
            base.Read(buffer, offset, Math.Min(count, rng.Next(1, 4)));
    }
}
