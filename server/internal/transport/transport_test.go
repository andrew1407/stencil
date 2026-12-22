package transport

import (
	"context"
	"net"
	"sync"
	"testing"
	"time"
)

// The hub is written against Conn, so both adapters must behave identically: one message per Read/Write,
// a read limit that starts at the hello cap, and a Read that unblocks on context cancellation.

// hangCap only bounds a wait that hangs when broken; the awaited signal comes in milliseconds.
const hangCap = 10 * time.Second

// tcpPair returns two ends of a live TCP connection, both wrapped as Conn.
func tcpPair(t *testing.T) (client, server Conn) {
	t.Helper()
	return tcpPairWrapping(t, nil)
}

// tcpPairWatched is tcpPair with the server's socket watched (watchedConn) under its Conn.
func tcpPairWatched(t *testing.T) (client, server Conn, watch *watchedConn) {
	t.Helper()
	client, server = tcpPairWrapping(t, func(c net.Conn) net.Conn { watch = newWatchedConn(c); return watch })
	return client, server, watch
}

// tcpPairWrapping is tcpPair with the server's socket passed through wrap (nil: none) before NewTCP.
func tcpPairWrapping(t *testing.T, wrap func(net.Conn) net.Conn) (client, server Conn) {
	t.Helper()
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	defer ln.Close()

	accepted := make(chan net.Conn, 1)
	go func() {
		c, err := ln.Accept()
		if err != nil {
			close(accepted)
			return
		}
		accepted <- c
	}()

	c, err := dialTCP(ln.Addr().String())
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { c.Close(CloseNormal, "") })

	sc, ok := <-accepted
	if !ok {
		t.Fatal("accept failed")
	}
	if wrap != nil {
		sc = wrap(sc)
	}
	s := NewTCP(sc)
	t.Cleanup(func() { s.Close(CloseNormal, "") })
	return c, s
}

// read1 reads one message with a short deadline so a hung test fails fast.
func read1(t *testing.T, c Conn) []byte {
	t.Helper()
	ctx, cancel := context.WithTimeout(context.Background(), 3*time.Second)
	defer cancel()
	data, err := c.Read(ctx)
	if err != nil {
		t.Fatalf("read: %v", err)
	}
	return data
}

func write1(t *testing.T, c Conn, s string) {
	t.Helper()
	if err := c.Write(context.Background(), []byte(s)); err != nil {
		t.Fatalf("write: %v", err)
	}
}

// watchedConn records every read and write deadline set on a conn and counts the Reads and Writes reaching
// it; readEntered and writeEntered close as the first of each does, before it blocks.
type watchedConn struct {
	net.Conn
	readEntered, writeEntered chan struct{}
	mu                        sync.Mutex
	readDeadlines             []time.Time
	writeDeadlines            []time.Time
	reads, writes             int
}

func newWatchedConn(c net.Conn) *watchedConn {
	return &watchedConn{Conn: c, readEntered: make(chan struct{}), writeEntered: make(chan struct{})}
}

func (w *watchedConn) SetReadDeadline(at time.Time) error {
	w.mu.Lock()
	w.readDeadlines = append(w.readDeadlines, at)
	w.mu.Unlock()
	return w.Conn.SetReadDeadline(at)
}

func (w *watchedConn) SetWriteDeadline(at time.Time) error {
	w.mu.Lock()
	w.writeDeadlines = append(w.writeDeadlines, at)
	w.mu.Unlock()
	return w.Conn.SetWriteDeadline(at)
}

func (w *watchedConn) Read(p []byte) (int, error) {
	w.mu.Lock()
	if w.reads++; w.reads == 1 {
		close(w.readEntered)
	}
	w.mu.Unlock()
	return w.Conn.Read(p)
}

func (w *watchedConn) Write(p []byte) (int, error) {
	w.mu.Lock()
	if w.writes++; w.writes == 1 {
		close(w.writeEntered)
	}
	w.mu.Unlock()
	return w.Conn.Write(p)
}

// firstRead is the deadline the first Read armed, before any cancellation poke; zero when none was.
func (w *watchedConn) firstRead() time.Time { return w.deadline(&w.readDeadlines, 0) }

// lastRead is the latest read deadline and how many were set.
func (w *watchedConn) lastRead() (time.Time, int) {
	w.mu.Lock()
	n := len(w.readDeadlines)
	w.mu.Unlock()
	return w.deadline(&w.readDeadlines, n-1), n
}

// firstWrite is the deadline the first Write armed; zero when none was.
func (w *watchedConn) firstWrite() time.Time { return w.deadline(&w.writeDeadlines, 0) }

func (w *watchedConn) writeCount() int {
	w.mu.Lock()
	defer w.mu.Unlock()
	return w.writes
}

func (w *watchedConn) deadline(set *[]time.Time, i int) time.Time {
	w.mu.Lock()
	defer w.mu.Unlock()
	if i < 0 || i >= len(*set) {
		return time.Time{}
	}
	return (*set)[i]
}

// ----- WebSocket adapter -----
