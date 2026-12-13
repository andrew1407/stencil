using Stencil.TelegramBot.Domain.Sessions;

namespace Stencil.TelegramBot.Infrastructure.Sessions;

// The sessions a store last read or wrote, so a command's many reads parse its value once and a save
// that changes nothing sends nothing. Sound only because the bot is the one writer of its keys (it is
// single-instance by design). Bounded by a count and by the stored JSON's bytes, least recently used
// first out; a session larger than the whole budget is never kept.
public sealed class SessionCache
{
    public const int MAX_SESSIONS = 1024;
    public const long MAX_BYTES = 64L * 1024 * 1024;

    private readonly int _maxSessions;
    private readonly long _maxBytes;
    private readonly Dictionary<long, LinkedListNode<Entry>> _entries = [];
    private readonly LinkedList<Entry> _recency = new();
    private long _bytes;
    private long _epoch;

    public SessionCache(int maxSessions = MAX_SESSIONS, long maxBytes = MAX_BYTES)
    {
        _maxSessions = maxSessions;
        _maxBytes = maxBytes;
    }

    public int Count
    {
        get
        {
            lock (_entries)
            {
                return _entries.Count;
            }
        }
    }

    // Moves on every write or forget: a read that began before one may not keep what it read.
    public long Epoch
    {
        get
        {
            lock (_entries)
            {
                return _epoch;
            }
        }
    }

    public UserSession? Find(long userId)
    {
        lock (_entries)
        {
            if (!_entries.TryGetValue(userId, out LinkedListNode<Entry>? node))
            {
                return null;
            }
            _recency.Remove(node);
            _recency.AddFirst(node);
            return node.Value.Session;
        }
    }

    // A session a read brought back, kept only when nothing was written or forgotten since `epoch`.
    public void KeepRead(UserSession session, long bytes, long epoch)
    {
        lock (_entries)
        {
            if (epoch == _epoch)
            {
                put(session, bytes);
            }
        }
    }

    public void KeepWritten(UserSession session, long bytes)
    {
        lock (_entries)
        {
            _epoch++;
            put(session, bytes);
        }
    }

    public void Forget(long userId)
    {
        lock (_entries)
        {
            _epoch++;
            remove(userId);
        }
    }

    private void put(UserSession session, long bytes)
    {
        remove(session.UserId);
        if (bytes > _maxBytes)
        {
            return;
        }
        _entries[session.UserId] = _recency.AddFirst(new Entry(session, bytes));
        _bytes += bytes;
        while (_entries.Count > _maxSessions || _bytes > _maxBytes)
        {
            remove(_recency.Last!.Value.Session.UserId);
        }
    }

    private void remove(long userId)
    {
        if (_entries.Remove(userId, out LinkedListNode<Entry>? node))
        {
            _recency.Remove(node);
            _bytes -= node.Value.Bytes;
        }
    }

    private sealed record Entry(UserSession Session, long Bytes);
}
