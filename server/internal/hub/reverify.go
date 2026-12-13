package hub

// The revocation backstop: the bus may drop a session-revoked envelope (a full subscriber, a failed Redis
// publish), so the hub also re-verifies its live sessions against the store, a bounded batch per tick.

import (
	"context"
	"errors"
	"sort"
	"time"

	"stencil/server/internal/auth"
	"stencil/server/internal/clock"
)

// liveSession is one authenticated session with every live connection it holds.
type liveSession struct {
	id        string
	tokenHash []byte
	checked   time.Time
}

// reverifyLoop runs reverifyOnce every ReverifyEvery until the hub closes.
func (h *Hub) reverifyLoop() {
	t := time.NewTicker(h.tune.ReverifyEvery)
	defer t.Stop()
	for {
		select {
		case <-h.ctx.Done():
			return
		case <-t.C:
			h.reverifyOnce(h.ctx)
		}
	}
}

// reverifyOnce verifies one tick's batch (reverifyBatch) of sessions, the longest unchecked first, one lookup at a time.
// A token the store no longer resolves hangs its connections up as a revocation would; a failed lookup
// leaves them alone, so a store outage never empties the feed.
func (h *Hub) reverifyOnce(ctx context.Context) {
	due := h.dueSessions(clock.NowMs())
	for _, s := range due {
		vctx, cancel := context.WithTimeout(ctx, h.tune.OpTimeout)
		_, err := auth.VerifyHash(vctx, h.resolver, s.tokenHash, clock.NowMs())
		cancel()
		if ctx.Err() != nil {
			return
		}
		h.markChecked(s.id)
		if errors.Is(err, auth.ErrInvalidToken) {
			h.revoke(s.id)
		}
	}
}

// dueSessions snapshots the authenticated sessions, oldest check first, capped at reverifyBatch. A session
// already past its expiry is left to its own expiry timer, which tells the peer why.
func (h *Hub) dueSessions(nowMs int64) []liveSession {
	h.mu.Lock()
	bySession := map[string]liveSession{}
	for reg := range h.conns {
		if reg.session == "" || (reg.expires != 0 && reg.expires <= nowMs) {
			continue
		}
		s, seen := bySession[reg.session]
		if !seen || reg.checked.Before(s.checked) {
			bySession[reg.session] = liveSession{id: reg.session, tokenHash: reg.tokenHash, checked: reg.checked}
		}
	}
	h.mu.Unlock()
	out := make([]liveSession, 0, len(bySession))
	for _, s := range bySession {
		out = append(out, s)
	}
	sort.Slice(out, func(i, j int) bool { return out[i].checked.Before(out[j].checked) })
	if n := reverifyBatch(h.tune, len(out)); len(out) > n {
		out = out[:n]
	}
	return out
}

// reverifyBatch is how many of live sessions one tick verifies: ReverifyBatch, raised to
// ceil(live × ReverifyEvery / ReverifyPass) so a full pass ends within ReverifyPass.
func reverifyBatch(t Tuning, live int) int {
	ticks := int64(t.ReverifyPass / t.ReverifyEvery)
	if ticks < 1 {
		ticks = 1
	}
	need := int((int64(live) + ticks - 1) / ticks)
	return max(t.ReverifyBatch, need)
}

// markChecked stamps every connection of the session as verified now.
func (h *Hub) markChecked(id string) {
	now := time.Now()
	h.mu.Lock()
	defer h.mu.Unlock()
	for reg := range h.conns {
		if reg.session == id {
			reg.checked = now
		}
	}
}
