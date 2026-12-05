package transport

// The live-connection defaults: what the config falls back to when a key is unset and what the hub and
// the transports start with when handed none.

import (
	"sync/atomic"
	"time"
)

const (
	DefaultMaxConnsPerIP = 64 // every shipped client holds one feed, so this is many clients behind one NAT
	DefaultMaxConns      = 10000
	DefaultHelloTimeout  = 10 * time.Second
	DefaultNoticeTimeout = time.Second
	DefaultWSPing        = 30 * time.Second
	DefaultWSPongTimeout = 10 * time.Second
	DefaultTCPIdle       = 5 * time.Minute
	DefaultTCPWrite      = 30 * time.Second // a peer that takes a whole frame no faster is wedged
)

// durVar is a timeout Configure sets at boot and a test may shorten while live connections read it.
type durVar struct{ ns atomic.Int64 }

func newDurVar(d time.Duration) *durVar {
	v := &durVar{}
	v.ns.Store(int64(d))
	return v
}

func (v *durVar) get() time.Duration  { return time.Duration(v.ns.Load()) }
func (v *durVar) set(d time.Duration) { v.ns.Store(int64(d)) }
