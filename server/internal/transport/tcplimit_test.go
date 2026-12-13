package transport

// The read limit on both adapters: MaxHelloBytes until SetReadLimit, a frame at a cap read whole and the
// one past it refused, and a final unterminated TCP line delivered at EOF under the same limit.

import (
	"bytes"
	"context"
	"errors"
	"testing"
	"time"
)

func TestReadLimitHoldsOnBothTransports(t *testing.T) {
	pairs := map[string]func(*testing.T) (Conn, Conn){"tcp": tcpPair, "ws": wsPair}
	for _, tc := range []struct {
		name   string
		raised bool
		size   int
		fits   bool
	}{
		{"a frame at the hello cap", false, MaxHelloBytes, true},
		{"a frame past the hello cap", false, MaxHelloBytes + 1, false},
		{"that frame once the limit is raised", true, MaxHelloBytes + 1, true},
		{"a frame at the raised limit", true, int(MaxMessageBytes), true},
		{"a frame past the raised limit", true, int(MaxMessageBytes) + 1, false},
	} {
		for transport, pair := range pairs {
			t.Run(transport+": "+tc.name, func(t *testing.T) {
				client, server := pair(t)
				if tc.raised {
					server.SetReadLimit(MaxMessageBytes)
				}
				frame := bytes.Repeat([]byte("a"), tc.size)
				go func() { _ = client.Write(context.Background(), frame) }() // a refused frame is never read whole
				ctx, cancel := context.WithTimeout(context.Background(), 10*time.Second)
				defer cancel()
				got, err := server.Read(ctx)
				switch {
				case tc.fits && (err != nil || len(got) != tc.size):
					t.Fatalf("read %d bytes with %v, want all %d", len(got), err, tc.size)
				case !tc.fits && (err == nil || ctx.Err() != nil):
					t.Fatalf("read %d bytes with %v, want the frame refused, not a timeout", len(got), err)
				case !tc.fits && transport == "tcp" && !errors.Is(err, ErrFrameTooLarge):
					t.Fatalf("refused with %v, want ErrFrameTooLarge", err)
				}
			})
		}
	}
}

// A peer that closes after a line with no delimiter still has that line delivered, then EOF.
func TestTCPDeliversAFinalUnterminatedLine(t *testing.T) {
	client, server := tcpPair(t)
	raw := client.(*tcpConn)
	if _, err := raw.conn.Write([]byte(`{"type":"ping"}`)); err != nil {
		t.Fatal(err)
	}
	if err := client.Close(CloseNormal, ""); err != nil {
		t.Fatal(err)
	}
	if got := string(read1(t, server)); got != `{"type":"ping"}` {
		t.Fatalf("got %q", got)
	}
	ctx, cancel := context.WithTimeout(context.Background(), 3*time.Second)
	defer cancel()
	if _, err := server.Read(ctx); err == nil {
		t.Fatal("expected EOF after the final line")
	}
}

// The line a peer leaves unterminated is held to the read limit as a delimited one is.
func TestTCPHoldsAFinalUnterminatedLineToTheLimit(t *testing.T) {
	for size, fits := range map[int]bool{MaxHelloBytes: true, MaxHelloBytes + 1: false} {
		client, server := tcpPair(t)
		go func() {
			_, _ = client.(*tcpConn).conn.Write(bytes.Repeat([]byte("a"), size))
			_ = client.Close(CloseNormal, "")
		}()
		ctx, cancel := context.WithTimeout(context.Background(), 5*time.Second)
		got, err := server.Read(ctx)
		cancel()
		if fits && (err != nil || len(got) != size) {
			t.Fatalf("%d unterminated bytes read as %d with %v, want them whole", size, len(got), err)
		}
		if !fits && !errors.Is(err, ErrFrameTooLarge) {
			t.Fatalf("%d unterminated bytes read as %d with %v, want ErrFrameTooLarge", size, len(got), err)
		}
	}
}
