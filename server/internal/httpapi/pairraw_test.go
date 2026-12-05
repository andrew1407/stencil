package httpapi

// A routes.json request whose line net/http refuses — a `%` that is no escape — cannot be built by
// httptest.NewRequest, so it goes over a real listener and is answered as the server answers it.

import (
	"bufio"
	"io"
	"net"
	"net/http"
	"net/http/httptest"
	"net/url"
	"testing"

	"stencil/server/internal/testutil"
)

// pairAnswer is the server's answer to `r`, recorded as ServeHTTP would record it.
func pairAnswer(t *testing.T, h http.Handler, ex testutil.Exchanges, r testutil.CorpusRequest) *httptest.ResponseRecorder {
	t.Helper()
	rec := httptest.NewRecorder()
	if _, err := url.ParseRequestURI(r.Path); err == nil {
		h.ServeHTTP(rec, corpusRequest(t, ex, r))
		return rec
	}
	target := r.Path
	r.Path = "/"
	req := corpusRequest(t, ex, r)
	req.URL = &url.URL{Opaque: target}
	srv := httptest.NewServer(h)
	defer srv.Close()
	conn, err := net.Dial("tcp", srv.Listener.Addr().String())
	if err != nil {
		t.Fatal(err)
	}
	defer conn.Close()
	if err := req.Write(conn); err != nil {
		t.Fatal(err)
	}
	res, err := http.ReadResponse(bufio.NewReader(conn), nil)
	if err != nil {
		t.Fatal(err)
	}
	defer res.Body.Close()
	body, err := io.ReadAll(res.Body)
	if err != nil {
		t.Fatal(err)
	}
	for k, v := range res.Header {
		rec.Header()[k] = v
	}
	rec.WriteHeader(res.StatusCode)
	rec.Body.Write(body)
	return rec
}
