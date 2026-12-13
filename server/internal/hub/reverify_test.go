package hub

// A revocation whose bus publish is lost still reaches the live connection, through the re-verify; a store
// that cannot answer hangs nobody up.

import (
	"bytes"
	"context"
	"errors"
	"reflect"
	"sync/atomic"
	"testing"
	"time"

	"stencil/server/internal/auth"
	"stencil/server/internal/eventbus"
	"stencil/server/internal/protocol"
	"stencil/server/internal/testutil"
)

// droppingBus loses every session-revoked publish, as a full subscriber or a failed Redis publish does.
type droppingBus struct {
	eventbus.Bus
	dropped atomic.Int32
}

func (b *droppingBus) Publish(ctx context.Context, channel string, env eventbus.Envelope) error {
	if env.Type == eventbus.TypeSessionRevoked {
		b.dropped.Add(1)
		return errors.New("publish lost")
	}
	return b.Bus.Publish(ctx, channel, env)
}

// outageResolver answers every lookup with a store error once failing is set.
type outageResolver struct {
	*testutil.MemStore
	failing atomic.Bool
}

func (f *outageResolver) ResolveToken(ctx context.Context, hash []byte) (auth.Session, error) {
	if f.failing.Load() {
		return auth.Session{}, errors.New("store down")
	}
	return f.MemStore.ResolveToken(ctx, hash)
}

func fastReverify() Option { return WithTuning(Tuning{ReverifyEvery: 20 * time.Millisecond}) }

func TestARevocationWhosePublishIsDroppedStillHangsUp(t *testing.T) {
	st := testutil.NewMemStore()
	sess, err := st.CreateSession(context.Background(), auth.HashToken(goodToken), "t", 0, 0)
	if err != nil {
		t.Fatal(err)
	}
	bus := &droppingBus{Bus: eventbus.NewInProc()}
	h := New(context.Background(), bus, st, fastReverify())
	t.Cleanup(h.Close)
	c := joinFeed(t, h, startTCP(t, h))

	if err := st.DeleteSession(context.Background(), sess.ID); err != nil {
		t.Fatal(err)
	}
	eventbus.PublishSessionRevoked(context.Background(), bus, sess.ID)
	if bus.dropped.Load() != 1 {
		t.Fatal("the revocation publish was not the dropped one")
	}

	if got := readUntil(t, c, protocol.WSError); got.Message != tokenRevokedNotice.Message {
		t.Fatalf("last frame %+v, want the revocation notice", got)
	}
	expectClosed(t, c, "revoked with its publish dropped")
	waitFor(t, func() bool { return liveConnCount(h) == 0 })
}

func TestAStoreOutageDuringTheReverifyKeepsTheFeed(t *testing.T) {
	st := &outageResolver{MemStore: testutil.NewMemStore()}
	if _, err := st.CreateSession(context.Background(), auth.HashToken(goodToken), "t", 0, 0); err != nil {
		t.Fatal(err)
	}
	h := New(context.Background(), eventbus.NewInProc(), st, fastReverify())
	t.Cleanup(h.Close)
	c := joinFeed(t, h, startTCP(t, h))

	st.failing.Store(true)
	time.Sleep(100 * time.Millisecond) // several ticks, each lookup failing
	awaitFeed(t, h, c)
	if liveConnCount(h) != 1 {
		t.Fatalf("%d live connections after a store outage, want 1", liveConnCount(h))
	}
}

func TestTheReverifyChecksABoundedBatchOldestFirst(t *testing.T) {
	h := newTestHub(t)
	h.tune.ReverifyBatch = 2
	old := time.Now().Add(-time.Hour)
	h.mu.Lock()
	for i, id := range []string{"s_new", "s_old", "s_mid", "s_old"} {
		checked := old.Add(time.Duration(i) * time.Minute)
		if id == "s_new" {
			checked = time.Now()
		}
		h.conns[&connReg{session: id, tokenHash: []byte(id), checked: checked}] = struct{}{}
	}
	h.conns[&connReg{}] = struct{}{} // still in its handshake: nothing to verify
	h.mu.Unlock()

	due := h.dueSessions(time.Now().UnixMilli())
	if len(due) != 2 || due[0].id != "s_old" || due[1].id != "s_mid" {
		t.Fatalf("due %+v, want s_old then s_mid", due)
	}
}

// The batch grows past ReverifyBatch only when a pass at that size would outlast ReverifyPass.
func TestTheReverifyBatchGrowsToEndAPassWithinItsBound(t *testing.T) {
	tune := Tuning{ReverifyEvery: 30 * time.Second, ReverifyBatch: 64, ReverifyPass: 10 * time.Minute}
	for _, tc := range []struct{ live, want int }{{0, 64}, {1280, 64}, {1281, 65}, {10000, 500}} {
		if got := reverifyBatch(tune, tc.live); got != tc.want {
			t.Errorf("%d live sessions: batch %d, want %d", tc.live, got, tc.want)
		}
	}
	tune.ReverifyPass = time.Second // shorter than one tick: every session, every tick
	if got := reverifyBatch(tune, 10000); got != 10000 {
		t.Errorf("a pass bound under one tick: batch %d, want every session", got)
	}
}

// A live connection keeps the hash of its token for the re-verify, never the token.
func TestALiveConnectionKeepsNoRawToken(t *testing.T) {
	h := newTestHub(t)
	joinFeed(t, h, startTCP(t, h))
	h.mu.Lock()
	defer h.mu.Unlock()
	for reg := range h.conns {
		if !bytes.Equal(reg.tokenHash, auth.HashToken(goodToken)) {
			t.Fatalf("the connection holds hash %x, want its token's", reg.tokenHash)
		}
		fields := reflect.ValueOf(*reg)
		for i := range fields.NumField() {
			if f := fields.Field(i); f.Kind() == reflect.String && f.String() == goodToken {
				t.Fatalf("connReg.%s holds the raw token", fields.Type().Field(i).Name)
			}
		}
	}
}
