using Stencil.TelegramBot.Bot.Telegram.Api;

namespace Stencil.TelegramBot.Tests.Doubles;

/// <summary>Records every outbound request object — the <see cref="BotApi"/> helpers all build an <see cref="RequestBase{TResponse}"/> and call <see cref="SendRequest{TResponse}"/> — so tests inspect <see cref="Requests"/> and no Telegram network is touched.</summary>
public class MockBotClient : ITelegramBotClient
{
    // Background services (the sync watcher) send while a test polls, so the log is guarded.
    private readonly List<object> _requests = [];

    /// <summary>Every request the bot handed to <see cref="SendRequest{TResponse}"/>, in order.</summary>
    public IReadOnlyList<object> Requests { get { lock (_requests) { return [.. _requests]; } } }

    /// <summary>Forget every recorded request.</summary>
    public void ClearRequests()
    {
        lock (_requests)
        {
            _requests.Clear();
        }
    }

    private int _nextMessageId;

    /// <summary>When it returns an exception for a request, the request is recorded and then fails with it, as when Telegram refuses the call.</summary>
    public Func<object, Exception?>? Refuse { get; set; }

    public virtual Task<TResponse> SendRequest<TResponse>(RequestBase<TResponse> request, CancellationToken cancellationToken = default)
    {
        lock (_requests)
        {
            _requests.Add(request);
        }
        if (Refuse?.Invoke(request) is Exception refusal)
        {
            return Task.FromException<TResponse>(refusal);
        }
        // File-info lookups need a real TGFile back (GetInfoAndDownloadFile reads its FilePath).
        if (request is GetFileRequest getFile)
        {
            TGFile file = new() { FilePath = "files/" + getFile.FileId };
            return Task.FromResult((TResponse)(object)file);
        }
        // A sent message gets a real id back, so a caller that edits or deletes its own notice
        // (ProgressNotice) exercises that path here instead of null-guarding out of it.
        if (request is SendMessageRequest)
        {
            Message sent = new() { MessageId = Interlocked.Increment(ref _nextMessageId) };
            return Task.FromResult((TResponse)(object)sent);
        }
        return Task.FromResult<TResponse>(default!);
    }

    public virtual Task DownloadFile(string filePath, Stream destination, CancellationToken cancellationToken = default) =>
        Task.CompletedTask;
}
