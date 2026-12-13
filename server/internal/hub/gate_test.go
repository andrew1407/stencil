package hub

import (
	"context"
	"strings"
	"sync/atomic"
	"testing"
	"time"

	"stencil/server/internal/auth"
	"stencil/server/internal/clock"
	"stencil/server/internal/eventbus"
	"stencil/server/internal/protocol"
	"stencil/server/internal/testutil"
)

// A hello naming a project is answered with a badRequest error and hung up: no session is served.
func TestHelloNamingAProjectIsRefused(t *testing.T) {
	h := newTestHub(t)
	addr := startTCP(t, h)
	for _, id := range []string{"p_t_a", "../etc"} {
		c, err := testutil.DialTCP(addr)
		if err != nil {
			t.Fatal(err)
		}
		send(t, c, protocol.WSMessage{Type: protocol.WSHello, Token: goodToken, ProjectID: id})
		if got := readUntil(t, c, protocol.WSError); got.Code != protocol.CodeBadRequest || got.Message == "" {
			t.Fatalf("%s: refused with %+v, want %s and a reason", id, got, protocol.CodeBadRequest)
		}
		expectClosed(t, c, id)
		c.Close(0, "")
	}
	waitFor(t, func() bool { return liveConnCount(h) == 0 })
}

// The clientId and name older clients send ride along unread: such a hello is served the feed.
func TestHelloWithClientFieldsIsServed(t *testing.T) {
	h := newTestHub(t)
	c, err := testutil.DialTCP(startTCP(t, h))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { c.Close(0, "") })
	hello := `{"type":"hello","token":"` + goodToken + `","clientId":"desktop-1","name":"` + strings.Repeat("n", 200) + `"}`
	if err := c.Write(context.Background(), []byte(hello)); err != nil {
		t.Fatal(err)
	}
	awaitFeed(t, h, c)
}

// expiringResolver stamps each session it resolves to expire `in` from the lookup, so a hello always
// lands before the expiry however late the machine runs it.
type expiringResolver struct {
	*testutil.MemStore
	in      time.Duration
	expires atomic.Int64 // epoch ms of the last stamp
}

func (r *expiringResolver) ResolveToken(ctx context.Context, hash []byte) (auth.Session, error) {
	sess, err := r.MemStore.ResolveToken(ctx, hash)
	if err == nil {
		sess.ExpiresAt = clock.NowMs() + r.in.Milliseconds()
		r.expires.Store(sess.ExpiresAt)
	}
	return sess, err
}

func newExpiringHub(t *testing.T, token string, in time.Duration) (*Hub, *expiringResolver) {
	t.Helper()
	res := &expiringResolver{MemStore: testutil.NewMemStore(), in: in}
	if _, err := res.CreateSession(context.Background(), auth.HashToken(token), "t", 0, 0); err != nil {
		t.Fatal(err)
	}
	h := New(context.Background(), eventbus.NewInProc(), res)
	t.Cleanup(h.Close)
	return h, res
}

// A connection outlives nothing its token does: at the session's expiry the peer is told why and hung up.
func TestConnectionEndsWhenItsTokenExpires(t *testing.T) {
	h, res := newExpiringHub(t, "short", 200*time.Millisecond)
	c, err := testutil.DialTCP(startTCP(t, h))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { c.Close(0, "") })
	send(t, c, protocol.WSMessage{Type: protocol.WSHello, Token: "short"})
	got := readUntil(t, c, protocol.WSError)
	if got.Code != protocol.CodeUnauthorized || got.Message != tokenExpiredNotice.Message {
		t.Fatalf("last frame %+v, want %s", got, protocol.CodeUnauthorized)
	}
	if now, expires := clock.NowMs(), res.expires.Load(); now < expires {
		t.Fatalf("hung up %d ms before the token expired", expires-now)
	}
	expectClosed(t, c, "token expiry")
	waitFor(t, func() bool { return liveConnCount(h) == 0 })
}

// A token that never expires (ExpiresAt 0) arms nothing.
func TestExpireAtZeroNeverFires(t *testing.T) {
	fired := make(chan struct{}, 1)
	stop := newTestHub(t).expireAt(0, nil, func() { fired <- struct{}{} })
	defer stop()
	select {
	case <-fired:
		t.Fatal("a never-expiring token hung up")
	case <-time.After(50 * time.Millisecond):
	}
}

// A revocation on the bus hangs up that session's live feeds with the reason, and only theirs; a
// revocation of "" hangs up every authenticated one.
func TestARevokedSessionsFeedsAreHungUp(t *testing.T) {
	h := newTestHub(t)
	st := h.resolver.(*testutil.MemStore)
	addr := startTCP(t, h)
	other, err := st.CreateSession(context.Background(), auth.HashToken("other"), "t", 0, 0)
	if err != nil {
		t.Fatal(err)
	}
	mine := joinFeed(t, h, addr)
	c, err := testutil.DialTCP(addr)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { c.Close(0, "") })
	send(t, c, protocol.WSMessage{Type: protocol.WSHello, Token: "other"})
	awaitFeed(t, h, c)

	eventbus.PublishSessionRevoked(context.Background(), h.bus, other.ID)
	if got := readUntil(t, c, protocol.WSError); got.Code != protocol.CodeUnauthorized || got.Message != tokenRevokedNotice.Message {
		t.Fatalf("last frame %+v, want the revocation notice", got)
	}
	expectClosed(t, c, "revoked session")
	awaitFeed(t, h, mine) // another session's feed keeps flowing

	eventbus.PublishSessionRevoked(context.Background(), h.bus, "")
	if got := readUntil(t, mine, protocol.WSError); got.Message != tokenRevokedNotice.Message {
		t.Fatalf("revoke-all: last frame %+v", got)
	}
	waitFor(t, func() bool { return liveConnCount(h) == 0 })
}
