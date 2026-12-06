// Upstream failure classification (llm-contract.md §6.3, "Upstream failures say
// WHY"): a proxied call the upstream rejects must tell the user WHICH condition
// they can act on — out of credits, key rejected, unknown model, upstream rate
// limit, timeout, unreachable host. Error() keeps the full detail for the server
// log; ClientMessage() is the sanitized, bounded text a client may render.
package llm

import (
	"context"
	"errors"
	"fmt"
	"net"
	"strings"
)

// UpstreamKind is the small typed set of conditions the proxy distinguishes.
type UpstreamKind string

const (
	KindCredits    UpstreamKind = "credits"    // no credit balance / billing not set up
	KindAuth       UpstreamKind = "auth"       // key missing, invalid or revoked
	KindModel      UpstreamKind = "model"      // model unknown or not accessible
	KindRateLimit  UpstreamKind = "rateLimit"  // the UPSTREAM's limit, not this server's
	KindOverloaded UpstreamKind = "overloaded" // upstream 5xx / temporarily unavailable
	KindTimeout    UpstreamKind = "timeout"    // no reply within LLM_TIMEOUT_SECONDS
	KindNetwork    UpstreamKind = "network"    // DNS/dial failure, connection refused
	KindUnknown    UpstreamKind = "unknown"    // fall back to the upstream's own text
)

// maxUpstreamDetail bounds the upstream text echoed to clients (contract §6.3).
const maxUpstreamDetail = 200

// scanUpstreamDetail bounds how much raw upstream text the sanitizer touches at
// all — the body cap is 8 MiB and none of it is trusted.
const scanUpstreamDetail = 4 * maxUpstreamDetail

// reasons are the per-kind phrasings. For a recognised kind the reason is the WHOLE client message
// (contract §6.3, "Say the reason once"), so each is a single clause that reads on its own.
var reasons = map[UpstreamKind]string{
	KindCredits:    "the LLM provider is out of credits or has no active billing",
	KindAuth:       "the LLM provider rejected the API key",
	KindModel:      "the LLM provider does not have the requested model",
	KindRateLimit:  "the LLM provider is rate-limiting this server",
	KindOverloaded: "the LLM provider is temporarily unavailable",
	KindTimeout:    "the LLM provider did not respond in time",
	KindNetwork:    "the LLM provider is unreachable from this server",
	KindUnknown:    "the LLM provider returned an error",
}

// UpstreamError is a failure that came from (or on the way to) the upstream
// provider, as opposed to a bug in this server.
type UpstreamError struct {
	Kind     UpstreamKind
	Provider string
	Status   int    // upstream HTTP status, 0 for transport failures
	Type     string // the provider's own error type/code field, when it has one
	Detail   string // the upstream's message — untrusted, log-only until sanitized
	Err      error  // transport error, when the request never got a response

	// secret is the configured API key, kept only so ClientMessage can refuse to
	// echo upstream text containing it. Never formatted or logged.
	secret string
}

// Error is the server-log form: the upstream detail scrubbed and capped like a client's, the endpoint kept.
func (e *UpstreamError) Error() string {
	if e.Err != nil {
		return fmt.Sprintf("llm: %s request failed: %s", e.Provider, scrubForLog(e.Err.Error(), e.secret))
	}
	head := "llm: " + e.Provider
	if t := scrubForLog(e.Type, e.secret); t != "" {
		head += " " + t
	}
	if detail := scrubForLog(e.Detail, e.secret); detail != "" {
		return fmt.Sprintf("%s (HTTP %d): %s", head, e.Status, detail)
	}
	return fmt.Sprintf("%s HTTP %d", head, e.Status)
}

func (e *UpstreamError) Unwrap() error { return e.Err }

// ClientMessage is the sanitized, actionable reason clients render: a recognised condition is said ONCE,
// the bare reason. Only an unrecognised failure carries the upstream's own bounded text plus its status.
func (e *UpstreamError) ClientMessage() string {
	if msg, ok := reasons[e.Kind]; ok && e.Kind != KindUnknown {
		return msg
	}
	msg := reasons[KindUnknown]
	if e.Status > 0 {
		msg += fmt.Sprintf(" (HTTP %d)", e.Status)
	}
	// Transport errors carry the request URL, so their text is log-only.
	if e.Err == nil {
		if detail := sanitizeUpstreamText(e.Detail, e.secret); detail != "" {
			msg += ": " + detail
		}
	}
	return msg
}

// classifyUpstream maps an upstream reply onto a kind. The provider's own error type/code and the HTTP
// status are checked before any string matching, so this is not Anthropic-specific.
func classifyUpstream(status int, errType, message string) UpstreamKind {
	t := strings.ToLower(errType)
	m := strings.ToLower(message)
	switch {
	// Billing first: a spent balance arrives as a 400 or a 429 depending on vendor.
	case hasAny(t, "insufficient_quota", "billing", "credit"),
		hasAny(m, "credit balance", "insufficient_quota", "insufficient quota", "purchase credits", "billing", "out of credits"),
		status == 402:
		return KindCredits
	case hasAny(t, "authentication", "invalid_api_key", "permission", "unauthorized", "forbidden"),
		status == 401, status == 403:
		return KindAuth
	case hasAny(t, "model_not_found", "not_found"),
		hasAny(m, "model not found", "unknown model", "does not exist", "try pulling", "no such model"),
		status == 404:
		return KindModel
	case hasAny(t, "rate_limit"), status == 429:
		return KindRateLimit
	case status == 408, status == 504:
		return KindTimeout
	case hasAny(t, "overloaded", "api_error"), status >= 500:
		return KindOverloaded
	}
	return KindUnknown
}

// classifyTransport maps a request that never got a reply.
func classifyTransport(err error) UpstreamKind {
	if errors.Is(err, context.DeadlineExceeded) {
		return KindTimeout
	}
	var ne net.Error
	if errors.As(err, &ne) && ne.Timeout() {
		return KindTimeout
	}
	return KindNetwork
}

func hasAny(s string, subs ...string) bool {
	for _, sub := range subs {
		if strings.Contains(s, sub) {
			return true
		}
	}
	return false
}

// statusErr builds the classified error for a non-2xx upstream reply. errType is
// the provider's type/code field(s), empty when it has none.
func (c *Client) statusErr(status int, errType, detail string) *UpstreamError {
	return &UpstreamError{
		Kind: classifyUpstream(status, errType, detail), Provider: c.provider,
		Status: status, Type: errType, Detail: detail, secret: c.key,
	}
}

// transportErr builds the classified error for a request that never landed.
func (c *Client) transportErr(err error) *UpstreamError {
	return &UpstreamError{
		Kind: classifyTransport(err), Provider: c.provider, Err: err, secret: c.key,
	}
}

// badReply is a 2xx body outside the documented shape: a typed failure, never a silent empty reply.
func (c *Client) badReply(status int, detail string) *UpstreamError {
	return &UpstreamError{Kind: KindUnknown, Provider: c.provider, Status: status, Detail: detail, secret: c.key}
}
