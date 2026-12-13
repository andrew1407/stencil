package validate

import (
	"testing"

	"stencil/server/internal/testutil/canon"
)

// Drift check against the canonical common/config/llm/providers.json: the embedded copy stays
// byte-identical, so the §7 attachment allowlist can only change there.
func TestProvidersAssetPinsCanonical(t *testing.T) {
	canon.Pin(t, "config/llm/providers.json", providersAsset)
	for _, want := range []string{"image/png", "image/jpeg", "image/webp", "image/gif"} {
		if !llmImageMediaTypes[want] {
			t.Errorf("%s fell out of the §7 allowlist", want)
		}
	}
}
