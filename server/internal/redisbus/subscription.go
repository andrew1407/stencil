// One Redis subscription: a dedicated connection in subscribed mode, its pump onto a buffered
// Go channel, a PING keepalive, and a redial with backoff whenever the connection is lost.
package redisbus

import (
	"context"
	"encoding/json"
	"fmt"
	"log"
	"sync"
	"time"

	"stencil/server/internal/eventbus"
)

// A subscribed connection is pinged every pingEvery and dropped when nothing, the pong
// included, arrives for staleAfter; a lost one is redialled after a backoff that doubles.
const (
	pingEvery    = 15 * time.Second
	staleAfter   = 3 * pingEvery
	firstBackoff = 100 * time.Millisecond
	maxBackoff   = 5 * time.Second
)

type subscription struct {
	bus     *redisBus
	channel string
	out     chan eventbus.Envelope
	ctx     context.Context
	cancel  context.CancelFunc

	mu   sync.Mutex
	live *conn // the connection the pump reads, closed by stop
}

// run dials, subscribes and pumps until stopped; the first attempt's outcome goes to acked.
func (s *subscription) run(acked chan<- error) {
	defer close(s.out)
	backoff := firstBackoff
	for first := true; ; first = false {
		c, err := s.subscribe()
		if first {
			acked <- err
		}
		if err == nil {
			backoff = firstBackoff
			err = s.pump(c)
			c.close()
		}
		if s.ctx.Err() != nil {
			return
		}
		log.Printf("redisbus: subscription to %s lost, redialling: %v", s.channel, err)
		select {
		case <-time.After(backoff):
		case <-s.ctx.Done():
			return
		}
		backoff = min(backoff*2, maxBackoff)
	}
}

// subscribe dials a connection, registers it for stop, and waits for Redis's acknowledgement.
func (s *subscription) subscribe() (*conn, error) {
	c, err := s.bus.dialer.dial(s.ctx)
	if err != nil {
		return nil, err
	}
	s.mu.Lock()
	if s.ctx.Err() != nil {
		s.mu.Unlock()
		c.close()
		return nil, s.ctx.Err()
	}
	s.live = c
	s.mu.Unlock()
	r, err := c.do(s.ctx, "SUBSCRIBE", s.channel)
	if err == nil && !isPush(r, "subscribe") {
		err = fmt.Errorf("%w: no subscribe acknowledgement", errProtocol)
	}
	if err != nil {
		c.close()
		return nil, err
	}
	return c, nil
}

// pump delivers each message on c until a read fails — a stop closes c, which ends it too.
func (s *subscription) pump(c *conn) error {
	done := make(chan struct{})
	defer close(done)
	go pingUntil(c, done)
	for {
		c.nc.SetReadDeadline(time.Now().Add(staleAfter))
		r, err := readReply(c.r)
		if err != nil {
			return err
		}
		if isPush(r, "message") {
			s.deliver(r.elems[2].str)
		}
	}
}

// isPush reports whether r is a subscribed-mode push of kind: [kind, channel, payload or count].
func isPush(r reply, kind string) bool {
	return len(r.elems) == 3 && r.elems[0].str == kind
}

func (s *subscription) deliver(payload string) {
	var env eventbus.Envelope
	if json.Unmarshal([]byte(payload), &env) != nil {
		return
	}
	select {
	case s.out <- env:
	default:
		s.bus.drops.Drop("redisbus", s.channel)
	}
}

// pingUntil pings c until done; only it writes once c is subscribed.
func pingUntil(c *conn, done <-chan struct{}) {
	tick := time.NewTicker(pingEvery)
	defer tick.Stop()
	for {
		select {
		case <-tick.C:
			c.nc.SetWriteDeadline(time.Now().Add(c.ioTimeout))
			if c.send("PING") != nil {
				return
			}
		case <-done:
			return
		}
	}
}

// stop ends the subscription; run then closes the channel.
func (s *subscription) stop() {
	s.cancel()
	s.mu.Lock()
	if s.live != nil {
		s.live.close()
	}
	s.mu.Unlock()
	s.bus.forget(s)
}
