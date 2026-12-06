using System.Security.Cryptography;

namespace Stencil.TelegramBot.Application.Llm.Pictures;

// The reply pictures a chat's buttons point at (llm-chat.md §14.5): a button carries only an entry's id,
// never bytes. In memory only (§14.4 never persisted), evicted by TTL, per user and by a process-wide
// count and byte cap, oldest first.
public sealed class ReplyPictureStore
{
    public static readonly TimeSpan TTL = TimeSpan.FromHours(1);
    public const int MAX_PER_USER = 4;
    public const int MAX_ENTRIES = 256;
    public const long MAX_BYTES = 128L * 1024 * 1024;

    // `Source` is what was open when the reply came (§14.3): the project's name, the image's label, or null.
    public sealed record Entry(string Id, long UserId, IReadOnlyList<ReplyPicture> Pictures, string? Source,
        string? Home, DateTimeOffset At)
    {
        public long Bytes => Pictures.Sum(static p => (long)p.Bytes.Length);
    }

    private readonly TimeProvider _clock;
    private readonly object _lock = new();
    private readonly LinkedList<Entry> _order = new();
    private readonly Dictionary<string, LinkedListNode<Entry>> _byId = new(StringComparer.Ordinal);
    private long _bytes;

    public ReplyPictureStore(TimeProvider? clock = null)
    {
        _clock = clock ?? TimeProvider.System;
    }

    public int Count
    {
        get
        {
            lock (_lock)
            {
                return _order.Count;
            }
        }
    }

    public long Bytes
    {
        get
        {
            lock (_lock)
            {
                return _bytes;
            }
        }
    }

    // `home` is the open project's server URL, the Save a copy destination; null = local.
    public Entry Add(long userId, IReadOnlyList<ReplyPicture> pictures, string? source, string? home)
    {
        lock (_lock)
        {
            string id;
            do
            {
                id = Convert.ToHexStringLower(RandomNumberGenerator.GetBytes(4));
            }
            while (_byId.ContainsKey(id));
            Entry entry = new(id, userId, pictures, source, home, _clock.GetUtcNow());
            _byId[id] = _order.AddLast(entry);
            _bytes += entry.Bytes;
            evict(userId);
            return entry;
        }
    }

    // Null when unknown, expired or another user's.
    public Entry? Find(long userId, string id)
    {
        lock (_lock)
        {
            evict(null);
            return _byId.TryGetValue(id, out LinkedListNode<Entry>? node) && node.Value.UserId == userId
                ? node.Value
                : null;
        }
    }

    private void evict(long? userId)
    {
        DateTimeOffset cutoff = _clock.GetUtcNow() - TTL;
        while (_order.First is { } oldest
            && (oldest.Value.At <= cutoff || _order.Count > MAX_ENTRIES || _bytes > MAX_BYTES))
        {
            remove(oldest);
        }
        if (userId is long user)
        {
            List<LinkedListNode<Entry>> mine = new();
            for (LinkedListNode<Entry>? n = _order.First; n is not null; n = n.Next)
            {
                if (n.Value.UserId == user) mine.Add(n);
            }
            mine.Take(Math.Max(0, mine.Count - MAX_PER_USER)).ToList().ForEach(remove);
        }
    }

    private void remove(LinkedListNode<Entry> node)
    {
        _order.Remove(node);
        _byId.Remove(node.Value.Id);
        _bytes -= node.Value.Bytes;
    }
}
