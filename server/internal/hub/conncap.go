package hub

// The connection caps, per client IP and for the whole server: capacities, not rates, so they are
// counters beside the hello bucket. They are taken before the hello is read, which is what bounds the
// memory a flood of unauthenticated sockets holds; a refusal is counted, not logged one by one.

import (
	"errors"
	"log"
	"sync"
	"time"
)

var (
	// errTooManyConns ends a connection refused by the per-IP cap.
	errTooManyConns = errors.New("hub: too many connections from one address")
	// errServerFull ends a connection refused by the whole-server cap.
	errServerFull = errors.New("hub: the server is at its connection limit")
)

// ipCounter counts live connections per client IP and in all; a zero cap admits every connection.
type ipCounter struct {
	cap   int // per IP
	total int // the whole server
	mu    sync.Mutex
	live  map[string]int
	n     int
}

func newIPCounter(cap, total int) ipCounter {
	return ipCounter{cap: cap, total: total, live: map[string]int{}}
}

// take admits one more connection from ip, or names the cap that refused it.
func (c *ipCounter) take(ip string) error {
	if c.cap <= 0 && c.total <= 0 {
		return nil
	}
	c.mu.Lock()
	defer c.mu.Unlock()
	if c.total > 0 && c.n >= c.total {
		return errServerFull
	}
	if c.cap > 0 && c.live[ip] >= c.cap {
		return errTooManyConns
	}
	c.live[ip]++
	c.n++
	return nil
}

// drop releases a connection take admitted.
func (c *ipCounter) drop(ip string) {
	if c.cap <= 0 && c.total <= 0 {
		return
	}
	c.mu.Lock()
	defer c.mu.Unlock()
	c.n--
	if c.live[ip] <= 1 {
		delete(c.live, ip)
		return
	}
	c.live[ip]--
}

// refusalLog sums the connections a cap, the hello throttle or a first frame that was no hello turned
// away and reports them once per `every`, so a flood writes one line a minute instead of one per socket.
type refusalLog struct {
	every time.Duration
	mu    sync.Mutex
	count int
	timer *time.Timer // armed by a window's first refusal, nil while none is counted
}

// refused reports whether err was a refusal (and counts it); anything else is the caller's to log.
func (r *refusalLog) refused(err error) bool {
	if !errors.Is(err, errTooManyConns) && !errors.Is(err, errServerFull) && !errors.Is(err, errHelloThrottled) &&
		!errors.Is(err, errNotHello) {
		return false
	}
	r.mu.Lock()
	defer r.mu.Unlock()
	if r.count++; r.timer == nil {
		r.timer = time.AfterFunc(r.every, r.flush)
	}
	return true
}

// flush writes the summary of the refusals counted so far, so a burst that quiet follows is still reported.
func (r *refusalLog) flush() {
	r.mu.Lock()
	n := r.count
	r.count = 0
	if r.timer != nil {
		r.timer.Stop()
		r.timer = nil
	}
	r.mu.Unlock()
	if n > 0 {
		log.Printf("hub: %d connections refused (rate or connection caps, or no hello) within %v", n, r.every)
	}
}
