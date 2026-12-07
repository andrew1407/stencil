// The connections publishes run on: at most size of them, kept idle between publishes, each
// owned by exactly one caller at a time.
package redisbus

import (
	"context"
	"errors"
	"sync"
)

var errClosed = errors.New("redisbus: closed")

type pool struct {
	dialer dialer
	idle   chan *conn    // connections no caller holds
	slots  chan struct{} // one token per live connection, idle or held

	mu     sync.Mutex
	closed bool
}

func newPool(d dialer, size int) *pool {
	return &pool{dialer: d, idle: make(chan *conn, size), slots: make(chan struct{}, size)}
}

// do runs one command on a pooled connection, dialling one while the pool is below its size and
// waiting for one past it. A connection that failed is closed, never returned.
func (p *pool) do(ctx context.Context, args ...string) (reply, error) {
	c, err := p.get(ctx)
	if err != nil {
		return reply{}, err
	}
	r, err := c.do(ctx, args...)
	var refused redisError
	p.put(c, err == nil || errors.As(err, &refused))
	return r, err
}

func (p *pool) get(ctx context.Context) (*conn, error) {
	if p.isClosed() {
		return nil, errClosed
	}
	if err := ctx.Err(); err != nil {
		return nil, err
	}
	select {
	case c := <-p.idle:
		return c, nil
	default:
	}
	select {
	case c := <-p.idle:
		return c, nil
	case p.slots <- struct{}{}:
		c, err := p.dialer.dial(ctx)
		if err != nil {
			<-p.slots
			return nil, err
		}
		return c, nil
	case <-ctx.Done():
		return nil, ctx.Err()
	}
}

func (p *pool) put(c *conn, healthy bool) {
	p.mu.Lock()
	defer p.mu.Unlock()
	if !healthy || p.closed {
		c.close()
		<-p.slots
		return
	}
	p.idle <- c
}

// close closes every idle connection; one held now is closed when its caller puts it back.
func (p *pool) close() {
	p.mu.Lock()
	defer p.mu.Unlock()
	p.closed = true
	for {
		select {
		case c := <-p.idle:
			c.close()
			<-p.slots
		default:
			return
		}
	}
}

func (p *pool) isClosed() bool {
	p.mu.Lock()
	defer p.mu.Unlock()
	return p.closed
}
