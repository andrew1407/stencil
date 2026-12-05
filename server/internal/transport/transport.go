// Package transport abstracts the live connection so the hub is agnostic to how bytes arrive. A Conn
// carries one protocol.WSMessage (compact JSON) per Read/Write, over two implementations: WebSocket
// (ws.go, one text frame per message — browser and extension) and TCP (tcp.go, one newline-delimited JSON
// record — desktop QTcpSocket and the Zig CLI, so neither needs a WebSocket library). Both deliver
// identical protocol messages, so every client reaches the same hub feed.
package transport

import (
	"context"
	_ "embed"
	"encoding/json"
	"errors"
	"time"
)

// MaxHelloBytes caps the first inbound message on either transport: a connection holds no more than this
// until its hello has authenticated, which bounds what a flood of anonymous sockets can pin.
const MaxHelloBytes = 64 << 10

// constantsAsset is a generated, gitignored copy of common/config/constants.json (constants_test.go pins it).
//
//go:generate go run ../tools/syncassets ../../../common/config/constants.json assets/constants.json
//go:embed assets/constants.json
var constantsAsset []byte

// MaxMessageBytes caps a feed frame a dialing client reads (NETWORK.feedFrameMaxBytes, every client's cap);
// the server's own side never raises its limit past MaxHelloBytes, since a feed connection discards it.
var MaxMessageBytes = feedFrameMaxBytes()

func feedFrameMaxBytes() int64 {
	var asset struct {
		Network struct {
			FeedFrameMaxBytes int64 `json:"feedFrameMaxBytes"`
		} `json:"NETWORK"`
	}
	if err := json.Unmarshal(constantsAsset, &asset); err != nil || asset.Network.FeedFrameMaxBytes <= 0 {
		panic("transport: assets/constants.json has no NETWORK.feedFrameMaxBytes")
	}
	return asset.Network.FeedFrameMaxBytes
}

// ErrFrameTooLarge fails a Read whose frame exceeds the connection's read limit.
var ErrFrameTooLarge = errors.New("transport: frame exceeds the read limit")

// ErrIdle fails a TCP Read that had no deadline of its own and saw no frame within the idle window; the
// connection stays usable, so a reader that expects silence reads again.
var ErrIdle = errors.New("transport: no frame within the idle window")

// Close codes (a small transport-neutral set; the WS adapter maps these to
// RFC6455 status codes, the TCP adapter ignores them).
const (
	CloseNormal          = 1000
	ClosePolicyViolation = 1008
)

// Conn is one bidirectional message stream.
type Conn interface {
	// Read returns the next message, blocking until one arrives, the context is
	// cancelled (where the transport supports it), or the peer closes.
	Read(ctx context.Context) ([]byte, error)
	// Write sends one message.
	Write(ctx context.Context, data []byte) error
	// SetReadLimit caps the next messages Read accepts; a new Conn starts at MaxHelloBytes.
	SetReadLimit(n int64)
	// Close shuts the connection with a code and human-readable reason.
	Close(code int, reason string) error
	// RemoteAddr identifies the peer for logging.
	RemoteAddr() string
}

// Timeouts are the transports' keepalive cadence and deadlines; a zero field keeps the current value.
type Timeouts struct {
	WSPing        time.Duration // keepalive ping cadence on accepted WebSockets
	WSPongTimeout time.Duration // an unanswered ping hard-closes the peer after this
	TCPIdle       time.Duration // a TCP Read with no deadline of its own fails with ErrIdle after this
	TCPWrite      time.Duration // one TCP frame's write deadline
}

// Configure applies t to every connection accepted afterwards; call it once at boot, before a listener.
func Configure(t Timeouts) {
	for _, f := range []struct {
		dst *durVar
		v   time.Duration
	}{{wsPingInterval, t.WSPing}, {wsPongTimeout, t.WSPongTimeout}, {tcpIdleTimeout, t.TCPIdle}, {tcpWriteTimeout, t.TCPWrite}} {
		if f.v > 0 {
			f.dst.set(f.v)
		}
	}
}
