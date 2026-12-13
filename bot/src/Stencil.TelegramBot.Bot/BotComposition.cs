using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Stencil.TelegramBot.Application.DependencyInjection;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Bot.Telegram;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Infrastructure.DependencyInjection;
using Stencil.TelegramBot.Infrastructure.Links;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Access;
using Stencil.TelegramBot.Bot.Telegram.Commands;
using Stencil.TelegramBot.Bot.Telegram.Messaging;
using Stencil.TelegramBot.Bot.Telegram.Sync;

namespace Stencil.TelegramBot.Bot;

// Program.cs registers nothing else, so resolving this graph in a test is what proves the wiring.
public static class BotComposition
{
    public static IServiceCollection AddStencilBot(
        this IServiceCollection services, BotOptions options, TelegramBotClient client)
    {
        services.AddStencilInfrastructure(options, RemoteImageUrl.ServerAddressGuard(options.AllowPrivateServers));
        services.AddStencilApplication();
        services.AddSingleton(client);
        services.AddSingleton<ITelegramBotClient>(client);
        services.AddSingleton<SyncRegistry>();
        // Re-check the dialed address with /layout's predicate, closing the DNS-rebinding gap.
        services.AddSingleton(_ => new LayoutFetcher(options, isBlockedAddress: RemoteImageUrl.IsBlockedAddress));
        services.AddSingleton<UserGate>();
        services.AddSingleton<PromptCancellations>();
        services.AddSingleton<CommandHandlers>();
        services.AddSingleton<CallbackAction>();
        services.AddSingleton<UpdateRouter>();
        // Hosted, so Ctrl+C/SIGTERM cancels and AWAITS both loops, never tearing one down
        // mid-sweep.
        services.AddHostedService<SyncWatcher>();
        services.AddHostedService<WorkspaceJanitor>();
        return services;
    }

    // False when `run` failed, which is logged here: an exception out of Program would be a runtime
    // abort. A stop asked while it ran is a plain shutdown.
    public static async Task<bool> RanAsync(Func<Task> run, Func<Task> stop, ILogger logger, CancellationToken shutdown)
    {
        try
        {
            await run().ConfigureAwait(false);
            return true;
        }
        catch (OperationCanceledException) when (shutdown.IsCancellationRequested)
        {
            await stop().ConfigureAwait(false);
            return true;
        }
        catch (Exception ex)
        {
            logger.LogCritical(ex, "The bot could not start");
            await stop().ConfigureAwait(false);
            return false;
        }
    }

    // True once a hosted loop has ended in an unhandled exception, which is what stopped the host.
    public static bool AnyLoopFaulted(IServiceProvider services) =>
        services.GetServices<IHostedService>().OfType<BackgroundService>().Any(loop => loop.ExecuteTask is { IsFaulted: true });
}
