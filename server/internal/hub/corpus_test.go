package hub

// The feed half of common/fixtures/server/feed.json over a real TCP listener: every corpus hello, sent as
// one compact frame, opens the feed, and every notice is the exact frame the hub sends before it hangs up.

import (
	"bytes"
	"context"
	"encoding/json"
	"testing"
	"time"

	"stencil/server/internal/auth"
	"stencil/server/internal/eventbus"
	"stencil/server/internal/testutil"
	"stencil/server/internal/transport"
)

func corpusHub(t *testing.T, feed testutil.Feed) (*Hub, string) {
	t.Helper()
	st := testutil.NewMemStore()
	if _, err := st.CreateSession(context.Background(), auth.HashToken(feed.Token), "corpus", 0, 0); err != nil {
		t.Fatal(err)
	}
	h := New(context.Background(), eventbus.NewInProc(), st)
	t.Cleanup(h.Close)
	return h, startTCP(t, h)
}

func dialHello(t *testing.T, addr string, hello []byte) transport.Conn {
	t.Helper()
	c, err := testutil.DialTCP(addr)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { c.Close(0, "") })
	var frame bytes.Buffer
	if err := json.Compact(&frame, hello); err != nil {
		t.Fatal(err)
	}
	if err := c.Write(context.Background(), frame.Bytes()); err != nil {
		t.Fatal(err)
	}
	return c
}

func expectFrame(t *testing.T, c transport.Conn, want []byte) {
	t.Helper()
	ctx, cancel := context.WithTimeout(context.Background(), 3*time.Second)
	defer cancel()
	raw, err := c.Read(ctx)
	if err != nil {
		t.Fatalf("no notice: %v", err)
	}
	for _, d := range testutil.MatchJSON(want, raw, nil) {
		t.Error(d)
	}
}

func TestServerCorpusHellosOpenTheFeed(t *testing.T) {
	var feed testutil.Feed
	testutil.ReadFixture(t, "server/feed.json", &feed)
	for _, hello := range feed.Hellos {
		t.Run(hello.Name, func(t *testing.T) {
			h, addr := corpusHub(t, feed)
			awaitFeed(t, h, dialHello(t, addr, hello.Frame))
		})
	}
}

// A notice with a hello is the refusal of that hello; one without is the goodbye a live feed gets.
func TestServerCorpusNotices(t *testing.T) {
	var feed testutil.Feed
	testutil.ReadFixture(t, "server/feed.json", &feed)
	if len(feed.Notices) == 0 || len(feed.Hellos) == 0 {
		t.Fatal("feed corpus holds no notices or hellos")
	}
	for _, n := range feed.Notices {
		t.Run(n.Name, func(t *testing.T) {
			h, addr := corpusHub(t, feed)
			if len(n.Hello) > 0 {
				c := dialHello(t, addr, n.Hello)
				expectFrame(t, c, n.Frame)
				expectClosed(t, c, n.Name)
				return
			}
			c := dialHello(t, addr, feed.Hellos[0].Frame)
			awaitFeed(t, h, c)
			h.CloseAll()
			for {
				ctx, cancel := context.WithTimeout(context.Background(), 3*time.Second)
				raw, err := c.Read(ctx)
				cancel()
				if err != nil {
					t.Fatalf("no goodbye: %v", err)
				}
				if len(testutil.MatchJSON(n.Frame, raw, nil)) == 0 {
					return
				}
			}
		})
	}
}
