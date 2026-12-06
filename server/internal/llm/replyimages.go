package llm

// The pictures and clips an upstream reply carries (llm-providers.md §6.6): each wire's candidates checked against
// providers.json → replyImages into the canonical protocol.LlmImage; the rest are dropped, never an error.
// The browser twin is browser/js/llm/replyImages.js; clients re-check what the relay sends.

import (
	"bytes"
	"encoding/base64"
	"encoding/json"
	"fmt"
	"io"
	"regexp"
	"slices"
	"strings"

	"stencil/server/internal/protocol"
)

// ReplyImageCaps is providers.json → replyImages; maxSide is a decoder's bound, unused by the relay.
type ReplyImageCaps struct {
	MaxCount     int      `json:"maxCount"`
	MaxBytes     int      `json:"maxBytes"`
	MaxClipBytes int      `json:"maxClipBytes"`
	MaxSide      int      `json:"maxSide"`
	MediaTypes   []string `json:"mediaTypes"`
	ClipTypes    []string `json:"clipTypes"`
	MP4Brands    []string `json:"mp4Brands"`
}

// Each type's leading bytes; -1 matches any byte (WebP is RIFF, a 4-byte size, then WEBP; MP4 is a
// box size, then ftyp and a major brand checked against mp4Brands).
var imageSignatures = map[string][]int{
	"image/png":  {0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a},
	"image/jpeg": {0xff, 0xd8, 0xff},
	"image/webp": {0x52, 0x49, 0x46, 0x46, -1, -1, -1, -1, 0x57, 0x45, 0x42, 0x50},
	"image/gif":  {0x47, 0x49, 0x46, 0x38, -1, 0x61},
	"video/mp4":  {-1, -1, -1, -1, 0x66, 0x74, 0x79, 0x70},
	"video/webm": {0x1a, 0x45, 0xdf, 0xa3},
}

// sniffHead is how many base64 characters the signatures read: 12 bytes, the MP4 brand's end.
const sniffHead = 16

var dataURL = regexp.MustCompile(`(?is)^data:([a-z]+/[a-z0-9.+-]+);base64,(.*)$`)

func (r ReplyImageCaps) validate() error {
	if r.MaxCount <= 0 || r.MaxBytes <= 0 || r.MaxClipBytes < r.MaxBytes || r.MaxSide <= 0 || len(r.MediaTypes) == 0 {
		return fmt.Errorf("llm: providers.json gives no replyImages caps")
	}
	for _, t := range r.MediaTypes {
		if imageSignatures[t] == nil {
			return fmt.Errorf("llm: providers.json replyImages names %q, which has no signature", t)
		}
	}
	for _, t := range r.ClipTypes {
		if !slices.Contains(r.MediaTypes, t) {
			return fmt.Errorf("llm: providers.json replyImages clipTypes names %q, not a mediaType", t)
		}
	}
	if slices.Contains(r.MediaTypes, "video/mp4") && len(r.MP4Brands) == 0 {
		return fmt.Errorf("llm: providers.json replyImages gives no mp4Brands")
	}
	return nil
}

// isClip tells a clip (GIF, MP4, WebM) from a still picture (llm-chat §14.6).
func (r ReplyImageCaps) isClip(mediaType string) bool { return slices.Contains(r.ClipTypes, mediaType) }

func (r ReplyImageCaps) signed(t string, head []byte) bool {
	sig := imageSignatures[t]
	if len(head) < len(sig) {
		return false
	}
	for i, b := range sig {
		if b >= 0 && head[i] != byte(b) {
			return false
		}
	}
	switch t {
	case "video/mp4":
		return len(head) >= 12 && slices.Contains(r.MP4Brands, string(head[8:12]))
	case "image/gif":
		return head[4] == '7' || head[4] == '9'
	}
	return true
}

func (r ReplyImageCaps) sniff(head []byte) string {
	for _, t := range r.MediaTypes {
		if r.signed(t, head) {
			return t
		}
	}
	return ""
}

// of is one candidate as the canonical picture, or nil; a declared type must agree with the bytes.
// The payload is checked as a stream, so a clip near maxClipBytes is never held decoded.
func (r ReplyImageCaps) of(declared, data string) *protocol.LlmImage {
	b64 := strings.Join(strings.Fields(data), "")
	if len(b64) < sniffHead || len(b64)%4 != 0 {
		return nil
	}
	size := len(b64)/4*3 - (len(b64) - len(strings.TrimRight(b64, "=")))
	if size > r.MaxClipBytes {
		return nil
	}
	head, err := base64.StdEncoding.DecodeString(b64[:sniffHead])
	if err != nil {
		return nil
	}
	if _, err := io.Copy(io.Discard, base64.NewDecoder(base64.StdEncoding, strings.NewReader(b64))); err != nil {
		return nil
	}
	sniffed := r.sniff(head)
	if sniffed == "" || (declared != "" && strings.ToLower(declared) != sniffed) {
		return nil
	}
	if !r.isClip(sniffed) && size > r.MaxBytes {
		return nil
	}
	return &protocol.LlmImage{MediaType: sniffed, Data: b64}
}

// ofURL reads only a data: URL; any other URL is never fetched (model output is data, §6.6).
func (r ReplyImageCaps) ofURL(url string) *protocol.LlmImage {
	m := dataURL.FindStringSubmatch(strings.TrimSpace(url))
	if m == nil {
		return nil
	}
	return r.of(m[1], m[2])
}

// keep is the readable candidates, at most maxCount in reply order; nil when none, so images stays absent.
func (r ReplyImageCaps) keep(candidates []*protocol.LlmImage) []protocol.LlmImage {
	var kept []protocol.LlmImage
	for _, c := range candidates {
		if c != nil && len(kept) < r.MaxCount {
			kept = append(kept, *c)
		}
	}
	return kept
}

// listOf is a JSON array's entries; anything else is no entries, as a malformed part is a dropped one.
func listOf(raw json.RawMessage) []json.RawMessage {
	var list []json.RawMessage
	if json.Unmarshal(raw, &list) != nil {
		return nil
	}
	return list
}

// stringOf is a JSON string's value, "" for any other value.
func stringOf(raw json.RawMessage) string {
	var s string
	if json.Unmarshal(raw, &s) != nil {
		return ""
	}
	return s
}

// isJSONString tells a present string (a blank reply when empty) from null, absent or another type.
func isJSONString(raw json.RawMessage) bool {
	return len(raw) > 0 && bytes.TrimSpace(raw)[0] == '"'
}
