package llm

// Scrubbing upstream prose before a client sees it. LLM_BASE_URL is operator
// config, so the text on the other end is not ours: it may echo the key back, or
// name internal hosts. Nothing leaves here unredacted (sanitize_test.go).

import (
	"regexp"
	"strings"
	"unicode"
)

// secretish matches token-shaped runs so a key or base64 payload echoed by an upstream never reaches a
// client. The separators are punctuation (or "bearer "), so ordinary prose survives intact.
var secretish = regexp.MustCompile(`(?i)(?:bearer|basic) +[A-Za-z0-9._~+/=-]{8,}` +
	`|\b(?:sk|pk|api[-_]?key|key|token|secret)[-_=:][A-Za-z0-9._-]{6,}` +
	`|[A-Za-z0-9_-]{24,}`)

// urlish matches absolute URLs — internal endpoints are not the client's business.
var urlish = regexp.MustCompile(`(?i)[a-z][a-z0-9+.-]*://\S+`)

// sanitizeUpstreamText makes untrusted upstream text safe for an error message: control characters out,
// URLs and token-shaped runs redacted, capped. Returns "" when any fragment of secret survives.
func sanitizeUpstreamText(text, secret string) string {
	return scrub(text, secret, true, maxUpstreamDetail)
}

// scrubForLog is the server log's form: the same scrub, but the operator-configured endpoint a transport
// error names stays readable, under a looser cap.
func scrubForLog(text, secret string) string {
	return scrub(text, secret, false, scanUpstreamDetail)
}

func scrub(text, secret string, redactURLs bool, limit int) string {
	if text == "" {
		return ""
	}
	// The configured key itself, token-shaped or not (a short local key is neither), never survives.
	if len(secret) >= secretFragment {
		text = strings.ReplaceAll(text, secret, "[redacted]")
	}
	if r := []rune(text); len(r) > scanUpstreamDetail {
		text = string(r[:scanUpstreamDetail])
	}
	// Newlines, control and other non-printing runes out: the message must not be
	// able to forge extra lines of server output.
	text = strings.Map(func(r rune) rune {
		if !unicode.IsPrint(r) {
			return ' '
		}
		return r
	}, text)
	if redactURLs {
		text = urlish.ReplaceAllString(text, "[redacted]")
	}
	text = secretish.ReplaceAllString(text, "[redacted]")
	text = strings.Join(strings.Fields(text), " ")
	if r := []rune(text); len(r) > limit {
		text = strings.TrimSpace(string(r[:limit-1])) + "…"
	}
	if containsSecretFragment(text, secret) {
		return ""
	}
	return text
}

// secretFragment is the shortest run of the configured key that counts as a leak (bytes).
const secretFragment = 8

// containsSecretFragment reports whether text shows any 8-character run of the
// configured key — a partial key is still a leak.
func containsSecretFragment(text, secret string) bool {
	if len(secret) < secretFragment {
		return false
	}
	for i := 0; i+secretFragment <= len(secret); i++ {
		if strings.Contains(text, secret[i:i+secretFragment]) {
			return true
		}
	}
	return false
}
