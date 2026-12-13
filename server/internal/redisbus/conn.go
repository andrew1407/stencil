// One Redis connection: dialled, TLS-wrapped for rediss://, authenticated and switched to its
// database before anything else is sent on it.
package redisbus

import (
	"bufio"
	"context"
	"crypto/tls"
	"net"
	"strconv"
	"time"
)

// Timeouts when Options leaves them zero.
const (
	defaultDialTimeout = 5 * time.Second
	defaultIOTimeout   = 3 * time.Second
	keepAlive          = 15 * time.Second
)

type conn struct {
	nc        net.Conn
	r         *bufio.Reader
	w         *bufio.Writer
	ioTimeout time.Duration
}

// dialer opens connections to one endpoint; the pool and every subscription share it.
type dialer struct {
	ep          endpoint
	dialTimeout time.Duration
	ioTimeout   time.Duration
}

// dial connects to d.ep and runs AUTH and SELECT; a failure closes what was opened.
func (d dialer) dial(ctx context.Context) (*conn, error) {
	ep := d.ep
	nd := net.Dialer{Timeout: d.dialTimeout, KeepAlive: keepAlive}
	nc, err := nd.DialContext(ctx, "tcp", ep.address())
	if err != nil {
		return nil, err
	}
	if ep.tls {
		tc := tls.Client(nc, &tls.Config{ServerName: ep.host, MinVersion: tls.VersionTLS12})
		hctx, cancel := context.WithTimeout(ctx, d.dialTimeout)
		err := tc.HandshakeContext(hctx)
		cancel()
		if err != nil {
			nc.Close()
			return nil, err
		}
		nc = tc
	}
	c := &conn{nc: nc, r: bufio.NewReaderSize(nc, maxLineBytes), w: bufio.NewWriter(nc), ioTimeout: d.ioTimeout}
	if err := c.handshake(ctx, ep); err != nil {
		c.close()
		return nil, err
	}
	return c, nil
}

func (c *conn) handshake(ctx context.Context, ep endpoint) error {
	if ep.password != "" {
		args := []string{"AUTH", ep.password}
		if ep.user != "" {
			args = []string{"AUTH", ep.user, ep.password}
		}
		if _, err := c.do(ctx, args...); err != nil {
			return err
		}
	}
	if ep.db != 0 {
		if _, err := c.do(ctx, "SELECT", strconv.Itoa(ep.db)); err != nil {
			return err
		}
	}
	return nil
}

// do sends one command and reads its reply within the I/O timeout and ctx; a '-' reply is a
// redisError. Any other error leaves the connection unusable.
func (c *conn) do(ctx context.Context, args ...string) (reply, error) {
	if err := ctx.Err(); err != nil {
		return reply{}, err
	}
	deadline := time.Now().Add(c.ioTimeout)
	if d, ok := ctx.Deadline(); ok && d.Before(deadline) {
		deadline = d
	}
	c.nc.SetDeadline(deadline)
	poked := make(chan struct{})
	stop := context.AfterFunc(ctx, func() {
		defer close(poked)
		c.nc.SetDeadline(time.Now())
	})
	// A cancellation's poke that has started lands before do returns: later, it would cut short the next
	// command on a connection the pool handed on.
	defer func() {
		if !stop() {
			<-poked
		}
	}()
	if err := c.send(args...); err != nil {
		return reply{}, err
	}
	r, err := readReply(c.r)
	if err != nil {
		if ctx.Err() != nil {
			return reply{}, ctx.Err()
		}
		return reply{}, err
	}
	if r.kind == '-' {
		return r, redisError(r.str)
	}
	return r, nil
}

// send writes one command without waiting for its reply.
func (c *conn) send(args ...string) error {
	writeCommand(c.w, args...)
	return c.w.Flush()
}

func (c *conn) close() error { return c.nc.Close() }
