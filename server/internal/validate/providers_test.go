package validate

import (
	"bytes"
	"os"
	"path/filepath"
	"runtime"
	"testing"
)

// Drift check against the canonical common/config/llm/providers.json: the embedded copy stays
// byte-identical, so the §7 attachment allowlist can only change there.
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
	for _, want := range []string{"image/png", "image/jpeg", "image/webp", "image/gif"} {
		if !llmImageMediaTypes[want] {
			t.Errorf("%s fell out of the §7 allowlist", want)
		}
	}
}
