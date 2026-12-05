package hub

// A revocation that lands while a hello's token is being verified is not missed.

import (
	"context"
	"sync"
	"testing"

	"stencil/server/internal/auth"
	"stencil/server/internal/eventbus"
	"stencil/server/internal/protocol"
	"stencil/server/internal/testutil"
)

// gatedResolver holds the first lookup of its token until released, after it has read the session.
type gatedResolver struct {
	*testutil.MemStore
	hash    string
	once    sync.Once
	entered chan struct{}
	release chan struct{}
}

func (g *gatedResolver) ResolveToken(ctx context.Context, hash []byte) (auth.Session, error) {
	sess, err := g.MemStore.ResolveToken(ctx, hash)
	if string(hash) == g.hash {
		g.once.Do(func() {
			close(g.entered)
			<-g.release
		})
	}
	return sess, err
}

func TestARevocationDuringTheHandshakeIsNotMissed(t *testing.T) {
	st := testutil.NewMemStore()
	sess, err := st.CreateSession(context.Background(), auth.HashToken("gated"), "t", 0, 0)
	if err != nil {
		t.Fatal(err)
	}
	g := &gatedResolver{MemStore: st, hash: string(auth.HashToken("gated")),
		entered: make(chan struct{}), release: make(chan struct{})}
	h := New(context.Background(), eventbus.NewInProc(), g)
	t.Cleanup(h.Close)
	c, err := testutil.DialTCP(startTCP(t, h))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { c.Close(0, "") })
	send(t, c, protocol.WSMessage{Type: protocol.WSHello, Token: "gated"})

	<-g.entered
	if err := st.DeleteSession(context.Background(), sess.ID); err != nil {
		t.Fatal(err)
	}
	h.revoke(sess.ID)
	close(g.release)

	if got := readUntil(t, c, protocol.WSError); got.Message != tokenRevokedNotice.Message {
		t.Fatalf("last frame %+v, want the revocation notice", got)
	}
	expectClosed(t, c, "revoked mid-handshake")
	waitFor(t, func() bool { return liveConnCount(h) == 0 })
}
