package redisbus

// The shared Redis corpus, common/fixtures/redis/ (its _schema.md): the RESP2 frames this client
// writes and reads, and the REDIS_URL forms it takes — the same cases the bot's client walks.

import (
	"bufio"
	"bytes"
	"encoding/json"
	"errors"
	"reflect"
	"runtime"
	"strings"
	"testing"

	"stencil/server/internal/testutil/canon"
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
	canon.Fixture(t, "redis/commands.json", &commands)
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

// corpusWire is a replies.json `wire`: a string, or parts — strings and {repeat, times} runs — joined.
type corpusWire string

func (w *corpusWire) UnmarshalJSON(raw []byte) error {
	var whole string
	if json.Unmarshal(raw, &whole) == nil {
		*w = corpusWire(whole)
		return nil
	}
	var parts []json.RawMessage
	if err := json.Unmarshal(raw, &parts); err != nil {
		return err
	}
	var b strings.Builder
	for _, part := range parts {
		var run struct {
			Repeat string `json:"repeat"`
			Times  int    `json:"times"`
		}
		if json.Unmarshal(part, &whole) == nil {
			b.WriteString(whole)
		} else if err := json.Unmarshal(part, &run); err == nil {
			b.WriteString(strings.Repeat(run.Repeat, run.Times))
		} else {
			return err
		}
	}
	*w = corpusWire(b.String())
	return nil
}

func TestCorpusRepliesDecode(t *testing.T) {
	var replies []struct {
		Name    string          `json:"name"`
		Wire    corpusWire      `json:"wire"`
		Expect  json.RawMessage `json:"expect"`
		Invalid bool            `json:"invalid"`
		PastCap bool            `json:"pastCap"`
	}
	canon.Fixture(t, "redis/replies.json", &replies)
	for _, c := range replies {
		t.Run(c.Name, func(t *testing.T) {
			got, err := readReply(bufio.NewReaderSize(strings.NewReader(string(c.Wire)), maxLineBytes))
			if c.Invalid || c.PastCap {
				if err == nil {
					t.Fatalf("decoded %+v from a refused reply", got)
				}
				if errors.Is(err, errPastCap) != c.PastCap {
					t.Fatalf("refused with %v; past a cap: want %v", err, c.PastCap)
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
	canon.Fixture(t, "redis/urls.json", &cases)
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

// A bulk at its cap fits the reply's byte budget, framed by an array.
func TestABulkAtItsCapFitsTheReplyBudget(t *testing.T) {
	wire := "*1\r\n$" + itoa(maxBulkBytes) + "\r\n" + strings.Repeat("x", maxBulkBytes) + "\r\n"
	got, err := readReply(bufio.NewReaderSize(strings.NewReader(wire), maxLineBytes))
	if err != nil || len(got.elems) != 1 || len(got.elems[0].str) != maxBulkBytes {
		t.Fatalf("a bulk at its cap: %v", err)
	}
}

// A reply's header reserves nothing: its declared length is held only as the bytes arrive.
func TestADeclaredLengthReservesNoMemory(t *testing.T) {
	for name, wire := range map[string]string{
		"bulk":   "$" + itoa(maxBulkBytes) + "\r\nxx",
		"arrays": strings.Repeat("*"+itoa(maxArrayLength)+"\r\n", maxDepth),
	} {
		var before, after runtime.MemStats
		runtime.ReadMemStats(&before)
		_, err := readReply(bufio.NewReaderSize(strings.NewReader(wire), maxLineBytes))
		runtime.ReadMemStats(&after)
		if err == nil {
			t.Errorf("%s: a truncated reply was read", name)
		}
		if grew := after.TotalAlloc - before.TotalAlloc; grew > 1<<20 {
			t.Errorf("%s: %d bytes allocated for a reply of %d bytes on the wire", name, grew, len(wire))
		}
	}
}
