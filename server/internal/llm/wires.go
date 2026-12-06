package llm

// The proxy's wire constants — each provider's default base URL and chat path, the Messages API version —
// as common/config/llm/providers.json states them; config embeds that file and hands the table here.

import (
	"encoding/json"
	"fmt"
)

// Wire is one provider's endpoint shape.
type Wire struct {
	DefaultBaseURL string `json:"defaultBaseUrl"`
	ChatPath       string `json:"chatPath"`
}

// Wires is the provider table the proxy speaks by.
type Wires struct {
	Providers         map[string]Wire `json:"providers"`
	AnthropicUpstream struct {
		Version string `json:"version"`
	} `json:"anthropicUpstream"`
	// Reply.MaxBytes caps an upstream body's text and JSON: LLM_BASE_URL is configurable, so a hostile
	// upstream must not grow the heap per in-flight request. ReplyReadCap adds one clip's base64 to it.
	Reply struct {
		MaxBytes int `json:"maxBytes"`
	} `json:"reply"`
	ReplyImages ReplyImageCaps `json:"replyImages"`
}

// ParseWires reads providers.json, refusing one that leaves a proxied provider without its endpoint.
func ParseWires(raw []byte) (Wires, error) {
	var w Wires
	if err := json.Unmarshal(raw, &w); err != nil {
		return Wires{}, fmt.Errorf("llm: providers.json: %w", err)
	}
	for _, p := range []string{ProviderAnthropic, ProviderOllama, ProviderOpenAI} {
		if e := w.Providers[p]; e.DefaultBaseURL == "" || e.ChatPath == "" {
			return Wires{}, fmt.Errorf("llm: providers.json gives %s no defaultBaseUrl or chatPath", p)
		}
	}
	if w.AnthropicUpstream.Version == "" {
		return Wires{}, fmt.Errorf("llm: providers.json gives no anthropicUpstream.version")
	}
	if w.Reply.MaxBytes <= 0 {
		return Wires{}, fmt.Errorf("llm: providers.json gives no reply.maxBytes")
	}
	if err := w.ReplyImages.validate(); err != nil {
		return Wires{}, err
	}
	return w, nil
}

// of is provider's wire; "" and an unknown id are Anthropic's, as mappingFor resolves them.
func (w Wires) of(provider string) Wire {
	if e, ok := w.Providers[provider]; ok && KnownProvider(provider) {
		return e
	}
	return w.Providers[ProviderAnthropic]
}

// BaseURL is the endpoint used when LLM_BASE_URL is unset — the defaults table every client ships.
func (w Wires) BaseURL(provider string) string { return w.of(provider).DefaultBaseURL }

// ReplyReadCap is the most an upstream body buffers: reply.maxBytes plus one maxClipBytes clip as base64
// (4 characters per 3 bytes), so the largest clip §6.6 keeps can arrive at all.
func (w Wires) ReplyReadCap() int {
	return w.Reply.MaxBytes + (w.ReplyImages.MaxClipBytes+2)/3*4
}
