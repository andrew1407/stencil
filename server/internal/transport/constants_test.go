package transport

import (
	"bytes"
	"os"
	"path/filepath"
	"runtime"
	"testing"
)

// Drift check against the canonical common/config/constants.json: the embedded copy stays byte-identical,
// so the feed frame cap can only change there.
func TestConstantsAssetPinsCanonical(t *testing.T) {
	_, thisFile, _, ok := runtime.Caller(0)
	if !ok {
		t.Fatal("runtime.Caller failed")
	}
	canonical := filepath.Join(filepath.Dir(thisFile), "..", "..", "..", "common", "config", "constants.json")
	raw, err := os.ReadFile(canonical)
	if os.IsNotExist(err) {
		t.Skipf("canonical %s not present (standalone server checkout)", canonical)
	}
	if err != nil {
		t.Fatal(err)
	}
	if !bytes.Equal(raw, constantsAsset) {
		t.Errorf("assets/constants.json differs from %s — run go generate ./...", canonical)
	}
	if MaxMessageBytes <= MaxHelloBytes {
		t.Errorf("the feed frame cap %d is not above the hello cap %d", MaxMessageBytes, MaxHelloBytes)
	}
}
