using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Stencil.TelegramBot.Application.DependencyInjection;
using Stencil.TelegramBot.Application.Editing;
using Stencil.TelegramBot.Application.Llm;
using Stencil.TelegramBot.Application.Servers;
using Stencil.TelegramBot.Bot;
using Stencil.TelegramBot.Bot.Telegram;
using Stencil.TelegramBot.Domain.Abstractions;
using Stencil.TelegramBot.Domain.Configuration;
using Stencil.TelegramBot.Domain.Llm;
using Stencil.TelegramBot.Infrastructure.Cli;
using Stencil.TelegramBot.Infrastructure.Configuration;
using Stencil.TelegramBot.Infrastructure.DependencyInjection;
using Stencil.TelegramBot.Infrastructure.Llm;
using Stencil.TelegramBot.Infrastructure.Sessions;
using Stencil.TelegramBot.Bot.Telegram.Api;
using Stencil.TelegramBot.Bot.Telegram.Sync;
using Stencil.TelegramBot.Domain.Llm.Wire;
using Stencil.TelegramBot.Tests.Doubles;

namespace Stencil.TelegramBot.Tests.Configuration;

/// <summary>The DI wiring Program.cs relies on: a missing registration otherwise surfaces only on a real start, so every registered service is resolved here — no token dialed, no Redis, no hosted loop.</summary>
public sealed class CompositionRootTests : IDisposable
{
    // Well-formed but fake: TelegramBotClient parses "<id>:<hash>" and talks to nobody until used.
    private const string _fakeToken = "123456:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA";

    private readonly string _dataDir =
        TempDirs.New("bot-di");

    public void Dispose()
    {
        TempDirs.Delete(_dataDir);
    }

    private BotOptions makeOptions(string redisUrl = "") =>
        new() { DataDir = _dataDir, BotToken = _fakeToken, RedisUrl = redisUrl };

    private ServiceCollection wired(BotOptions? options = null)
    {
        ServiceCollection services = new();
        services.AddLogging();
        services.AddStencilBot(options ?? makeOptions(), new TelegramBotClient(_fakeToken));
        return services;
    }

    [Fact]
    public void Should_Resolve_Every_Registered_Service()
    {
        ServiceCollection services = wired();
        using ServiceProvider provider = services.BuildServiceProvider(validateScopes: true);

        List<string> unresolvable = new();
        foreach (ServiceDescriptor descriptor in services)
        {
            if (descriptor.ServiceType.IsGenericTypeDefinition)
            {
                continue; // open generics (ILogger<>) are resolved through their closed uses below
            }
            try
            {
                Assert.NotNull(provider.GetRequiredService(descriptor.ServiceType));
            }
            catch (Exception ex)
            {
                unresolvable.Add($"{descriptor.ServiceType.Name}: {ex.Message}");
            }
        }
        Assert.True(unresolvable.Count == 0, "unresolvable service(s):\n  " + string.Join("\n  ", unresolvable));
    }

    [Fact]
    public void Should_Resolve_The_Graph_The_Host_Pulls_Out_By_Hand()
    {
        using ServiceProvider provider = wired().BuildServiceProvider(validateScopes: true);

        // Exactly what Program.cs asks for after Build(), plus the two hosted loops it starts.
        Assert.NotNull(provider.GetRequiredService<UpdateRouter>());
        Assert.NotNull(provider.GetRequiredService<TelegramBotClient>());
        Assert.Equal(2, provider.GetServices<IHostedService>().Count());
        Assert.Contains(provider.GetServices<IHostedService>(), s => s is SyncWatcher);
        Assert.Contains(provider.GetServices<IHostedService>(), s => s is WorkspaceJanitor);
    }

    [Fact]
    public void Should_Reach_The_Policy_Under_Both_Its_Contract_And_Its_Record()
    {
        using ServiceProvider provider = wired().BuildServiceProvider(validateScopes: true);

        // Handlers name the Domain contract; the adapters name the record. One instance, both ways.
        Assert.Same(provider.GetRequiredService<BotOptions>(), provider.GetRequiredService<IBotPolicy>());
    }

    [Fact]
    public void Should_Register_The_Shared_Services_As_Singletons()
    {
        using ServiceProvider provider = wired().BuildServiceProvider(validateScopes: true);

        // PromptService owns the per-user chat history and SyncRegistry the live-sync set:
        // a second instance would silently split that state.
        Assert.Same(provider.GetRequiredService<PromptService>(), provider.GetRequiredService<PromptService>());
        Assert.Same(provider.GetRequiredService<SyncRegistry>(), provider.GetRequiredService<SyncRegistry>());
        Assert.Same(provider.GetRequiredService<ISessionStore>(), provider.GetRequiredService<ISessionStore>());
    }

    [Fact]
    public void Should_Register_The_Real_Infrastructure_Adapters()
    {
        using ServiceProvider provider = wired().BuildServiceProvider(validateScopes: true);

        Assert.IsType<ProcessStencilCli>(provider.GetRequiredService<IStencilCli>());
        Assert.IsType<HttpLlmClient>(provider.GetRequiredService<ILlmClient>());
        Assert.IsAssignableFrom<EditingService>(provider.GetRequiredService<EditingService>());
        Assert.IsAssignableFrom<ServerService>(provider.GetRequiredService<IServerService>());
    }

