// LLM_MODEL / LLM_MAX_TOKENS / LLM_TIMEOUT_SECONDS defaults and the proxy's wire table: the canonical
// common/config/llm/providers.json, embedded through assets/providers.json, a generated
// byte-equal copy (go:embed cannot leave this module) that llmdefaults_test.go pins.
package config

import (
	_ "embed"
	"encoding/json"
	"time"

	"stencil/server/internal/llm"
)

//go:generate go run ../tools/syncassets ../../../common/config/llm/providers.json assets/providers.json
//go:embed assets/providers.json
var providersAsset []byte

// llmServerDefaults is providers.json's serverDefaults block.
type llmServerDefaults struct {
	Model       string        `json:"model"`
	MaxTokens   int           `json:"maxTokens"`
	ChatTimeout time.Duration `json:"-"` // timeouts.chatSeconds
}

var (
	serverLLMDefaults = mustServerDefaults(providersAsset)
	serverLLMWires    = mustWires(providersAsset)
)

func mustServerDefaults(raw []byte) llmServerDefaults {
	var doc struct {
		ServerDefaults llmServerDefaults `json:"serverDefaults"`
		Timeouts       struct {
			ChatSeconds int `json:"chatSeconds"`
		} `json:"timeouts"`
	}
	if err := json.Unmarshal(raw, &doc); err != nil || doc.ServerDefaults.Model == "" || doc.ServerDefaults.MaxTokens <= 0 || doc.Timeouts.ChatSeconds <= 0 {
		panic("config: assets/providers.json carries no usable serverDefaults or timeouts.chatSeconds")
	}
	doc.ServerDefaults.ChatTimeout = time.Duration(doc.Timeouts.ChatSeconds) * time.Second
	return doc.ServerDefaults
}

func mustWires(raw []byte) llm.Wires {
	w, err := llm.ParseWires(raw)
	if err != nil {
		panic("config: assets/providers.json: " + err.Error())
	}
	return w
}
