package hub

import (
	"time"

	"stencil/server/internal/eventbus"
	"stencil/server/internal/store"
	"stencil/server/internal/transport"
)

// Tuning sizes a hub's deadlines and feed buffer. A zero field keeps the default.
type Tuning struct {
	OpTimeout     time.Duration // deadline around the hello's token lookup
	HelloTimeout  time.Duration // how long a fresh connection may take to send its hello
	NoticeTimeout time.Duration // one goodbye write (shutdown, token expiry), so a wedged peer cannot stall
	FeedBuffer    int           // events queued per connection before one drops (BUS_SUB_BUFFER)
	ReverifyEvery time.Duration // how often live sessions are re-verified against the store
	ReverifyBatch int           // fewest sessions re-verified per tick, one lookup at a time
	ReverifyPass  time.Duration // a full pass over every live session ends within this; the batch grows to fit
}

var defaultTuning = Tuning{
	OpTimeout:     store.DefaultOpTimeout,
	HelloTimeout:  transport.DefaultHelloTimeout,
	NoticeTimeout: transport.DefaultNoticeTimeout,
	FeedBuffer:    eventbus.DefaultSubBuffer,
	ReverifyEvery: 30 * time.Second,
	ReverifyBatch: 64,
	ReverifyPass:  10 * time.Minute,
}

// The connection caps a hub built without WithMaxConnsPerIP / WithMaxConns keeps.
const (
	defaultMaxConnsPerIP = transport.DefaultMaxConnsPerIP
	defaultMaxConns      = transport.DefaultMaxConns
)

// WithMaxConnsPerIP caps the live connections one client IP may hold; 0 = unlimited.
func WithMaxConnsPerIP(n int) Option {
	return func(h *Hub) { h.perIP.cap = n }
}

// WithMaxConns caps the live connections the whole server holds; 0 = unlimited.
func WithMaxConns(n int) Option {
	return func(h *Hub) { h.perIP.total = n }
}

// WithTuning overrides the hub's sizing field by field.
func WithTuning(t Tuning) Option {
	return func(h *Hub) {
		if t.OpTimeout > 0 {
			h.tune.OpTimeout = t.OpTimeout
		}
		if t.HelloTimeout > 0 {
			h.tune.HelloTimeout = t.HelloTimeout
		}
		if t.NoticeTimeout > 0 {
			h.tune.NoticeTimeout = t.NoticeTimeout
		}
		if t.FeedBuffer > 0 {
			h.tune.FeedBuffer = t.FeedBuffer
		}
		if t.ReverifyEvery > 0 {
			h.tune.ReverifyEvery = t.ReverifyEvery
		}
		if t.ReverifyBatch > 0 {
			h.tune.ReverifyBatch = t.ReverifyBatch
		}
		if t.ReverifyPass > 0 {
			h.tune.ReverifyPass = t.ReverifyPass
		}
	}
}
