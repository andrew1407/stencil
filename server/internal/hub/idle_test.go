package hub

// A feed client only listens: its silence past the TCP idle window is not a hang-up, on either transport.

import (
	"context"
	"errors"
	"net/http/httptest"
	"strings"
	"testing"
	"time"

	"stencil/server/internal/eventbus"
	"stencil/server/internal/protocol"
	"stencil/server/internal/testutil"
	"stencil/server/internal/transport"
)

const shortIdle = 100 * time.Millisecond

func shortenTCPIdle(t *testing.T) {
	transport.Configure(transport.Timeouts{TCPIdle: shortIdle})
	t.Cleanup(func() { transport.Configure(transport.Timeouts{TCPIdle: transport.DefaultTCPIdle}) })
}

func joinWSFeed(t *testing.T, h *Hub) transport.Conn {
	t.Helper()
	srv := httptest.NewServer(h.WSHandler())
	t.Cleanup(srv.Close)
	c, err := testutil.DialWS(context.Background(), "ws"+strings.TrimPrefix(srv.URL, "http"))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { c.Close(0, "") })
	send(t, c, protocol.WSMessage{Type: protocol.WSHello, Token: goodToken})
	awaitFeed(t, h, c)
	return c
}

func TestAnIdleFeedSurvivesTheIdleWindow(t *testing.T) {
	shortenTCPIdle(t)
	for name, join := range map[string]func(*Hub) transport.Conn{
		"tcp": func(h *Hub) transport.Conn { return joinFeed(t, h, startTCP(t, h)) },
		"ws":  func(h *Hub) transport.Conn { return joinWSFeed(t, h) },
	} {
		h := newTestHub(t)
		c := join(h)
		time.Sleep(4 * shortIdle)
		if n := liveConnCount(h); n != 1 {
			t.Fatalf("%s: %d live connections after the idle window, want 1", name, n)
		}
		eventbus.PublishProjectEvent(context.Background(), h.bus, protocol.EventUpdated, protocol.ProjectRecord{ID: "p_t_idle"})
		if got := readEvent(t, c, "p_t_idle"); got.Event != protocol.EventUpdated {
			t.Fatalf("%s: after the idle window got %+v", name, got)
		}
	}
}

// A valid frame that is not a hello ends the handshake with its own error, never a nil one.
func TestANonHelloFirstFrameIsAnError(t *testing.T) {
	h := newTestHub(t)
	peer := &brokenPeer{hello: make(chan []byte, 1)}
	peer.hello <- []byte(`{"type":"error"}`)
	if _, err := h.readHello(context.Background(), peer); !errors.Is(err, errNotHello) {
		t.Fatalf("readHello = %v, want errNotHello", err)
	}
	if peer.closes.Load() == 0 {
		t.Fatal("a non-hello first frame must close the connection")
	}
}
