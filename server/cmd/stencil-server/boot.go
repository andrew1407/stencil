package main

// Boot wiring split out of main(): the REST dependency set, the opt-in LLM
// proxy, and the warnings an operator must see before the listeners come up.

import (
	"context"
	"fmt"
	"log"
	"os"
	"path/filepath"
	"strings"

	"stencil/server/internal/config"
	"stencil/server/internal/eventbus"
	"stencil/server/internal/filestore"
	"stencil/server/internal/httpapi"
	"stencil/server/internal/hub"
	"stencil/server/internal/llm"
	"stencil/server/internal/redisbus"
	"stencil/server/internal/store"
)

// apiDeps assembles the REST handler's dependency set and logs the auth posture
// it implies — the one thing an operator must read before traffic arrives.
func apiDeps(cfg config.Config, st *store.Store, fs *filestore.Store, b eventbus.Bus) httpapi.Deps {
	deps := httpapi.Deps{
		Projects:          st,
		Sessions:          st,
		Files:             fs,
		Charges:           st,
		Bus:               b,
		TokenTTL:          cfg.TokenTTL,
		ProjectTTL:        cfg.ProjectTTL,
		MaxBodyBytes:      cfg.MaxBodyBytes,
		SessionQuotaBytes: cfg.SessionQuotaBytes,
		AdminToken:        cfg.AdminToken,
		AuthOpen:          cfg.AuthOpen,
		AuthRatePerMin:    cfg.AuthRatePerMin,
		WriteRatePerMin:   cfg.WriteRatePerMin,
		TrustedProxies:    cfg.TrustedProxies,
		OpTimeout:         cfg.OpTimeout,
		RetryAfter:        cfg.HTTP.RetryAfter,
		BusyRetryAfter:    cfg.HTTP.BusyRetryAfter,
		ProjectsPageSize:  cfg.HTTP.ProjectsPageSize,
	}
	if cfg.AuthOpen {
		log.Printf("WARNING: AUTH_OPEN=1 — token issuance is OPEN: anyone who can reach this server " +
			"gets full workspace access (projects, chat transcripts, the LLM proxy). Use only on trusted networks.")
	} else if cfg.AdminTokenGenerated {
		log.Printf("auth: ADMIN_TOKEN not set — generated for this run and written to %s (mode 0600)", adminTokenPath(cfg))
	}
	configureLLM(cfg, &deps) // opt-in proxy, or a log line saying why not
	return deps
}

// adminTokenPath is where a generated admin token is kept: inside the filestore root, which boot already
// needs writable, and out of reach of the projects/ tree every route serves.
func adminTokenPath(cfg config.Config) string {
	return filepath.Join(cfg.FilestoreRoot, ".admin-token")
}

// writeAdminToken stores a generated admin token owner-only, so it never reaches a log.
func writeAdminToken(cfg config.Config) error {
	if !cfg.AdminTokenGenerated || cfg.AuthOpen {
		return nil
	}
	f, err := os.OpenFile(adminTokenPath(cfg), os.O_WRONLY|os.O_CREATE|os.O_TRUNC, 0o600)
	if err != nil {
		return fmt.Errorf("write the generated admin token (set ADMIN_TOKEN instead): %w", err)
	}
	err = f.Chmod(0o600)
	if err == nil {
		_, err = f.WriteString(cfg.AdminToken + "\n")
	}
	if cerr := f.Close(); err == nil {
		err = cerr
	}
	return err
}

