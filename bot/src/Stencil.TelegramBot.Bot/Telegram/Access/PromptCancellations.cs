using System.Collections.Concurrent;

namespace Stencil.TelegramBot.Bot.Telegram.Access;

// The in-flight assistant turns, one per user, so ⏹ Stop can cancel its turn. A turn holds the user's
// UserGate for minutes, so UpdateRouter handles the stop token BEFORE the gate.
public sealed class PromptCancellations
{
    private readonly ConcurrentDictionary<long, Registration> _running = new();

    // The returned registration carries the token the turn must run under: the caller's ct linked
    // with the stop signal.
    public Registration Begin(long userId, CancellationToken ct)
    {
        Registration turn = new(this, userId, CancellationTokenSource.CreateLinkedTokenSource(ct));
        // An overlapping older turn is cancelled so nothing is left running invisibly behind it.
        if (_running.TryRemove(userId, out Registration? stale))
        {
            stale.Cancel();
        }
        _running[userId] = turn;
        return turn;
    }

    // Cancels at once, then runs `announce`; the turn's own last word waits for it (StopAnnounced).
    // False, with nothing announced, when nothing is running: the button outlived its turn.
    public async Task<bool> CancelAsync(long userId, Func<Task> announce)
    {
        if (!_running.TryGetValue(userId, out Registration? turn))
        {
            return false;
        }
        TaskCompletionSource announced = new(TaskCreationOptions.RunContinuationsAsynchronously);
        turn.HoldFor(announced.Task);
        try
        {
            if (!turn.Cancel())
            {
                return false;
            }
            await announce();
            return true;
        }
        finally
        {
            announced.SetResult(); // a failed announcement must not hold the turn
        }
    }

    public sealed class Registration : IDisposable
    {
        private readonly PromptCancellations _owner;
        private readonly long _userId;
        private readonly CancellationTokenSource _cts;
        private Task? _announced;

        internal Registration(PromptCancellations owner, long userId, CancellationTokenSource cts)
        {
            _owner = owner;
            _userId = userId;
            _cts = cts;
        }

        public CancellationToken Token => _cts.Token;

        // Done once the tap that stopped this turn has been answered; done already when none did.
        public Task StopAnnounced => Volatile.Read(ref _announced) ?? Task.CompletedTask;

        // The first tap's answer is the one waited for; a second tap holds nothing.
        internal void HoldFor(Task announced) => Interlocked.CompareExchange(ref _announced, announced, null);

        internal bool Cancel()
        {
            try
            {
                _cts.Cancel();
                return true;
            }
            catch (ObjectDisposedException)
            {
                return false; // the turn settled between the lookup and the cancel
            }
        }

        public void Dispose()
        {
            _owner._running.TryRemove(new KeyValuePair<long, Registration>(_userId, this));
            _cts.Dispose();
        }
    }
}
