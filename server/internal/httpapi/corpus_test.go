package httpapi

// The REST half of common/fixtures/server/ walked against the real handlers: each case runs on a fresh API
// over the in-memory store, seeded as the corpus says, and every answer must be the corpus's shape exactly.

import (
	"bytes"
	"context"
	"encoding/hex"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"net/url"
	"testing"

	"stencil/server/internal/auth"
	"stencil/server/internal/eventbus"
	"stencil/server/internal/filestore"
	"stencil/server/internal/protocol"
	"stencil/server/internal/testutil"
	"stencil/server/internal/testutil/canon"
)

// corpusServer is one case's server: its handler and the frames the feed would carry.
type corpusServer struct {
	handler http.Handler
	events  <-chan eventbus.Envelope
}

func newCorpusServer(t *testing.T, ex testutil.Exchanges, c testutil.CorpusCase) corpusServer {
	t.Helper()
	fs, st := quotaStore(t, filestore.Quotas{}), testutil.NewMemStore()
	if _, err := st.CreateSession(context.Background(), auth.HashToken(ex.Token), "corpus", 0, ex.Session.ExpiresAt); err != nil {
		t.Fatal(err)
	}
	for _, s := range ex.Seed {
		st.Seed(seedRecord(t, fs, s))
	}
	bus := eventbus.NewInProc()
	events, stop := bus.Subscribe(eventbus.ChannelEvents)
	t.Cleanup(stop)
	deps := Deps{Projects: st, Sessions: st, Files: fs, Bus: bus, AdminToken: ex.Admin, ProjectsPageSize: c.Server.PageSize}
	if c.Server.LLM == nil || *c.Server.LLM {
		deps.LLM = &testutil.EchoLLM{}
	}
	return corpusServer{handler: New(deps).Handler(), events: events}
}

// seedRecord is a seed entry as the store would hold it: the record, its layout, and its files on disk.
func seedRecord(t *testing.T, fs *filestore.Store, s testutil.CorpusSeed) protocol.ProjectRecord {
	t.Helper()
	var rec protocol.ProjectRecord
	if err := json.Unmarshal(s.Record, &rec); err != nil {
		t.Fatal(err)
	}
	if len(s.Layout) > 0 && string(s.Layout) != "null" {
		rec.Layout = s.Layout
	}
	for kind, f := range s.Files {
		body, err := hex.DecodeString(f.BodyHex)
		if err != nil {
			t.Fatal(err)
		}
		rel, err := fs.PutStreamAs(rec.ID, kind, f.Ext, bytes.NewReader(body), filestore.Charge{})
		if err != nil {
			t.Fatalf("seed %s %s: %v", rec.ID, kind, err)
		}
		switch kind {
		case protocol.KindOriginal:
			rec.OriginalPath = rel
		case protocol.KindResult:
			rec.ResultPath = rel
		}
	}
	return rec
}

func corpusRequest(t *testing.T, ex testutil.Exchanges, r testutil.CorpusRequest) *http.Request {
	t.Helper()
	target := r.Path
	if len(r.Query) > 0 {
		q := url.Values{}
		for k, v := range r.Query {
			q.Set(k, v)
		}
		target += "?" + q.Encode()
	}
	var body []byte
	switch {
	case len(r.JSON) > 0:
		body = r.JSON
	case r.BodyHex != "":
		var err error
		if body, err = hex.DecodeString(r.BodyHex); err != nil {
			t.Fatal(err)
		}
	}
	req := httptest.NewRequest(r.Method, target, bytes.NewReader(body))
	for k, v := range r.Headers {
		req.Header.Set(k, v)
	}
	switch r.Auth {
	case "", "token":
		req.Header.Set("Authorization", "Bearer "+ex.Token)
	case "admin":
		req.Header.Set("Authorization", "Bearer "+ex.Admin)
	case "wrong":
		req.Header.Set("Authorization", "Bearer tok-wrong")
	}
	return req
}

