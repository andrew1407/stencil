package hub

// The hello handshake and the guards around it: a connection that skips hello, stalls, oversteps the
// hello cap or exceeds its address's share of connections is refused without touching the others.

import (
	"context"
	"strings"
	"testing"
	"time"

	"stencil/server/internal/eventbus"
	"stencil/server/internal/protocol"
	"stencil/server/internal/testutil"
	"stencil/server/internal/transport"
)

// heldSlots is how many connections the hub's caps count as live.
func heldSlots(h *Hub) int {
	h.perIP.mu.Lock()
	defer h.perIP.mu.Unlock()
	return h.perIP.n
}

// Every way a handshake is refused ends in a hang-up that gives the address its slot back: the one
// connection the cap allows is admitted again afterwards.
func TestEveryRefusedHandshakeHangsUpAndFreesItsSlot(t *testing.T) {
	oversized := `{"type":"hello","token":"` + goodToken + `","name":"` + strings.Repeat("a", transport.MaxHelloBytes) + `"}`
	for _, tc := range []struct {
		name, frame, code string
		helloTimeout      time.Duration
	}{
		{name: "a first frame that is no hello", frame: `{"type":"error"}`},
		{name: "a first frame that is not JSON", frame: `not json at all {{{`},
		{name: "an unknown token", frame: `{"type":"hello","token":"bad"}`, code: protocol.CodeUnauthorized},
		{name: "a hello naming a project", frame: `{"type":"hello","token":"` + goodToken + `","projectId":"p_t_a"}`, code: protocol.CodeBadRequest},
		{name: "a hello past the hello cap", frame: oversized},
		{name: "no hello within the timeout", helloTimeout: 150 * time.Millisecond},
	} {
		t.Run(tc.name, func(t *testing.T) {
			h := newTestHub(t, WithMaxConnsPerIP(1), WithTuning(Tuning{HelloTimeout: tc.helloTimeout}))
			addr := startTCP(t, h)
			c, err := testutil.DialTCP(addr)
			if err != nil {
				t.Fatal(err)
			}
			t.Cleanup(func() { c.Close(0, "") })
			if tc.frame != "" {
				_ = c.Write(context.Background(), []byte(tc.frame)) // the oversized one may be cut off mid-write
			}
			if tc.code != "" {
				if got := readUntil(t, c, protocol.WSError); got.Code != tc.code {
					t.Fatalf("refused with %+v, want %s", got, tc.code)
				}
			}
			expectClosed(t, c, tc.name)
			waitFor(t, func() bool { return heldSlots(h) == 0 && liveConnCount(h) == 0 })
			joinFeed(t, h, addr)
		})
	}
}

// A non-JSON frame on the feed is ignored, not fatal: the feed keeps delivering to that peer.
func TestMalformedFrameDoesNotDropFeed(t *testing.T) {
	h := newTestHub(t)
	c := joinFeed(t, h, startTCP(t, h))
	if err := c.Write(context.Background(), []byte("not json at all {{{")); err != nil {
		t.Fatalf("write garbage: %v", err)
	}
	eventbus.PublishProjectEvent(context.Background(), h.bus, protocol.EventUpdated, protocol.ProjectRecord{ID: "p_t_a"})
	readEvent(t, c, "p_t_a")
}

// After the hello a feed connection still reads under the hello cap: a frame within it is discarded and the
// feed goes on, one past it ends the connection.
func TestFeedKeepsTheHelloCapAfterTheHello(t *testing.T) {
	h := newTestHub(t)
	c := joinFeed(t, h, startTCP(t, h))
	if err := c.Write(context.Background(), []byte(strings.Repeat("x", transport.MaxHelloBytes))); err != nil {
		t.Fatalf("write: %v", err)
	}
	eventbus.PublishProjectEvent(context.Background(), h.bus, protocol.EventUpdated, protocol.ProjectRecord{ID: "p_t_a"})
	readEvent(t, c, "p_t_a")
	if err := c.Write(context.Background(), []byte(strings.Repeat("x", transport.MaxHelloBytes+1024))); err != nil {
		t.Fatalf("write: %v", err)
	}
	expectClosed(t, c, "a frame past the hello cap")
}

// The per-IP cap refuses the connection past it with rateLimited, before any hello is read, and a closed
// connection gives its slot back.
func TestPerIPConnectionCapRefusesTheExtraAndReleasesOnClose(t *testing.T) {
	h := newTestHub(t, WithMaxConnsPerIP(2))
	addr := startTCP(t, h)
	a := joinFeed(t, h, addr)
	joinFeed(t, h, addr)

	extra, err := testutil.DialTCP(addr)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { extra.Close(0, "") })
	if got := readUntil(t, extra, protocol.WSError); got.Code != protocol.CodeRateLimited {
		t.Fatalf("the third connection got %+v, want %s", got, protocol.CodeRateLimited)
	}
	expectClosed(t, extra, "over the per-IP cap")

	a.Close(0, "bye")
	waitFor(t, func() bool { return liveConnCount(h) == 2 })
	joinFeed(t, h, addr) // the freed slot admits a new connection
}

// A hub built without WithMaxConnsPerIP keeps the default cap; WithMaxConnsPerIP(0) lifts it.
func TestPerIPCapTuning(t *testing.T) {
	if got := newTestHub(t).perIP.cap; got != defaultMaxConnsPerIP {
		t.Fatalf("default cap %d, want %d", got, defaultMaxConnsPerIP)
	}
	if h := newTestHub(t, WithMaxConnsPerIP(0)); h.perIP.take("ip") != nil || h.perIP.take("ip") != nil || h.perIP.cap != 0 {
		t.Fatalf("a zero cap should lift it, got %d", h.perIP.cap)
	}
}
