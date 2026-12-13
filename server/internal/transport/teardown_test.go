package transport

// What a connection starts is gone once it closes: a cancelled reader and the WebSocket keepalive both end.

import (
	"context"
	"net/http"
	"net/http/httptest"
	"runtime"
	"strings"
	"testing"
	"time"
)

// settles waits for the goroutine count to fall back to base, failing with both numbers if it does not.
func settles(t *testing.T, base int) {
	t.Helper()
	deadline := time.Now().Add(3 * time.Second)
	for runtime.NumGoroutine() > base {
		if time.Now().After(deadline) {
			t.Fatalf("%d goroutines after teardown, baseline %d", runtime.NumGoroutine(), base)
		}
		time.Sleep(10 * time.Millisecond)
	}
}

func TestATCPTeardownLeavesNoGoroutine(t *testing.T) {
	base := runtime.NumGoroutine()
	client, server := tcpPair(t)
	ctx, cancel := context.WithCancel(context.Background())
	done := make(chan struct{})
	go func() { _, _ = server.Read(ctx); close(done) }()
	time.Sleep(20 * time.Millisecond)
	cancel()
	<-done
	_ = server.Close(CloseNormal, "")
	_ = client.Close(CloseNormal, "")
	settles(t, base)
}

func TestAWebSocketTeardownStopsItsKeepalive(t *testing.T) {
	base := runtime.NumGoroutine()
	srv := httptest.NewServer(http.HandlerFunc(func(rw http.ResponseWriter, req *http.Request) {
		c, err := AcceptWS(rw, req)
		if err == nil {
			_ = c.Close(CloseNormal, "bye")
		}
	}))
	ctx, cancel := context.WithTimeout(context.Background(), 5*time.Second)
	defer cancel()
	c, err := dialWS(ctx, "ws"+strings.TrimPrefix(srv.URL, "http"), nil)
	if err != nil {
		t.Fatal(err)
	}
	_, _ = c.Read(ctx) // the server's close frame
	_ = c.Close(CloseNormal, "")
	srv.Close()
	settles(t, base)
}
