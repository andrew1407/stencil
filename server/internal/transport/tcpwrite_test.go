package transport

import (
	"context"
	"errors"
	"net"
	"os"
	"testing"
	"time"
)

// A peer that stops reading cannot pin its writer: with no deadline of the caller's, a frame's write
// gives up after tcpWriteTimeout (a net.Pipe has no buffer, so an unread write blocks at once).
func TestTCPWriteGivesUpOnAPeerThatStopsReading(t *testing.T) {
	prev := tcpWriteTimeout.get()
	tcpWriteTimeout.set(100 * time.Millisecond)
	t.Cleanup(func() { tcpWriteTimeout.set(prev) })
	a, b := net.Pipe()
	t.Cleanup(func() { a.Close(); b.Close() })
	w := newWatchedConn(a)

	start := time.Now()
	err := NewTCP(w).Write(context.Background(), []byte(`{"type":"pong"}`))
	end := time.Now()
	if !errors.Is(err, os.ErrDeadlineExceeded) {
		t.Fatalf("a write nobody reads must fail at its deadline, got %v", err)
	}
	if at := w.firstWrite(); at.Before(start.Add(100*time.Millisecond)) || at.After(end.Add(100*time.Millisecond)) {
		t.Fatalf("the write armed %v, want 100ms past its start %v", at, start)
	}
}

// Configure sets the timeouts later connections use; a zero field leaves one alone.
func TestConfigureAppliesNonZeroTimeouts(t *testing.T) {
	vars := [4]*durVar{wsPingInterval, wsPongTimeout, tcpIdleTimeout, tcpWriteTimeout}
	var prev [4]time.Duration
	for i, v := range vars {
		prev[i] = v.get()
	}
	t.Cleanup(func() {
		for i, v := range vars {
			v.set(prev[i])
		}
	})
	Configure(Timeouts{WSPing: 7 * time.Second, TCPWrite: 9 * time.Second})
	if wsPingInterval.get() != 7*time.Second || tcpWriteTimeout.get() != 9*time.Second {
		t.Fatalf("set fields: ping %v write %v", wsPingInterval.get(), tcpWriteTimeout.get())
	}
	if wsPongTimeout.get() != prev[1] || tcpIdleTimeout.get() != prev[2] {
		t.Fatal("a zero field moved its timeout")
	}
}

// A notice behind a frame stuck on a peer that never reads gives up at its own deadline, not the frame's.
func TestTCPWriteWaitingForTheLockHonoursItsContext(t *testing.T) {
	prev := tcpWriteTimeout.get()
	tcpWriteTimeout.set(time.Hour)
	t.Cleanup(func() { tcpWriteTimeout.set(prev) })
	a, b := net.Pipe()
	t.Cleanup(func() { a.Close(); b.Close() })
	w := newWatchedConn(a)
	c := NewTCP(w)
	stuck := make(chan struct{})
	go func() {
		defer close(stuck)
		_ = c.Write(context.Background(), []byte(`{"type":"edit"}`)) // holds the lock for tcpWriteTimeout
	}()
	select {
	case <-w.writeEntered:
	case <-time.After(hangCap):
		t.Fatal("the stuck frame never reached the socket")
	}

	ctx, cancel := context.WithTimeout(context.Background(), 100*time.Millisecond)
	defer cancel()
	if err := c.Write(ctx, []byte(`{"type":"error"}`)); !errors.Is(err, context.DeadlineExceeded) {
		t.Fatalf("a notice behind a stuck write must fail at its own deadline, got %v", err)
	}
	if n := w.writeCount(); n != 1 {
		t.Fatalf("the notice reached the socket (%d writes) instead of giving up on the lock", n)
	}
	select {
	case <-stuck:
		t.Fatal("the stuck frame should still be blocked on the silent peer")
	default:
	}
}