// looseKeys are what a run cannot fix: a mint's token, a create's id and the clock a write stamps.
func looseKeys(r testutil.CorpusRequest) func(string) bool {
	return func(k string) bool {
		switch {
		case r.Path == "/auth/token":
			return k == "token" || k == "expiresAt"
		case r.Method == http.MethodPost && r.Path == "/projects":
			return k == "id" || k == "createdAt" || k == "updatedAt"
		case r.Method != http.MethodGet:
			return k == "updatedAt"
		}
		return false
	}
}

func checkAnswer(t *testing.T, at string, req testutil.CorpusRequest, want testutil.CorpusResponse, rec *httptest.ResponseRecorder) {
	t.Helper()
	if rec.Code != want.Status {
		t.Errorf("%s: status %d, want %d (%s)", at, rec.Code, want.Status, rec.Body.String())
		return
	}
	for k, v := range want.Headers {
		if got := rec.Header().Get(k); got != v {
			t.Errorf("%s: header %s = %q, want %q", at, k, got, v)
		}
	}
	switch {
	case len(want.JSON) > 0:
		for _, d := range testutil.MatchJSON(want.JSON, rec.Body.Bytes(), looseKeys(req)) {
			t.Errorf("%s: %s", at, d)
		}
	case want.BodyHex != "":
		if got := hex.EncodeToString(rec.Body.Bytes()); got != want.BodyHex {
			t.Errorf("%s: body %s, want %s", at, got, want.BodyHex)
		}
	case rec.Body.Len() != 0:
		t.Errorf("%s: want no body, got %q", at, rec.Body.String())
	}
}

// runCorpusCase plays a case's steps in order and answers the feed frames they sent.
func runCorpusCase(t *testing.T, ex testutil.Exchanges, c testutil.CorpusCase) [][]byte {
	t.Helper()
	srv := newCorpusServer(t, ex, c)
	for i, s := range c.Steps {
		rec := httptest.NewRecorder()
		srv.handler.ServeHTTP(rec, corpusRequest(t, ex, s.Request))
		checkAnswer(t, c.Name+" step "+string(rune('1'+i)), s.Request, s.Response, rec)
	}
	var frames [][]byte
	for {
		select {
		case env := <-srv.events:
			frames = append(frames, env.Data)
		default:
			return frames
		}
	}
}

func TestServerCorpusExchanges(t *testing.T) {
	var ex testutil.Exchanges
	canon.Fixture(t, "server/exchanges.json", &ex)
	if len(ex.Cases) < 20 {
		t.Fatalf("the exchange corpus holds %d cases", len(ex.Cases))
	}
	for _, c := range ex.Cases {
		t.Run(c.Name, func(t *testing.T) { runCorpusCase(t, ex, c) })
	}
}

// Each feed event is exactly the frame its exchange case publishes, the only one it publishes.
func TestServerCorpusFeedEvents(t *testing.T) {
	var ex testutil.Exchanges
	var feed testutil.Feed
	canon.Fixture(t, "server/exchanges.json", &ex)
	canon.Fixture(t, "server/feed.json", &feed)
	cases := map[string]testutil.CorpusCase{}
	for _, c := range ex.Cases {
		cases[c.Name] = c
	}
	if len(feed.Events) < 4 {
		t.Fatalf("the feed corpus holds %d events", len(feed.Events))
	}
	for _, ev := range feed.Events {
		t.Run(ev.Name, func(t *testing.T) {
			c, ok := cases[ev.From]
			if !ok {
				t.Fatalf("feed event %s names no exchange case %q", ev.Name, ev.From)
			}
			frames := runCorpusCase(t, ex, c)
			if len(frames) != 1 {
				t.Fatalf("%s sent %d frames, want 1", ev.From, len(frames))
			}
			for _, d := range testutil.MatchJSON(ev.Frame, frames[0], looseKeys(c.Steps[0].Request)) {
				t.Error(d)
			}
		})
	}
}
