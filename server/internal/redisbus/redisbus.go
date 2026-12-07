// Package redisbus implements eventbus.Bus over Redis pub/sub, giving the hub cross-instance
// fan-out of edit and project events. It speaks RESP2 itself (resp.go): PUBLISH on a pool of
// connections, SUBSCRIBE on one connection per subscription.
package redisbus

import (
	"context"
	"encoding/json"
	"log"
	"runtime"
	"sync"
	"time"

	"stencil/server/internal/eventbus"
)

// DefaultSubscribeTimeout is the wait for Redis to acknowledge a SUBSCRIBE when none is given
// (REDIS_SUBSCRIBE_TIMEOUT_SECONDS).
const DefaultSubscribeTimeout = 5 * time.Second

// Options size the client; a zero field keeps its default (PoolSize: 10 per CPU; SubBuffer: the
// in-proc bus's).
type Options struct {
	PoolSize         int
	DialTimeout      time.Duration
	IOTimeout        time.Duration
	SubBuffer        int           // deliveries queued per subscriber before one drops
	SubscribeTimeout time.Duration // the wait for Redis to acknowledge a SUBSCRIBE; 0 = DefaultSubscribeTimeout
}

// redisBus is the Redis-backed implementation of eventbus.Bus.
type redisBus struct {
	dialer           dialer
	publish          *pool
	drops            eventbus.DropLog
	buffer           int
	subscribeTimeout time.Duration

	mu   sync.Mutex
	subs map[*subscription]struct{}
}

var _ eventbus.Bus = (*redisBus)(nil)

// New parses redisURL (redis://[user:pass@]host:port/db), connects, and pings.
func New(ctx context.Context, redisURL string) (eventbus.Bus, error) {
	return NewWithOptions(ctx, redisURL, Options{})
}

// NewWithOptions is New with explicit sizing. The pool bounds concurrent publishes; every
// subscription holds a connection of its own outside it.
func NewWithOptions(ctx context.Context, redisURL string, opts Options) (eventbus.Bus, error) {
	ep, err := parseURL(redisURL)
	if err != nil {
		return nil, err
	}
	b := &redisBus{
		dialer: dialer{ep: ep, dialTimeout: orDefault(opts.DialTimeout, defaultDialTimeout),
			ioTimeout: orDefault(opts.IOTimeout, defaultIOTimeout)},
		buffer:           orDefault(opts.SubBuffer, eventbus.DefaultSubBuffer),
		subscribeTimeout: orDefault(opts.SubscribeTimeout, DefaultSubscribeTimeout),
		subs:             map[*subscription]struct{}{},
	}
	b.publish = newPool(b.dialer, orDefault(opts.PoolSize, 10*runtime.GOMAXPROCS(0)))
	if _, err := b.publish.do(ctx, "PING"); err != nil {
		b.publish.close()
		return nil, err
	}
	return b, nil
}

// Publish posts one envelope to a Redis channel — the only place it is serialised. Data rides
// along as raw JSON, so the frame is not re-encoded.
func (b *redisBus) Publish(ctx context.Context, channel string, env eventbus.Envelope) error {
	payload, err := json.Marshal(env)
	if err != nil {
		return err
	}
	_, err = b.publish.do(ctx, "PUBLISH", channel, string(payload))
	return err
}

// Subscribe returns once Redis acknowledges the SUBSCRIBE or the wait for it passes. The
// unsubscribe func closes the subscription's connection, which ends its pump and closes the channel.
func (b *redisBus) Subscribe(channel string) (<-chan eventbus.Envelope, func()) {
	ctx, cancel := context.WithCancel(context.Background())
	s := &subscription{bus: b, channel: channel, out: make(chan eventbus.Envelope, b.buffer),
		ctx: ctx, cancel: cancel}
	b.mu.Lock()
	b.subs[s] = struct{}{}
	b.mu.Unlock()
	acked := make(chan error, 1)
	go s.run(acked)
	// A publish that beats the acknowledgement is lost to this subscriber; past the wait it returns unconfirmed.
	select {
	case err := <-acked:
		if err != nil {
			log.Printf("redisbus: subscription to %s unconfirmed: %v", channel, err)
		}
	case <-time.After(b.subscribeTimeout):
		log.Printf("redisbus: subscription to %s unconfirmed after %v", channel, b.subscribeTimeout)
	}
	var once sync.Once
	return s.out, func() { once.Do(s.stop) }
}

// orDefault reads a zero or negative Options field as unset.
func orDefault[T int | time.Duration](v, def T) T {
	if v <= 0 {
		return def
	}
	return v
}

func (b *redisBus) forget(s *subscription) {
	b.mu.Lock()
	delete(b.subs, s)
	b.mu.Unlock()
}

// Close stops every subscription still open and closes the publish pool.
func (b *redisBus) Close() error {
	b.mu.Lock()
	open := make([]*subscription, 0, len(b.subs))
	for s := range b.subs {
		open = append(open, s)
	}
	b.mu.Unlock()
	for _, s := range open {
		s.stop()
	}
	b.publish.close()
	return nil
}
