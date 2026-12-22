package transport

// TCP Read deadlines: the context cancel that unwinds a hijacked reader on
// shutdown, the per-call deadline, and the per-read idle window.

import (
	"context"
	"errors"
	"net"
	"os"
	"testing"
	"time"
)

// CloseAll cancels each connection's context to unwind a handler blocked in Read. bufio.Reader has no
// context awareness, so the adapter pokes the read deadline; the caller must still see the ctx error.
func TestTCPReadUnblocksOnContextCancel(t *testing.T) {
	_, server, watch := tcpPairWatched(t)
	ctx, cancel := context.WithCancel(context.Background())

	done := make(chan error, 1)
	go func() {
		_, err := server.Read(ctx)
		done <- err
	}()

	select {
	case <-watch.readEntered: // the Read is in the socket's Read, past every ctx check
	case <-time.After(hangCap):
		t.Fatal("the Read never reached the socket")
	}
	cancel()

	select {
	case err := <-done:
		if !errors.Is(err, context.Canceled) {
			t.Errorf("got %v, want context.Canceled", err)
		}
	case <-time.After(hangCap):
		t.Fatal("Read did not unblock on cancellation")
	}
}

// A context that is already cancelled must not deliver a message.
func TestTCPReadWithAnAlreadyCancelledContext(t *testing.T) {
	client, server := tcpPair(t)
	write1(t, client, `{"type":"ping"}`)
	time.Sleep(50 * time.Millisecond) // the bytes are sitting in the socket

	ctx, cancel := context.WithCancel(context.Background())
	cancel()
	if _, err := server.Read(ctx); !errors.Is(err, context.Canceled) {
		t.Errorf("got %v, want context.Canceled", err)
	}
}

// A per-call deadline is honoured — what bounds the hub's hello timeout. Either context.DeadlineExceeded
// or the raw os.ErrDeadlineExceeded can surface, so the test accepts both rather than pinning the race.
func TestTCPReadHonoursAPerCallDeadline(t *testing.T) {
	_, server, watch := tcpPairWatched(t)
	ctx, cancel := context.WithTimeout(context.Background(), 100*time.Millisecond)
	defer cancel()
	want, _ := ctx.Deadline()

	_, err := server.Read(ctx)
	if err == nil {
		t.Fatal("expected the read to fail at its deadline")
	}
	if !errors.Is(err, context.DeadlineExceeded) && !errors.Is(err, os.ErrDeadlineExceeded) {
		t.Errorf("got %v, want a deadline error", err)
	}
	if at := watch.firstRead(); !at.Equal(want) {
		t.Errorf("the read armed %v, want the call's own deadline %v", at, want)
	}
}

// With no per-call deadline a Read still cannot block forever: a wedged peer is reaped once
// tcpIdleTimeout elapses. The production value is generous, so the test shortens the var.
func TestTCPReadTimesOutAnIdlePeer(t *testing.T) {
	prev := tcpIdleTimeout.get()
	tcpIdleTimeout.set(100 * time.Millisecond)
	t.Cleanup(func() { tcpIdleTimeout.set(prev) })

	client, server, watch := tcpPairWatched(t)
	start := time.Now()
	_, err := server.Read(context.Background())
	end := time.Now()
	if !errors.Is(err, ErrIdle) {
		t.Fatalf("got %v, want ErrIdle", err)
	}
	if at := watch.firstRead(); at.Before(start.Add(100*time.Millisecond)) || at.After(end.Add(100*time.Millisecond)) {
		t.Errorf("the idle read armed %v, want 100ms past its start %v", at, start)
	}
	write1(t, client, `{"type":"ping"}`)
	if got := string(read1(t, server)); got != `{"type":"ping"}` {
		t.Fatalf("after ErrIdle the connection read %q", got)
	}
}

// The idle window is per Read, not per connection: every Read with no deadline of its own arms a fresh
// one, a whole window ahead of the moment it starts.
func TestTCPIdleTimeoutIsPerReadNotPerConnection(t *testing.T) {
	prev := tcpIdleTimeout.get()
	tcpIdleTimeout.set(time.Hour)
	t.Cleanup(func() { tcpIdleTimeout.set(prev) })
	a, b := net.Pipe()
	t.Cleanup(func() { a.Close(); b.Close() })
	watch := newWatchedConn(a)
	server := NewTCP(watch)
	go func() { _, _ = b.Write([]byte("{\"n\":1}\n{\"n\":2}\n")) }()
	for i := 1; i <= 2; i++ {
		start := time.Now()
		if _, err := server.Read(context.Background()); err != nil {
			t.Fatalf("read %d: %v", i, err)
		}
		at, n := watch.lastRead()
		if n != i || at.Before(start.Add(time.Hour)) || at.After(time.Now().Add(time.Hour)) {
			t.Fatalf("read %d armed deadline %d at %v, want one idle window past its own start %v", i, n, at, start)
		}
	}
}

// A closed peer surfaces as a read error, which is how the hub notices a
// disconnect and forgets the connection.
func TestTCPReadFailsAfterThePeerCloses(t *testing.T) {
	client, server := tcpPair(t)
	if err := client.Close(CloseNormal, "bye"); err != nil {
		t.Fatal(err)
	}
	ctx, cancel := context.WithTimeout(context.Background(), 3*time.Second)
	defer cancel()
	if _, err := server.Read(ctx); err == nil {
		t.Fatal("expected a read error once the peer closed")
	} else if ctx.Err() != nil {
		t.Fatalf("read timed out instead of seeing the close: %v", err)
	}
}