    [Fact]
    public void Should_Use_The_In_Memory_Session_Store_Without_Redis()
    {
        using ServiceProvider provider = wired().BuildServiceProvider(validateScopes: true);

        Assert.IsType<InMemorySessionStore>(provider.GetRequiredService<ISessionStore>());
    }

    [Fact]
    public async Task Should_Use_The_Redis_Session_Store_With_Redis()
    {
        // The client dials lazily, so resolving the store reaches no server.
        ServiceCollection services = wired(makeOptions(redisUrl: "redis://localhost:6379"));

        ServiceDescriptor store = services.Last(d => d.ServiceType == typeof(ISessionStore));
        Assert.Equal(typeof(RedisSessionStore), store.ImplementationType);
        await using ServiceProvider provider = services.BuildServiceProvider(validateScopes: true);
        Assert.IsType<RedisSessionStore>(provider.GetRequiredService<ISessionStore>());
    }

    [Fact]
    public void Should_Fail_The_Start_On_A_Malformed_Redis_Url()
    {
        Assert.Throws<ArgumentException>(() => wired(makeOptions(redisUrl: "localhost:6379,password=x")));
    }

    [Fact]
    public async Task Should_Report_A_Crashed_Loop_And_Only_That()
    {
        ServiceCollection services = new();
        services.AddSingleton<IHostedService>(new StubLoop(crash: false));
        await using ServiceProvider provider = services.BuildServiceProvider();
        StubLoop healthy = (StubLoop)provider.GetRequiredService<IHostedService>();
        await healthy.StartAsync(CancellationToken.None);
        await healthy.StopAsync(CancellationToken.None);
        Assert.False(BotComposition.AnyLoopFaulted(provider));

        services.AddSingleton<IHostedService>(new StubLoop(crash: true));
        await using ServiceProvider crashed = services.BuildServiceProvider();
        StubLoop faulting = crashed.GetServices<IHostedService>().OfType<StubLoop>().Last();
        await faulting.StartAsync(CancellationToken.None);
        await faulting.StopAsync(CancellationToken.None);
        Assert.True(BotComposition.AnyLoopFaulted(crashed));
    }

    /// <summary>A start-up that fails is logged, stops the host and is reported as a failure — never an exception out of Program; a stop asked meanwhile is a plain shutdown.</summary>
    [Fact]
    public async Task Should_Report_A_Failed_Start_And_Treat_A_Stop_Meanwhile_As_A_Shutdown()
    {
        MockLogger<CompositionRootTests> logger = new();
        int stops = 0;
        Task stop() { stops++; return Task.CompletedTask; }
        using CancellationTokenSource shutdown = new();

        Assert.True(await BotComposition.RanAsync(() => Task.CompletedTask, stop, logger, shutdown.Token));
        Assert.Equal(0, stops);
        Assert.False(await BotComposition.RanAsync(() => throw new HttpRequestException("no route"), stop, logger, shutdown.Token));
        Assert.Equal(1, stops);
        Assert.Contains(logger.Entries, e => e.Level == LogLevel.Critical);
        // A cancellation that is not the shutdown's is a failure like any other.
        Assert.False(await BotComposition.RanAsync(() => throw new OperationCanceledException(), stop, logger, shutdown.Token));

        await shutdown.CancelAsync();
        Assert.True(await BotComposition.RanAsync(() => throw new OperationCanceledException(), stop, logger, shutdown.Token));
        Assert.Equal(3, stops);
    }

    [Fact]
    public void Should_Register_The_Application_Layer_On_Its_Own()
    {
        // AddStencilApplication is callable without the host: its dependencies come from
        // Infrastructure, so on its own it declares services but resolves none.
        ServiceCollection services = new();
        services.AddStencilApplication();

        Assert.Contains(services, d => d.ServiceType == typeof(EditingService));
        Assert.Contains(services, d => d.ServiceType == typeof(IServerService));
        Assert.Contains(services, d => d.ServiceType == typeof(PromptService));
        Assert.Contains(services, d => d.ServiceType == typeof(LlmAttachmentLoader));
        Assert.All(services, d => Assert.Equal(ServiceLifetime.Singleton, d.Lifetime));
    }

    [Fact]
    public void Should_Register_The_Configured_Chat_Apis_And_Llm_Cap()
    {
        ServiceCollection services = new();
        services.AddLogging();
        services.AddStencilInfrastructure(makeOptions());
        using ServiceProvider provider = services.BuildServiceProvider(validateScopes: true);

        Assert.NotNull(provider.GetRequiredService<IReadOnlyList<LlmProfile>>());
        Assert.NotNull(provider.GetRequiredService<LlmGate>());
        Assert.Same(makeOptions().Llm.Provider, provider.GetRequiredService<LlmOptions>().Provider);
    }

    private sealed class StubLoop(bool crash) : BackgroundService
    {
        protected override async Task ExecuteAsync(CancellationToken stoppingToken)
        {
            await Task.Yield();
            if (crash)
            {
                throw new InvalidOperationException("boom");
            }
        }
    }
}
