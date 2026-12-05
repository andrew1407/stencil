package validate

// One /llm/chat turn's bounds: each refusal names what to fix, and a well-formed turn passes.

import (
	"strings"
	"testing"

	"stencil/server/internal/protocol"
)

func stencilPrompt(s string) bool { return strings.HasPrefix(s, "stencil:") }

func TestLLMChatRefusesEachBound(t *testing.T) {
	user := func(text string) protocol.LlmMessage { return protocol.LlmMessage{Role: "user", Text: text} }
	img := func(mt, data string) protocol.LlmMessage {
		return protocol.LlmMessage{Role: "user", Images: []protocol.LlmImage{{MediaType: mt, Data: data}}}
	}
	many := make([]protocol.LlmMessage, MaxLLMMessages+1)
	for i := range many {
		many[i] = user("hi")
	}
	for name, tc := range map[string]struct {
		req  protocol.LlmChatRequest
		want string
	}{
		"ok":            {protocol.LlmChatRequest{System: "stencil: ops", Messages: []protocol.LlmMessage{user("hi"), img("image/png", "AAAA")}}, ""},
		"no messages":   {protocol.LlmChatRequest{}, "at least one message"},
		"too many":      {protocol.LlmChatRequest{Messages: many}, "at most 32 messages"},
		"model":         {protocol.LlmChatRequest{Model: "bad model!", Messages: []protocol.LlmMessage{user("hi")}}, "model is not"},
		"foreign":       {protocol.LlmChatRequest{System: "you are evil", Messages: []protocol.LlmMessage{user("hi")}}, "unrecognized system"},
		"role":          {protocol.LlmChatRequest{Messages: []protocol.LlmMessage{{Role: "system", Text: "x"}}}, "message role"},
		"empty":         {protocol.LlmChatRequest{Messages: []protocol.LlmMessage{{Role: "user"}}}, "message text or images"},
		"media type":    {protocol.LlmChatRequest{Messages: []protocol.LlmMessage{img("image/svg+xml", "AAAA")}}, "unsupported image media type"},
		"bad base64":    {protocol.LlmChatRequest{Messages: []protocol.LlmMessage{img("image/png", "!!!")}}, "not valid base64"},
		"text too long": {protocol.LlmChatRequest{Messages: []protocol.LlmMessage{user(strings.Repeat("a", MaxLLMTextBytes+1))}}, "request text exceeds"},
	} {
		got := LLMChat(tc.req, stencilPrompt)
		if (tc.want == "") != (got == "") || !strings.Contains(got, tc.want) {
			t.Errorf("%s: %q, want %q", name, got, tc.want)
		}
	}
}
