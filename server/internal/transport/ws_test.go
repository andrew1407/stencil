// WebSocket adapter: the same Conn contract as TCP, plus the upgrade itself and
// the keepalive that reaps a silent peer.
package transport

import (
	"context"
	"net/http"
	"net/http/httptest"
	"strings"
	"sync"
	"testing"
	"time"

	"github.com/coder/websocket"
)

// wsPair runs an httptest server that upgrades one request, and returns the
// dialled client end plus the accepted server end.
func wsPair(t *testing.T) (client, server Conn) {
	t.Helper()
	return wsPairWith(t, nil)
}

// wsPairWith is wsPair with the client dialled under opts.
func wsPairWith(t *testing.T, opts *websocket.DialOptions) (client, server Conn) {
	t.Helper()
	accepted := make(chan Conn, 1)
	// The handler must not return while the test is using the connection —
	// returning would tear the upgraded conn down — so it parks on `release`.
	release := make(chan struct{})
	srv := httptest.NewServer(http.HandlerFunc(func(rw http.ResponseWriter, req *http.Request) {
		c, err := AcceptWS(rw, req)
		if err != nil {
			close(accepted)
			return
		}
		accepted <- c
		<-release
	}))
	// Cleanups run LIFO, so srv.Close runs last, after the handler is released. Parking on r.Context().Done()
	// would never fire (an upgraded conn is hijacked), leaving srv.Close to wait out its 5s grace period.
	t.Cleanup(srv.Close)
	t.Cleanup(func() { close(release) })

	ctx, cancel := context.WithTimeout(context.Background(), 5*time.Second)
	defer cancel()
	c, err := dialWS(ctx, "ws"+strings.TrimPrefix(srv.URL, "http"), opts)
	if err != nil {
		t.Fatal(err)
	}
	s, ok := <-accepted
	if !ok {
		t.Fatal("upgrade failed")
	}
	// A WebSocket close is a handshake: Close writes its frame and waits for the peer's reply, so closing the
	// two ends one after another burns the first's full 5s timeout. Closing them concurrently returns at once.
	t.Cleanup(func() {
		var wg sync.WaitGroup
		wg.Add(2)
		go func() { defer wg.Done(); c.Close(CloseNormal, "") }()
		go func() { defer wg.Done(); s.Close(CloseNormal, "") }()
		wg.Wait()
	})
	return c, s
}

// Both adapters deliver identical protocol messages, so a desktop (TCP) and a
// browser (WS) client reach the same hub feed.
func TestWSRoundTripsOneMessagePerReadWrite(t *testing.T) {
	client, server := wsPair(t)
	write1(t, client, `{"type":"hello"}`)
	if got := string(read1(t, server)); got != `{"type":"hello"}` {
		t.Errorf("got %q", got)
	}
	write1(t, server, `{"type":"pong"}`)
	if got := string(read1(t, client)); got != `{"type":"pong"}` {
		t.Errorf("got %q", got)
	}
}

// Frames are message-oriented already, but the boundary must survive a burst —
// the hub relies on never seeing two messages fused.
func TestWSPreservesMessageBoundaries(t *testing.T) {
	client, server := wsPair(t)
	for _, m := range []string{`{"n":1}`, `{"n":2}`, `{"n":3}`} {
		write1(t, client, m)
	}
	for _, want := range []string{`{"n":1}`, `{"n":2}`, `{"n":3}`} {
		if got := string(read1(t, server)); got != want {
			t.Errorf("got %q, want %q", got, want)
		}
	}
}

func TestWSReadUnblocksOnContextCancel(t *testing.T) {
	_, server := wsPair(t)
	ctx, cancel := context.WithCancel(context.Background())

	done := make(chan error, 1)
	go func() {
		_, err := server.Read(ctx)
		done <- err
	}()

	time.Sleep(50 * time.Millisecond)
	cancel()

	select {
	case err := <-done:
		if err == nil {
			t.Error("expected a read error on cancellation")
		}
	case <-time.After(3 * time.Second):
		t.Fatal("Read did not unblock on cancellation")
	}
}

func TestWSReadFailsAfterThePeerCloses(t *testing.T) {
	client, server := wsPair(t)

	// A WebSocket close is a handshake, so the peer must be reading for it to
	// complete — start the read first, then close underneath it.
	done := make(chan error, 1)
	go func() {
		ctx, cancel := context.WithTimeout(context.Background(), 5*time.Second)
		defer cancel()
		_, err := server.Read(ctx)
		done <- err
	}()
	time.Sleep(50 * time.Millisecond)

	if err := client.Close(CloseNormal, "bye"); err != nil {
		t.Fatalf("close: %v", err)
	}
	select {
	case err := <-done:
		if err == nil {
			t.Fatal("expected a read error once the peer closed")
		}
	case <-time.After(5 * time.Second):
		t.Fatal("the read did not observe the peer's close")
	}
}

func TestWSRemoteAddrIdentifiesThePeer(t *testing.T) {
	_, server := wsPair(t)
	if addr := server.RemoteAddr(); addr == "" {
		t.Error("RemoteAddr() is empty; it is the only peer identifier in the logs")
	}
}

// The transport-neutral close codes reach a WebSocket peer as the RFC 6455 status they are named for.
func TestWSCloseSendsTheCloseCodeAsItsStatus(t *testing.T) {
	for code, want := range map[int]websocket.StatusCode{
		CloseNormal: websocket.StatusNormalClosure, ClosePolicyViolation: websocket.StatusPolicyViolation,
	} {
		client, server := wsPair(t)
		done := make(chan error, 1)
		go func() {
			ctx, cancel := context.WithTimeout(context.Background(), 5*time.Second)
			defer cancel()
			_, err := client.Read(ctx)
			done <- err
		}()
		if err := server.Close(code, "bye"); err != nil {
			t.Fatalf("close %d: %v", code, err)
		}
		if err := <-done; websocket.CloseStatus(err) != want {
			t.Fatalf("Close(%d) reached the peer as %v, want status %d", code, err, want)
		}
	}
}
