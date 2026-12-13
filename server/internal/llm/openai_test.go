package llm

// The OpenAI-compatible mapping (llm-contract.md §6): request translation, the
// bearer, the content shape, and finish-reason mapping.

import (
	"context"
	"encoding/base64"
	"encoding/json"
	"runtime"
	"strings"
	"testing"

	"stencil/server/internal/protocol"
)

func TestOpenAIRequestTranslationAndBearer(t *testing.T) {
	mock := &mockDoer{status: 200,
		resp: `{"model":"gpt-x","choices":[{"message":{"content":"ok"},"finish_reason":"stop"}]}`}
	c := providerClient(ProviderOpenAI, "sk-local", mock)

	got, err := c.Chat(context.Background(), turnWithImage)
	if err != nil {
		t.Fatalf("chat: %v", err)
	}
	if mock.req.URL.String() != "http://up.example.test/chat/completions" {
		t.Fatalf("openai path: %s", mock.req.URL.String())
	}
	if mock.req.Header.Get("Authorization") != "Bearer sk-local" {
		t.Fatalf("bearer: %q", mock.req.Header.Get("Authorization"))
	}
	// Images ride as image_url parts carrying a data: URL (§6.2).
	var sent struct {
		Messages []struct {
			Role    string          `json:"role"`
			Content json.RawMessage `json:"content"`
		} `json:"messages"`
	}
	if err := json.Unmarshal(mock.body, &sent); err != nil {
		t.Fatalf("request JSON: %v", err)
	}
	if len(sent.Messages) != 2 || sent.Messages[0].Role != "system" {
		t.Fatalf("system message missing: %+v", sent.Messages)
	}
	if !strings.Contains(string(sent.Messages[1].Content), `"data:image/png;base64,AAAA"`) {
		t.Fatalf("image part: %s", sent.Messages[1].Content)
	}
	if got.Text != "ok" || got.Model != "gpt-x" || got.StopReason != "end_turn" {
		t.Fatalf("response mapping: %+v", got)
	}
}

func TestOpenAIKeyOptionalAndTextOnlyContentIsAString(t *testing.T) {
	mock := &mockDoer{status: 200, resp: `{"choices":[{"message":{"content":"hi"}}]}`}
	c := providerClient(ProviderOpenAI, "", mock) // LM Studio / llama.cpp: no key
	got, err := c.Chat(context.Background(), protocol.LlmChatRequest{
		Messages: []protocol.LlmMessage{{Role: "user", Text: "plain"}}})
	if err != nil {
		t.Fatalf("chat: %v", err)
	}
	if mock.req.Header.Get("Authorization") != "" {
		t.Fatal("no key configured → no Authorization header")
	}
	var sent struct {
		Messages []struct {
			Content json.RawMessage `json:"content"`
		} `json:"messages"`
	}
	_ = json.Unmarshal(mock.body, &sent)
	if len(sent.Messages) != 1 || string(sent.Messages[0].Content) != `"plain"` {
		t.Fatalf("text-only content must be a bare string, got %s", sent.Messages[0].Content)
	}
	// Model falls back to the server default when the upstream echoes none.
	if got.Model != "server-default" {
		t.Fatalf("model fallback: %q", got.Model)
	}
}

func TestOpenAIFinishReasonMapsOntoContractStopReasons(t *testing.T) {
	// §6.3's vocabulary is what clients act on — every provider must speak it.
	for _, tc := range []struct{ finish, want string }{
		{"stop", "end_turn"},
		{"length", "max_tokens"},
		{"content_filter", "refusal"},
	} {
		mock := &mockDoer{status: 200,
			resp: `{"choices":[{"message":{"content":"x"},"finish_reason":"` + tc.finish + `"}]}`}
		got, err := providerClient(ProviderOpenAI, "", mock).Chat(context.Background(), turnWithImage)
		if err != nil {
			t.Fatalf("%s: %v", tc.finish, err)
		}
		if got.StopReason != tc.want {
			t.Fatalf("finish_reason %q → stopReason %q, want %q", tc.finish, got.StopReason, tc.want)
		}
	}
}

func TestOpenAIErrorSurfacesUpstreamMessage(t *testing.T) {
	mock := &mockDoer{status: 400, resp: `{"error":{"message":"invalid model"}}`}
	_, err := providerClient(ProviderOpenAI, "", mock).Chat(context.Background(), turnWithImage)
	if err == nil || !strings.Contains(err.Error(), "invalid model") {
		t.Fatalf("upstream message should surface, got %v", err)
	}
}

// LLM_MAX_TOKENS is a spend control on this wire too: max_tokens is sent, clamped to the cap.
func TestOpenAIClampsMaxTokens(t *testing.T) {
	for _, tc := range []struct{ asked, want int }{{0, 8192}, {100, 100}, {1 << 20, 8192}} {
		mock := &mockDoer{status: 200, resp: `{"choices":[{"message":{"content":"ok"},"finish_reason":"stop"}]}`}
		turn := turnWithImage
		turn.MaxTokens = tc.asked
		if _, err := providerClient(ProviderOpenAI, "", mock).Chat(context.Background(), turn); err != nil {
			t.Fatal(err)
		}
		var sent struct {
			MaxTokens int `json:"max_tokens"`
		}
		_ = json.Unmarshal(mock.body, &sent)
		if sent.MaxTokens != tc.want {
			t.Fatalf("asked %d: max_tokens %d, want %d", tc.asked, sent.MaxTokens, tc.want)
		}
	}
}

// A reply's clip is tens of megabytes, so reading it copies the payload once (the kept picture's data),
// not once per layer of the reply's JSON.
func TestOpenAIReplyCopiesAPictureOnce(t *testing.T) {
	png := base64.StdEncoding.EncodeToString(append([]byte("\x89PNG\r\n\x1a\n"), make([]byte, 3<<20)...))
	raw := []byte(`{"choices":[{"message":{"content":[{"type":"text","text":"a "},` +
		`{"type":"image_url","image_url":{"url":"data:image/png;base64,` + png + `"}}]},"finish_reason":"stop"}]}`)
	var before, after runtime.MemStats
	runtime.ReadMemStats(&before)
	var parsed openAIResponse
	if err := json.Unmarshal(raw, &parsed); err != nil {
		t.Fatal(err)
	}
	message := parsed.Choices[0].Message
	text, pictures := openAIReply(testWires.ReplyImages, message.Content, message.Images)
	runtime.ReadMemStats(&after)
	if text == nil || *text != "a " || len(pictures) != 1 || pictures[0] == nil || pictures[0].Data != png {
		t.Fatalf("read text %v and %d pictures, want the text and the picture whole", text, len(pictures))
	}
	if grew := after.TotalAlloc - before.TotalAlloc; grew > 2*uint64(len(raw)) {
		t.Fatalf("reading a %d-byte reply allocated %d bytes, want under two copies of it", len(raw), grew)
	}
}