// configureLLM attaches the proxy to deps when a provider is fully configured,
// and otherwise logs why it stays off.
func configureLLM(cfg config.Config, deps *httpapi.Deps) {
	// The proxy is opt-in: unconfigured, /llm/* reports disabled
	// (info: enabled=false; chat: 503 llmDisabled).
	llmBase := cfg.LLMBaseURL
	if llmBase == "" {
		llmBase = cfg.LLMWires.BaseURL(cfg.LLMProvider)
	}
	llmKey := llm.ResolveKey(cfg.LLMProvider, cfg.LLMAPIKey, cfg.AnthropicKey)
	if llmKey != "" {
		// Shape only — never key material: enough to spot a truncated paste, a
		// stray quote/space, or an edit that landed in the wrong .env.
		log.Printf("llm: key loaded (len %d, sk-ant prefix: %v, clean: %v)", len(llmKey),
			strings.HasPrefix(llmKey, "sk-ant-"), llmKey == strings.TrimSpace(llmKey))
	}
	if llmKey == "" && cfg.AnthropicKey != "" {
		log.Printf("llm: ANTHROPIC_API_KEY is set but LLM_PROVIDER is %q — it is NOT sent to a "+
			"non-Anthropic upstream. Use LLM_API_KEY for that provider's own key.", cfg.LLMProvider)
	}
	_, reason := llm.Enablement(cfg.LLMProvider, cfg.LLMAPIKey, cfg.AnthropicKey)
	switch reason {
	case llm.DisabledUnknownProvider:
		log.Printf("llm: unknown LLM_PROVIDER %q — the proxy stays DISABLED "+
			"(known: anthropic, ollama, openai-compat)", cfg.LLMProvider)
	case llm.DisabledMissingKey:
		// Not an error — the proxy is opt-in — but say so, or "llm=false" on the
		// listen line is the only clue and it reads like a failure.
		log.Printf("llm: no LLM_API_KEY configured for provider %q — the proxy is OFF "+
			"(GET /llm/info reports enabled=false).", cfg.LLMProvider)
	default:
		// Token issuance is always gated now (ADMIN_TOKEN set or boot-generated),
		// so a configured provider can safely enable the proxy.
		deps.LLM = llm.New(cfg.LLMProvider, llmBase, llmKey, cfg.LLMModel,
			cfg.LLMMaxTokens, cfg.LLMTimeout, cfg.LLMWires)
		deps.LLMRatePerMin = cfg.LLMRatePerMin
		deps.LLMMaxInFlight = cfg.LLMMaxInFlight
	}
}

// filestoreWarning returns the boot warning for a relative FILESTORE_ROOT ("" when absolute): it resolves
// against the working directory, so the stored bytes vanish with an unmounted container.
func filestoreWarning(root string) string {
	if root == "" || filepath.IsAbs(root) {
		return ""
	}
	return fmt.Sprintf("WARNING: FILESTORE_ROOT %q is relative — it resolves against the working "+
		"directory, so in a container with no mounted volume the stored image bytes are lost on restart. "+
		"Set an absolute path.", root)
}

// openBus returns a Redis-backed bus when REDIS_URL is set, else an in-process
// bus (single-instance deployments).
func openBus(ctx context.Context, cfg config.Config) (eventbus.Bus, error) {
	if cfg.RedisURL == "" {
		return eventbus.NewInProcBuffered(cfg.Live.BusSubBuffer), nil
	}
	return redisbus.NewWithOptions(ctx, cfg.RedisURL, redisbus.Options{PoolSize: cfg.Redis.PoolSize,
		DialTimeout: cfg.Redis.DialTimeout, IOTimeout: cfg.Redis.IOTimeout, SubBuffer: cfg.Live.BusSubBuffer,
		SubscribeTimeout: cfg.Redis.SubscribeTimeout})
}

// hubOptions sizes the hub from config; its token lookup shares OP_TIMEOUT_SECONDS with the REST handlers.
func hubOptions(cfg config.Config) []hub.Option {
	return []hub.Option{
		hub.WithHelloLimit(cfg.HelloRatePerMin, cfg.TrustedProxies),
		hub.WithOriginCheck(httpapi.FeedOriginAllowed(cfg.CORSOrigins)),
		hub.WithMaxConnsPerIP(cfg.Live.MaxConnsPerIP),
		hub.WithMaxConns(cfg.Live.MaxConns),
		hub.WithTuning(hub.Tuning{OpTimeout: cfg.OpTimeout, HelloTimeout: cfg.Live.HelloTimeout,
			NoticeTimeout: cfg.Live.NoticeTimeout, FeedBuffer: cfg.Live.BusSubBuffer,
			ReverifyEvery: cfg.Live.ReverifyEvery, ReverifyBatch: cfg.Live.ReverifyBatch, ReverifyPass: cfg.Live.ReverifyPass}),
	}
}
