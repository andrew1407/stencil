package redisbus

// The publish pool's redial against the fake: a publish an idle connection lost is sent once more and no
// more, a timed-out one is not sent again, and a connection that answered garbage is closed, never pooled.

import (
	"bufio"
	"context"
	"errors"
	"fmt"
	"net"
	"os"
	"sync/atomic"
	"testing"
	"time"
)

// publishPool opens a bus on the fake and returns its pool, holding the one idle connection New's PING left.
func publishPool(t *testing.T, f *fakeRedis, opts Options) *pool {
	t.Helper()
	b, err := NewWithOptions(context.Background(), f.url(""), opts)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { b.Close() })
	p := b.(*redisBus).publish
	if len(p.idle) != 1 {
		t.Fatalf("%d idle connections after New, want its PING's one", len(p.idle))
	}
	return p
}

func expectEmptied(t *testing.T, f *fakeRedis, p *pool) {
	t.Helper()
	if len(p.idle) != 0 || len(p.slots) != 0 {
		t.Fatalf("%d idle connections and %d slots held, want the failed connection gone from both", len(p.idle), len(p.slots))
	}
	live := func() int { n, _ := f.open(); return n }
	eventually(t, 3*time.Second, func() bool { return live() == 0 },
		func() string { return fmt.Sprintf("%d connections still open at the fake", live()) })
}

func TestAPublishAnIdleConnectionLostReachesRedisExactlyOnce(t *testing.T) {
	f := startFake(t, "")
	p := publishPool(t, f, Options{})
	f.dropAll()
	if _, err := p.do(context.Background(), "PUBLISH", "c", "{}"); err != nil {
		t.Fatalf("the publish after the restart: %v", err)
	}
	if sent := f.sent("PUBLISH"); len(sent) != 1 {
		t.Fatalf("Redis saw %d publishes for one call: %v", len(sent), sent)
	}
	if len(p.idle) != 1 || len(p.slots) != 1 {
		t.Fatalf("%d idle and %d slots after the redial, want the one connection back", len(p.idle), len(p.slots))
	}
}

// A publish that timed out may still land, so it is not sent a second time on a fresh connection.
func TestATimedOutPublishIsNotRetried(t *testing.T) {
	f := startFake(t, "")
	p := publishPool(t, f, Options{IOTimeout: 100 * time.Millisecond})
	f.answerPublishWith("")
	if _, err := p.do(context.Background(), "PUBLISH", "c", "{}"); !errors.Is(err, os.ErrDeadlineExceeded) {
		t.Fatalf("an unanswered publish = %v, want its I/O deadline", err)
	}
	if sent := f.sent("PUBLISH"); len(sent) != 1 {
		t.Fatalf("Redis saw %d publishes for one timed-out call: %v", len(sent), sent)
	}
	expectEmptied(t, f, p)
}

func TestAConnectionThatAnsweredGarbageIsClosedNotPooled(t *testing.T) {
	f := startFake(t, "")
	p := publishPool(t, f, Options{})
	f.answerPublishWith("?not RESP\r\n")
	if _, err := p.do(context.Background(), "PUBLISH", "c", "{}"); !errors.Is(err, errProtocol) {
		t.Fatalf("a garbage reply = %v, want errProtocol", err)
	}
	expectEmptied(t, f, p)
}

// pokedConn cancels the command's context as its reply arrives and is slow to take the deadline poke
// that cancellation makes, recording when the poke has landed.
type pokedConn struct {
	net.Conn
	cancel    context.CancelFunc
	deadlines atomic.Int32
	landed    atomic.Bool
}

func (p *pokedConn) Read(b []byte) (int, error) {
	n, err := p.Conn.Read(b)
	p.cancel()
	return n, err
}

func (p *pokedConn) SetDeadline(at time.Time) error {
	if p.deadlines.Add(1) == 1 {
		return p.Conn.SetDeadline(at) // the command's own
	}
	time.Sleep(50 * time.Millisecond)
	defer p.landed.Store(true)
	return p.Conn.SetDeadline(at)
}

// A cancellation that races a reply cannot leave its deadline poke to land on the connection's next
// command: do returns only once the poke is in.
func TestACancellationsDeadlinePokeLandsBeforeDoReturns(t *testing.T) {
	near, far := net.Pipe()
	t.Cleanup(func() { near.Close(); far.Close() })
	go func() {
		if _, err := readReply(bufio.NewReader(far)); err == nil {
			_, _ = far.Write([]byte("+PONG\r\n"))
		}
	}()
	ctx, cancel := context.WithCancel(context.Background())
	nc := &pokedConn{Conn: near, cancel: cancel}
	c := &conn{nc: nc, r: bufio.NewReader(nc), w: bufio.NewWriter(nc), ioTimeout: 3 * time.Second}
	if r, err := c.do(ctx, "PING"); err != nil || r.str != "PONG" {
		t.Fatalf("do = %+v, %v; want the reply that beat the cancellation", r, err)
	}
	if !nc.landed.Load() {
		t.Fatal("do returned with the cancellation's deadline poke still pending")
	}
}
