package main

import (
	"bytes"
	"log"
	"os"
	"strings"
	"testing"

	"stencil/server/internal/config"
	"stencil/server/internal/httpapi"
)

// FILESTORE_ROOT defaults to a relative path, which in a container with no
// mounted volume silently throws the bytes away on restart: boot must say so.
func TestFilestoreWarning(t *testing.T) {
	cases := []struct {
		root string
		warn bool
	}{
		{"./data/filestore", true}, // the default
		{"data/filestore", true},
		{"../shared/files", true},
		{"/var/lib/stencil/files", false},
		{"", false}, // never configured; filestore.New decides
	}
	for _, tc := range cases {
		got := filestoreWarning(tc.root)
		if (got != "") != tc.warn {
			t.Errorf("filestoreWarning(%q) = %q, want warning=%v", tc.root, got, tc.warn)
		}
		if tc.warn && !strings.Contains(got, tc.root) {
			t.Errorf("the warning should name the path: %q", got)
		}
	}
}

// The proxy stays off unless a provider is fully configured (503 llmDisabled).
func TestConfigureLLMStaysOffWithoutAKey(t *testing.T) {
	var deps httpapi.Deps
	configureLLM(config.Config{LLMProvider: "anthropic"}, &deps)
	if deps.LLM != nil {
		t.Fatal("a provider with no key must not enable the proxy")
	}
	configureLLM(config.Config{LLMProvider: "nonesuch", LLMAPIKey: "k"}, &deps)
	if deps.LLM != nil {
		t.Fatal("an unknown provider must not enable the proxy")
	}
	configureLLM(config.Config{LLMProvider: "ollama", LLMModel: "m"}, &deps)
	if deps.LLM == nil {
		t.Fatal("a keyless provider (ollama) should enable the proxy")
	}
}

// A generated admin token goes to an owner-only file and never to the log.
func TestAGeneratedAdminTokenIsWrittenNotLogged(t *testing.T) {
	cfg := config.Config{FilestoreRoot: t.TempDir(), AdminToken: "tok-secret", AdminTokenGenerated: true}
	var logged bytes.Buffer
	log.SetOutput(&logged)
	t.Cleanup(func() { log.SetOutput(os.Stderr) })
	if err := writeAdminToken(cfg); err != nil {
		t.Fatal(err)
	}
	apiDeps(cfg, nil, nil, nil)
	if strings.Contains(logged.String(), "tok-secret") {
		t.Fatalf("the admin token reached the log: %q", logged.String())
	}
	info, err := os.Stat(adminTokenPath(cfg))
	if err != nil || info.Mode().Perm() != 0o600 {
		t.Fatalf("token file: %v %v, want mode 0600", info, err)
	}
	if got, _ := os.ReadFile(adminTokenPath(cfg)); strings.TrimSpace(string(got)) != "tok-secret" {
		t.Fatalf("token file holds %q", got)
	}
}
