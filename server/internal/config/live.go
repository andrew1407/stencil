// Live-connection tunables: the hub's hello wait, goodbye write, per-IP cap and revocation backstop, the
// transports' keepalive and deadlines, and the bus subscriber buffer and drop warning. Every default is the value
// its package falls back to when handed none.
package config

import (
	"time"

	"stencil/server/internal/eventbus"
	"stencil/server/internal/transport"
)

// LiveOptions sizes the live connections and the sockets under them.
type LiveOptions struct {
	MaxConnsPerIP int           // MAX_CONNECTIONS_PER_IP: live WS/TCP connections one client IP may hold; 0 = unlimited
	MaxConns      int           // MAX_CONNECTIONS: live WS/TCP connections the whole server may hold; 0 = unlimited
	HelloTimeout  time.Duration // HELLO_TIMEOUT_SECONDS: how long a fresh connection may take to say hello
	NoticeTimeout time.Duration // HUB_NOTICE_TIMEOUT_SECONDS: one goodbye write (shutdown, token expiry)
	BusSubBuffer  int           // BUS_SUB_BUFFER: deliveries queued per bus subscriber before one drops
	BusDropWarn   time.Duration // BUS_DROP_WARN_INTERVAL_SECONDS: the shortest gap between two drop warnings
	WSPing        time.Duration // WS_PING_SECONDS: keepalive ping cadence
	WSPongTimeout time.Duration // WS_PONG_TIMEOUT_SECONDS: an unanswered ping reaps the peer after this
	TCPIdle       time.Duration // TCP_IDLE_TIMEOUT_SECONDS: a TCP read window; an authenticated feed outlives it
	TCPWrite      time.Duration // TCP_WRITE_TIMEOUT_SECONDS: one frame's write deadline
	ReverifyEvery time.Duration // REVERIFY_INTERVAL_SECONDS: the revocation backstop's tick
	ReverifyBatch int           // REVERIFY_BATCH: fewest live sessions re-verified per tick
	ReverifyPass  time.Duration // REVERIFY_PASS_SECONDS: a pass over every live session ends within this
}

const (
	defaultMaxConnsPerIP = transport.DefaultMaxConnsPerIP
	defaultMaxConns      = transport.DefaultMaxConns
	defaultHelloTimeout  = transport.DefaultHelloTimeout
	defaultNoticeTimeout = transport.DefaultNoticeTimeout
	defaultBusSubBuffer  = eventbus.DefaultSubBuffer
	defaultBusDropWarn   = 30 * time.Second
	defaultWSPing        = transport.DefaultWSPing
	defaultWSPongTimeout = transport.DefaultWSPongTimeout
	defaultTCPIdle       = transport.DefaultTCPIdle
	defaultTCPWrite      = transport.DefaultTCPWrite
	defaultReverifyEvery = 30 * time.Second
	defaultReverifyBatch = 64
	defaultReverifyPass  = 10 * time.Minute
)

func loadLive(get getter, cfg *Config) error {
	live := &cfg.Live
	var err error
	if live.MaxConnsPerIP, err = positiveInt(get, "MAX_CONNECTIONS_PER_IP", defaultMaxConnsPerIP, 0); err != nil {
		return err
	}
	if live.MaxConns, err = positiveInt(get, "MAX_CONNECTIONS", defaultMaxConns, 0); err != nil {
		return err
	}
	if live.BusSubBuffer, err = positiveInt(get, "BUS_SUB_BUFFER", defaultBusSubBuffer, 1); err != nil {
		return err
	}
	if live.ReverifyBatch, err = positiveInt(get, "REVERIFY_BATCH", defaultReverifyBatch, 1); err != nil {
		return err
	}
	for _, d := range []struct {
		dst  *time.Duration
		key  string
		def  time.Duration
		unit time.Duration
	}{
		{&live.HelloTimeout, "HELLO_TIMEOUT_SECONDS", defaultHelloTimeout, time.Second},
		{&live.NoticeTimeout, "HUB_NOTICE_TIMEOUT_SECONDS", defaultNoticeTimeout, time.Second},
		{&live.BusDropWarn, "BUS_DROP_WARN_INTERVAL_SECONDS", defaultBusDropWarn, time.Second},
		{&live.WSPing, "WS_PING_SECONDS", defaultWSPing, time.Second},
		{&live.WSPongTimeout, "WS_PONG_TIMEOUT_SECONDS", defaultWSPongTimeout, time.Second},
		{&live.TCPIdle, "TCP_IDLE_TIMEOUT_SECONDS", defaultTCPIdle, time.Second},
		{&live.TCPWrite, "TCP_WRITE_TIMEOUT_SECONDS", defaultTCPWrite, time.Second},
		{&live.ReverifyEvery, "REVERIFY_INTERVAL_SECONDS", defaultReverifyEvery, time.Second},
		{&live.ReverifyPass, "REVERIFY_PASS_SECONDS", defaultReverifyPass, time.Second},
	} {
		if *d.dst, err = duration(get, d.key, d.def, d.unit, 1); err != nil {
			return err
		}
	}
	return nil
}
