package llm

// Walkers over the shared common/fixtures/llm corpora: the sanitizer vectors and the provider wire vectors.
// The server is a proxy, so a wire case is judged on the request it sends and the reply or status it reads.

import (
	"encoding/json"
	"errors"
	"net/http"
	"reflect"
	"regexp"
	"strings"
	"testing"
	"unicode/utf8"

	"stencil/server/internal/protocol"
	"stencil/server/internal/testutil/canon"
)

func readCorpus(t *testing.T, rel string, into any) {
	t.Helper()
	canon.Fixture(t, "llm/"+rel, into)
}

var (
	urlRun   = regexp.MustCompile(`https?://`)
	tokenRun = regexp.MustCompile(`[A-Za-z0-9_\-]{24,}`)
)

func TestSanitizerFixtures(t *testing.T) {
	var cases []struct {
		Name   string  `json:"name"`
		Input  *string `json:"input"`
		Expect string  `json:"expect"`
	}
	readCorpus(t, "sanitizer/cases.json", &cases)
	if len(cases) == 0 {
		t.Fatal("empty sanitizer corpus")
	}
	for _, c := range cases {
		in := ""
		if c.Input != nil {
			in = *c.Input
		}
		got := sanitizeUpstreamText(in, "")
		if strings.HasPrefix(c.Name, "DIVERGENCE(") && strings.Contains(c.Name[:strings.Index(c.Name, ")")], "server") {
			if urlRun.MatchString(got) || tokenRun.MatchString(got) || utf8.RuneCountInString(got) > 200 {
				t.Errorf("%s: %q breaks the invariant", c.Name, got)
			}
			continue
		}
		if got != c.Expect {
			t.Errorf("%s:\n got %q\nwant %q", c.Name, got, c.Expect)
		}
	}
}

type wireCase struct {
	Name     string `json:"name"`
	Provider string `json:"provider"`
	Settings struct {
		BaseURL, Model, APIKey string
	} `json:"settings"`
	UnsetBaseURL bool `json:"unsetBaseUrl"`
	Chat         struct {
		System   string                `json:"system"`
		Messages []protocol.LlmMessage `json:"messages"`
	} `json:"chat"`
	ExpectURL           string            `json:"expectUrl"`
	ExpectAuthorization *string           `json:"expectAuthorization"`
	ExpectHeaders       map[string]string `json:"expectHeaders"`
	ExpectNoRequest     bool              `json:"expectNoRequest"`
	ExpectBody          map[string]any    `json:"expectBody"`
	Response            json.RawMessage   `json:"response"`
	ErrorResponse       *struct {
		Status int             `json:"status"`
		Body   json.RawMessage `json:"body"`
	} `json:"errorResponse"`
	ExpectReply *string `json:"expectReply"`
	ExpectError *struct {
		Kind string `json:"kind"`
	} `json:"expectError"`
}

// wireProvider maps the corpus's provider names onto the proxy's; "server" is a client-only wire.
var wireProvider = map[string]string{"anthropic": ProviderAnthropic, "ollama": ProviderOllama, "openai": ProviderOpenAI}

func TestProviderWireFixtures(t *testing.T) {
	walked := 0
	for _, file := range []string{"anthropic.json", "ollama.json", "openai.json", "httpErrors.json"} {
		var cases []wireCase
		readCorpus(t, "providerWire/"+file, &cases)
		for _, c := range cases {
			provider, ok := wireProvider[c.Provider]
			if !ok || c.ExpectNoRequest { // the session-key gate is a client's, not the proxy's
				continue
			}
			walkWireCase(t, provider, c)
			walked++
		}
	}
	if walked == 0 {
		t.Fatal("no provider wire case was walked")
	}
}

