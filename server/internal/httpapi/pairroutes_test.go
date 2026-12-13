package httpapi

// common/fixtures/pair/routes.json walked against the server: a paired host answers the server's own routes
// (contracts/pair §6), so every case that is not about pairing — sharing, guest access, link caps, the pair
// chat — must be answered the same way here. Pair ids are not server-shaped, so each maps to one that is.

import (
	"bytes"
	"encoding/hex"
	"encoding/json"
	"net/http/httptest"
	"net/url"
	"strings"
	"testing"

	"stencil/server/internal/testutil"
	"stencil/server/internal/testutil/canon"
)

// serverRouteCases are the routes.json cases the server answers as a paired host does.
var serverRouteCases = []string{
	"unauthorized", "list", "get", "if-none-match", "get-unknown", "put", "put-stale", "put-patch",
	"put-bad-body", "create", "create-null-field-is-absent", "file-get",
	"file-post-original", "file-post-result", "file-bad-size", "file-bad-ext", "file-chat-and-delete",
	"create-wrong-type", "update-wrong-type", "expires-at-whole-ms", "path-escape-malformed",
}

// pairRequest is a routes.json request: its query is the raw string a guest sends.
type pairRequest struct {
	Method  string            `json:"method"`
	Path    string            `json:"path"`
	Query   string            `json:"query"`
	Auth    string            `json:"auth"`
	Headers map[string]string `json:"headers"`
	JSON    json.RawMessage   `json:"json"`
	BodyHex string            `json:"bodyHex"`
}

type pairRoutes struct {
	Seed  []json.RawMessage `json:"seed"`
	Cases []pairCase        `json:"cases"`
}

type pairCase struct {
	Name  string            `json:"name"`
	Seed  []json.RawMessage `json:"seed"`
	Steps []struct {
		Request *pairRequest            `json:"request"`
		Expect  testutil.CorpusResponse `json:"expect"`
	} `json:"steps"`
}

// pairIDs maps each pair seed id onto a server-shaped one, in JSON string values and the file paths a write names.
var pairIDs = strings.NewReplacer(`"p1"`, `"p_pair1_a"`, `"p2"`, `"p_pair2_a"`, `"p3"`, `"p_pair3_a"`, `"p9"`, `"p_pair9_a"`,
	`"projects/p1/`, `"projects/p_pair1_a/`, `"projects/p2/`, `"projects/p_pair2_a/`, `"projects/p3/`, `"projects/p_pair3_a/`)

func pairPath(p string) string {
	seg := strings.Split(p, "/")
	for i, s := range seg {
		// An escaped id ("p%31") maps escaped, so the server still decodes it.
		if d, err := url.PathUnescape(s); err == nil && len(d) == 2 && d[0] == 'p' && d[1] >= '1' && d[1] <= '9' {
			seg[i] = "p_pair" + s[1:] + "_a"
		}
	}
	return strings.Join(seg, "/")
}

// pairSeed is a routes.json seed in exchanges.json's shape; a project the host never shared is no row here.
func pairSeed(t *testing.T, raw []json.RawMessage) []testutil.CorpusSeed {
	t.Helper()
	var out []testutil.CorpusSeed
	for _, r := range raw {
		var s struct {
			testutil.CorpusSeed
			Shared *bool `json:"shared"`
		}
		if err := json.Unmarshal([]byte(pairIDs.Replace(string(r))), &s); err != nil {
			t.Fatal(err)
		}
		if s.Shared == nil || *s.Shared {
			out = append(out, s.CorpusSeed)
		}
	}
	return out
}

func TestPairRoutesAgainstTheServer(t *testing.T) {
	var routes pairRoutes
	canon.Fixture(t, "pair/routes.json", &routes)
	want := map[string]bool{}
	for _, n := range serverRouteCases {
		want[n] = true
	}
	ex := testutil.Exchanges{Token: "tok-session", Admin: "tok-admin"}
	for _, c := range routes.Cases {
		if !want[c.Name] {
			continue
		}
		delete(want, c.Name)
		t.Run(c.Name, func(t *testing.T) {
			ex := ex
			ex.Seed = pairSeed(t, routes.Seed)
			if c.Seed != nil {
				ex.Seed = pairSeed(t, c.Seed)
			}
			srv := newCorpusServer(t, ex, testutil.CorpusCase{Name: c.Name})
			for i, s := range c.Steps {
				if s.Request == nil {
					t.Fatalf("step %d is no request", i+1)
				}
				p := *s.Request
				r := testutil.CorpusRequest{Method: p.Method, Path: pairPath(p.Path), Auth: p.Auth, Headers: p.Headers,
					JSON: json.RawMessage(pairIDs.Replace(string(p.JSON))), BodyHex: p.BodyHex}
				if p.Query != "" {
					r.Path += "?" + p.Query
				}
				checkPairAnswer(t, i+1, s.Expect, pairAnswer(t, srv.handler, ex, r))
			}
		})
	}
	for n := range want {
		t.Errorf("routes.json has no case %q", n)
	}
}

func checkPairAnswer(t *testing.T, step int, want testutil.CorpusResponse, rec *httptest.ResponseRecorder) {
	t.Helper()
	if rec.Code != want.Status {
		t.Errorf("step %d: status %d, want %d (%s)", step, rec.Code, want.Status, rec.Body.String())
		return
	}
	for k, v := range want.Headers {
		if got := rec.Header().Get(k); got != v {
			t.Errorf("step %d: header %s = %q, want %q", step, k, got, v)
		}
	}
	if want.BodyHex != "" {
		if got := hex.EncodeToString(rec.Body.Bytes()); got != want.BodyHex {
			t.Errorf("step %d: body %s, want %s", step, got, want.BodyHex)
		}
	}
	if len(want.JSON) == 0 {
		return
	}
	var w, g any
	if err := json.Unmarshal([]byte(pairIDs.Replace(string(want.JSON))), &w); err != nil {
		t.Fatal(err)
	}
	if err := json.NewDecoder(bytes.NewReader(rec.Body.Bytes())).Decode(&g); err != nil {
		t.Errorf("step %d: body is no JSON: %q", step, rec.Body.String())
		return
	}
	for _, d := range matchPartial("$", w, g) {
		t.Errorf("step %d: %s", step, d)
	}
}
