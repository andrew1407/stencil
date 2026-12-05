package config

import (
	"bytes"
	"os"
	"path/filepath"
	"runtime"
	"testing"
)

// Drift check against the canonical common/config/llm/providers.json: the embedded copy stays
// byte-identical, so LLM_MODEL's default can only change there.
func TestProvidersAssetPinsCanonical(t *testing.T) {
	_, thisFile, _, ok := runtime.Caller(0)
	if !ok {
		t.Fatal("runtime.Caller failed")
	}
	canonical := filepath.Join(filepath.Dir(thisFile), "..", "..", "..", "common", "config", "llm", "providers.json")
	raw, err := os.ReadFile(canonical)
	if os.IsNotExist(err) {
		t.Skipf("canonical %s not present (standalone server checkout)", canonical)
	}
	if err != nil {
		t.Fatal(err)
	}
	if !bytes.Equal(raw, providersAsset) {
		t.Errorf("assets/providers.json differs from %s — run go generate ./...", canonical)
	}
}

// The defaults Load falls back on are the asset's, not a retyped literal.
func TestLLMDefaultsComeFromTheAsset(t *testing.T) {
	chdirTemp(t)
	clearEnv(t)
	for _, k := range []string{"LLM_MODEL", "LLM_MAX_TOKENS", "LLM_TIMEOUT_SECONDS"} {
		t.Setenv(k, "")
		os.Unsetenv(k)
	}
	cfg, err := Load()
	if err != nil {
		t.Fatal(err)
	}
	if cfg.LLMModel != serverLLMDefaults.Model || cfg.LLMMaxTokens != serverLLMDefaults.MaxTokens {
		t.Fatalf("defaults %q/%d, asset says %+v", cfg.LLMModel, cfg.LLMMaxTokens, serverLLMDefaults)
	}
	if cfg.LLMTimeout != serverLLMDefaults.ChatTimeout || cfg.LLMTimeout <= 0 {
		t.Fatalf("LLM timeout %v, asset says %v", cfg.LLMTimeout, serverLLMDefaults.ChatTimeout)
	}
	if cfg.LLMWires.BaseURL("ollama") == "" || cfg.LLMWires.AnthropicUpstream.Version == "" {
		t.Fatalf("the wire table did not reach the config: %+v", cfg.LLMWires)
	}
}
