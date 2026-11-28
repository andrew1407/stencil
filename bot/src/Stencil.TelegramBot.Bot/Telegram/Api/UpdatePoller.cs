namespace Stencil.TelegramBot.Bot.Telegram.Api;

public enum PollErrorSource
{
    POLLING_ERROR,
    HANDLE_UPDATE_ERROR,
}

// The getUpdates long poll: each update is awaited through the handler in order, so a full pump
// holds the poll back; a failed poll backs off, and shutdown confirms what was handed over.
public sealed class UpdatePoller
{
    // An edited message is never asked for: it is no new request, and re-running an old /delete would delete again.
    public static readonly IReadOnlyList<string> AllowedUpdates = ["message", "callback_query"];

    // Seconds Telegram holds an empty poll open; under the client's 100 s timeout.
    public const int POLL_SECONDS = 30;

    public static readonly TimeSpan MinBackoff = TimeSpan.FromSeconds(1);

    public static readonly TimeSpan MaxBackoff = TimeSpan.FromSeconds(30);

    // A poll still open this long after Telegram's own window is a dead connection, abandoned.
    public static readonly TimeSpan PollDeadline = TimeSpan.FromSeconds(POLL_SECONDS + 15);

    private static readonly TimeSpan _confirmTimeout = TimeSpan.FromSeconds(5);

    private readonly ITelegramBotClient _bot;
    private readonly Func<TimeSpan, CancellationToken, Task> _delay;
    private readonly TimeSpan _pollDeadline;

    public UpdatePoller(
        ITelegramBotClient bot, Func<TimeSpan, CancellationToken, Task>? delay = null, TimeSpan? pollDeadline = null)
    {
        _bot = bot;
        _delay = delay ?? Task.Delay;
        _pollDeadline = pollDeadline ?? PollDeadline;
    }

    public async Task RunAsync(Func<Update, Task> handle, Action<Exception, PollErrorSource> onError, CancellationToken ct)
    {
        int? offset = null;
        TimeSpan backoff = MinBackoff;
        while (!ct.IsCancellationRequested)
        {
            Update[] updates;
            using CancellationTokenSource poll = CancellationTokenSource.CreateLinkedTokenSource(ct);
            poll.CancelAfter(_pollDeadline);
            try
            {
                updates = await _bot.SendRequest(
                    new GetUpdatesRequest { Offset = offset, Timeout = POLL_SECONDS, AllowedUpdates = AllowedUpdates }, poll.Token)
                    .ConfigureAwait(false) ?? [];
                backoff = MinBackoff;
            }
            catch (OperationCanceledException) when (ct.IsCancellationRequested)
            {
                break;
            }
            catch (OperationCanceledException ex) when (poll.IsCancellationRequested)
            {
                onError(
                    new TimeoutException(FormattableString.Invariant($"getUpdates gave no reply within {_pollDeadline.TotalSeconds:0.#} s"), ex),
                    PollErrorSource.POLLING_ERROR);
                continue;
            }
            catch (Exception ex)
            {
                onError(ex, PollErrorSource.POLLING_ERROR);
                TimeSpan wait = ex is ApiRequestException { RetryAfter: int after } ? TimeSpan.FromSeconds(after) : backoff;
                backoff = TimeSpan.FromTicks(Math.Min(backoff.Ticks * 2, MaxBackoff.Ticks));
                try
                {
                    await _delay(wait, ct).ConfigureAwait(false);
                }
                catch (OperationCanceledException)
                {
                    break;
                }
                continue;
            }
            foreach (Update update in updates)
            {
                if (ct.IsCancellationRequested)
                {
                    break;
                }
                offset = update.Id + 1;
                try
                {
                    await handle(update).ConfigureAwait(false);
                }
                catch (OperationCanceledException) when (ct.IsCancellationRequested)
                {
                }
                catch (Exception ex)
                {
                    onError(ex, PollErrorSource.HANDLE_UPDATE_ERROR);
                }
            }
        }
        await confirmAsync(offset).ConfigureAwait(false);
    }

    // Without this, the updates of the last page come back on the next start and run twice.
    private async Task confirmAsync(int? offset)
    {
        if (offset is not int confirmed)
        {
            return;
        }
        using CancellationTokenSource cts = new(_confirmTimeout);
        try
        {
            await _bot.SendRequest(new GetUpdatesRequest { Offset = confirmed, Limit = 1, Timeout = 0 }, cts.Token)
                .ConfigureAwait(false);
        }
        catch (Exception)
        {
        }
    }
}
