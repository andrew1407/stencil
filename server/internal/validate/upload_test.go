package validate

// The bounds every refusal is a 400 for: an upload's stated size, an expected version, the id shape.

import (
	"math"
	"strings"
	"testing"
)

func TestImageSizeBounds(t *testing.T) {
	for _, tc := range []struct {
		w, h         string
		wantW, wantH int
		wantErr      string
	}{
		{"", "", 0, 0, ""},
		{"640", "480", 640, 480, ""},
		{"65535", "0", MaxImageSide, 0, ""},
		{"65536", "1", 0, 0, "w must be"},
		{"1", "-1", 0, 0, "h must be"},
		{"x", "1", 0, 0, "w must be"},
	} {
		w, h, err := ImageSize(tc.w, tc.h)
		if tc.wantErr != "" {
			if err == nil || !strings.HasPrefix(err.Error(), tc.wantErr) {
				t.Errorf("ImageSize(%q,%q) err %v, want %q", tc.w, tc.h, err, tc.wantErr)
			}
			continue
		}
		if err != nil || w != tc.wantW || h != tc.wantH {
			t.Errorf("ImageSize(%q,%q) = %d,%d,%v", tc.w, tc.h, w, h, err)
		}
	}
}

func TestVersionFitsInt4(t *testing.T) {
	for v, ok := range map[int64]bool{0: true, math.MaxInt32: true, -1: false, math.MaxInt32 + 1: false} {
		if (Version(v) == nil) != ok {
			t.Errorf("Version(%d) accepted=%v, want %v", v, !ok, ok)
		}
	}
}

func TestProjectIDShape(t *testing.T) {
	for id, ok := range map[string]bool{"p_abc_1": true, "p_0_z": true, "../etc": false, "p_ABC_1": false, "p_a": false, "p_a_b/": false, "": false} {
		if ProjectID(id) != ok {
			t.Errorf("ProjectID(%q) = %v, want %v", id, !ok, ok)
		}
	}
}
