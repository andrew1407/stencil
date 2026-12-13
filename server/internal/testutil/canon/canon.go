// Package canon reads the repository's common/ tree for tests: the tables the server embeds a generated
// copy of and the corpora it walks. It imports no server package, so every package's tests can use it.
package canon

import (
	"bytes"
	"encoding/json"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
)

// Read returns common/<rel>. A checkout without that part of common/ (the server alone, or an image
// build's context) skips the test; a file missing from a part that is there fails it.
func Read(t testing.TB, rel string) []byte {
	t.Helper()
	_, here, _, ok := runtime.Caller(0)
	if !ok {
		t.Fatal("runtime.Caller failed")
	}
	common := filepath.Join(filepath.Dir(here), "..", "..", "..", "..", "common")
	part, _, _ := strings.Cut(rel, "/")
	if _, err := os.Stat(filepath.Join(common, part)); os.IsNotExist(err) {
		t.Skipf("common/%s not present (standalone server checkout)", part)
	}
	raw, err := os.ReadFile(filepath.Join(common, filepath.FromSlash(rel)))
	if err != nil {
		t.Fatalf("common/%s: %v", rel, err)
	}
	return raw
}

// Pin fails the test when embedded, a generated copy, is not byte-equal to common/<rel>, and returns
// the canonical bytes.
func Pin(t testing.TB, rel string, embedded []byte) []byte {
	t.Helper()
	raw := Read(t, rel)
	if !bytes.Equal(raw, embedded) {
		t.Errorf("the embedded copy of common/%s differs from it (%d vs %d bytes) — run go generate ./...", rel, len(embedded), len(raw))
	}
	return raw
}

// Fixture decodes the corpus common/fixtures/<rel> into `into`.
func Fixture(t testing.TB, rel string, into any) {
	t.Helper()
	if err := json.Unmarshal(Read(t, "fixtures/"+rel), into); err != nil {
		t.Fatalf("common/fixtures/%s: %v", rel, err)
	}
}
