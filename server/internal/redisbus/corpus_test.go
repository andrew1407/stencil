package redisbus

// The shared Redis corpus, common/fixtures/redis/ (its _schema.md): the RESP2 frames this client
// writes and reads, and the REDIS_URL forms it takes — the same cases the bot's client walks.

import (
	"bufio"
	"bytes"
	"encoding/json"
	"reflect"
	"strings"
	"testing"

	"stencil/server/internal/testutil"
)

// asCorpus renders a reply in the corpus's `expect` shape.
func asCorpus(r reply) any {
	switch r.kind {
	case '+':
		return map[string]any{"simple": r.str}
	case '-':
		return map[string]any{"error": r.str}
	case ':':
		return map[string]any{"int": float64(r.num)}
	case '$':
		if r.null {
			return map[string]any{"bulk": nil}
		}
		return map[string]any{"bulk": r.str}
	}
	if r.null {
		return map[string]any{"array": nil}
	}
	elems := make([]any, 0, len(r.elems))
	for _, e := range r.elems {
		elems = append(elems, asCorpus(e))
	}
	return map[string]any{"array": elems}
}

func TestCorpusCommandsEncode(t *testing.T) {
	var commands []struct {
		Name string   `json:"name"`
		Args []string `json:"args"`
		Wire string   `json:"wire"`
	}
	testutil.ReadFixture(t, "redis/commands.json", &commands)
	for _, c := range commands {
		t.Run(c.Name, func(t *testing.T) {
			var buf bytes.Buffer
			w := bufio.NewWriter(&buf)
			writeCommand(w, c.Args...)
			w.Flush()
			if buf.String() != c.Wire {
				t.Fatalf("wrote %q, want %q", buf.String(), c.Wire)
			}
		})
	}
}

func TestCorpusRepliesDecode(t *testing.T) {
	var replies []struct {
		Name    string          `json:"name"`
		Wire    string          `json:"wire"`
		Expect  json.RawMessage `json:"expect"`
		Invalid bool            `json:"invalid"`
	}
	testutil.ReadFixture(t, "redis/replies.json", &replies)
	for _, c := range replies {
		t.Run(c.Name, func(t *testing.T) {
			got, err := readReply(bufio.NewReader(strings.NewReader(c.Wire)))
			if c.Invalid {
				if err == nil {
					t.Fatalf("decoded %+v from an invalid reply", got)
				}
				return
			}
			if err != nil {
				t.Fatal(err)
			}
			var want any
			if err := json.Unmarshal(c.Expect, &want); err != nil {
				t.Fatal(err)
			}
			if !reflect.DeepEqual(asCorpus(got), want) {
				t.Fatalf("decoded %v, want %v", asCorpus(got), want)
			}
		})
	}
}

func TestCorpusURLs(t *testing.T) {
	var cases []struct {
		Name    string `json:"name"`
		URL     string `json:"url"`
		Invalid bool   `json:"invalid"`
		Expect  struct {
			Host, User, Password string
			Port, DB             int
			TLS                  bool
		} `json:"expect"`
	}
	testutil.ReadFixture(t, "redis/urls.json", &cases)
	for _, c := range cases {
		t.Run(c.Name, func(t *testing.T) {
			ep, err := parseURL(c.URL)
			if c.Invalid {
				if err == nil {
					t.Fatalf("accepted %+v", ep)
				}
				if c.URL != "" && strings.Contains(err.Error(), c.URL) {
					t.Fatalf("the refusal quotes the URL: %v", err)
				}
				return
			}
			if err != nil {
				t.Fatal(err)
			}
			e := c.Expect
			want := endpoint{host: e.Host, port: e.Port, tls: e.TLS, user: e.User, password: e.Password, db: e.DB}
			if ep != want {
				t.Fatalf("read %+v, want %+v", ep, want)
			}
		})
	}
}

func TestRepliesPastTheCapsAreRefused(t *testing.T) {
	deep := strings.Repeat("*1\r\n", maxDepth+1) + ":1\r\n"
	for name, wire := range map[string]string{
		"bulk":  "$" + itoa(maxBulkBytes+1) + "\r\n",
		"array": "*" + itoa(maxArrayLength+1) + "\r\n",
		"depth": deep,
		"line":  "+" + strings.Repeat("x", 70<<10) + "\r\n",
	} {
		if _, err := readReply(bufio.NewReaderSize(strings.NewReader(wire), 64<<10)); err == nil {
			t.Errorf("%s: a reply past the cap was read", name)
		}
	}
}
