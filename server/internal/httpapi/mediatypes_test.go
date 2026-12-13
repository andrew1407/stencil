package httpapi

import (
	"testing"

	"stencil/server/internal/testutil/canon"
)

// Drift check against canonical common/config/mediaTypes.json: the embedded copy must stay byte-identical.
func TestMediaTypesAssetPinsCanonical(t *testing.T) {
	canon.Pin(t, "config/mediaTypes.json", mediaTypesAsset)
}

// The types the server served before the table drove them, and nothing a browser would run.
func TestContentTypeForExtServesTheTablesImagesAndJSON(t *testing.T) {
	want := map[string]string{
		".png": "image/png", ".jpg": "image/jpeg", ".JPEG": "image/jpeg", "webp": "image/webp",
		".gif": "image/gif", ".bmp": "image/bmp", ".json": "application/json",
		".svg": "application/octet-stream", ".html": "application/octet-stream", ".avif": "application/octet-stream",
		"": "application/octet-stream",
	}
	for ext, typ := range want {
		if got := contentTypeForExt(ext); got != typ {
			t.Errorf("contentTypeForExt(%q) = %q, want %q", ext, got, typ)
		}
	}
}
