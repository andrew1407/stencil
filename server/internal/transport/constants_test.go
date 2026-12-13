package transport

import (
	"testing"

	"stencil/server/internal/testutil/canon"
)

// Drift check against the canonical common/config/constants.json: the embedded copy stays byte-identical,
// so the feed frame cap can only change there.
func TestConstantsAssetPinsCanonical(t *testing.T) {
	canon.Pin(t, "config/constants.json", constantsAsset)
	if MaxMessageBytes <= MaxHelloBytes {
		t.Errorf("the feed frame cap %d is not above the hello cap %d", MaxMessageBytes, MaxHelloBytes)
	}
}