func walkWireCase(t *testing.T, provider string, c wireCase) {
	t.Helper()
	mock := &mockDoer{status: 200, resp: string(c.Response)}
	if c.ErrorResponse != nil {
		mock.status, mock.resp = c.ErrorResponse.Status, string(c.ErrorResponse.Body)
		var s string
		if json.Unmarshal(c.ErrorResponse.Body, &s) == nil {
			mock.resp = s // a string body is a non-JSON payload
		}
	}
	model := c.Settings.Model
	if model == "" && provider == ProviderAnthropic {
		model = "claude-opus-5" // serverDefaults.model, what LLM_MODEL defaults to
	}
	base := c.Settings.BaseURL
	if c.UnsetBaseURL { // LLM_BASE_URL unset: the provider's defaultBaseUrl
		base = testWires.BaseURL(provider)
	}
	cl := &Client{provider: provider, base: base, key: c.Settings.APIKey, model: model,
		maxTokens: 32768, wires: testWires, http: mock}
	reply, err := cl.Chat(t.Context(), protocol.LlmChatRequest{System: c.Chat.System, Messages: c.Chat.Messages})

	if mock.req.Method != http.MethodPost || mock.req.Header.Get("Content-Type") != "application/json" {
		t.Errorf("%s: %s with Content-Type %q, want a JSON POST", c.Name, mock.req.Method, mock.req.Header.Get("Content-Type"))
	}
	if got := mock.req.URL.String(); got != c.ExpectURL {
		t.Errorf("%s: url %q, want %q", c.Name, got, c.ExpectURL)
	}
	if got, want := mock.req.Header.Get("Authorization"), c.ExpectAuthorization; (want == nil && got != "") || (want != nil && got != *want) {
		t.Errorf("%s: Authorization %q, want %v", c.Name, got, want)
	}
	for k, v := range c.ExpectHeaders {
		if got := mock.req.Header.Get(k); got != v {
			t.Errorf("%s: header %s = %q, want %q", c.Name, k, got, v)
		}
	}
	var body map[string]any
	if err := json.Unmarshal(mock.body, &body); err != nil {
		t.Fatalf("%s: request body: %v", c.Name, err)
	}
	// The proxy always sends its LLM_MAX_TOKENS cap; the browser client sends none on these wires.
	if provider != ProviderAnthropic {
		delete(body, "options")
		delete(body, "max_tokens")
	}
	if !reflect.DeepEqual(body, c.ExpectBody) {
		t.Errorf("%s: body\n got %v\nwant %v", c.Name, body, c.ExpectBody)
	}
	checkWireOutcome(t, c, reply, err)
}

// checkWireOutcome judges what the proxy read back: a reply's text, a failure's upstream status, and the
// stop reason a client turns into its truncation or refusal error.
func checkWireOutcome(t *testing.T, c wireCase, reply protocol.LlmChatResponse, err error) {
	t.Helper()
	if c.ErrorResponse != nil {
		var up *UpstreamError
		if !errors.As(err, &up) || up.Status != c.ErrorResponse.Status {
			t.Errorf("%s: err %v, want an upstream error with status %d", c.Name, err, c.ErrorResponse.Status)
			return
		}
		if key := c.Settings.APIKey; key != "" && (containsSecretFragment(up.ClientMessage(), key) ||
			len(key) >= secretFragment && strings.Contains(up.ClientMessage(), key)) {
			t.Errorf("%s: the client message echoes the key", c.Name)
		}
		return
	}
	if c.ExpectReply != nil && (err != nil || reply.Text != *c.ExpectReply) {
		t.Errorf("%s: reply %q (%v), want %q", c.Name, reply.Text, err, *c.ExpectReply)
	}
	if c.ExpectError == nil {
		return
	}
	switch c.ExpectError.Kind {
	case "truncated":
		if reply.StopReason != "max_tokens" {
			t.Errorf("%s: stopReason %q, want max_tokens", c.Name, reply.StopReason)
		}
	case "refusal":
		if reply.StopReason != "refusal" {
			t.Errorf("%s: stopReason %q, want refusal", c.Name, reply.StopReason)
		}
	}
}
