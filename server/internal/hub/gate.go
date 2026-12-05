package hub

// What a connection must keep passing after its hello: it names no project, and the token it
// authenticated with stays valid — unexpired and unrevoked — for as long as the connection lives.

import (
	"context"
	"errors"
	"time"

	"stencil/server/internal/auth"
	"stencil/server/internal/clock"
	"stencil/server/internal/protocol"
	"stencil/server/internal/transport"
)

// errProjectHello ends a hello that names a project.
var errProjectHello = errors.New("hub: hello names a project; no session is served")

// errNotHello ends a connection whose first frame is not a hello.
var errNotHello = errors.New("hub: first frame is not a hello")

// errRevokedInHandshake ends a connection whose session was revoked while its hello was being verified.
var errRevokedInHandshake = errors.New("hub: session revoked during the handshake")

// tokenExpiredNotice is the last frame a connection gets when its session's token expires.
var tokenExpiredNotice = protocol.WSMessage{
	Type:    protocol.WSError,
	Code:    protocol.CodeUnauthorized,
	Message: "token expired; reconnect with a fresh token",
}

// tokenRevokedNotice is the last frame a connection gets when its session is revoked.
var tokenRevokedNotice = protocol.WSMessage{
	Type:    protocol.WSError,
	Code:    protocol.CodeUnauthorized,
	Message: "session revoked; reconnect with a fresh token",
}

// revoke hangs up every live connection of the session `id` ("" = every authenticated one), telling each
// peer why first. A connection still in its handshake is marked, and re-verifies once its session is known.
func (h *Hub) revoke(id string) {
	h.mu.Lock()
	var hit []*connReg
	for reg := range h.conns {
		if reg.session == "" {
			reg.revokedEarly = true
		}
		if reg.session != "" && (id == "" || reg.session == id) {
			hit = append(hit, reg)
		}
	}
	h.mu.Unlock()
	for _, reg := range hit {
		go func(reg *connReg) {
			h.notify(reg.conn, tokenRevokedNotice)
			reg.cancel()
		}(reg)
	}
}

// expireAt hangs up the connection when its token's session expires (epoch ms; 0 = never), telling the
// peer why first, as a shutdown does. The returned func disarms it once the connection ends on its own.
func (h *Hub) expireAt(expiresAtMs int64, conn transport.Conn, hangUp context.CancelFunc) func() {
	if expiresAtMs == 0 {
		return func() {}
	}
	t := time.AfterFunc(time.Until(time.UnixMilli(expiresAtMs)), func() {
		h.notify(conn, tokenExpiredNotice)
		hangUp()
	})
	return func() { t.Stop() }
}

// recheck verifies the token again after a revocation raced its first verification: the revocation
// deleted the row before it was published, so a token that still resolves was not the one revoked.
func (h *Hub) recheck(ctx context.Context, conn transport.Conn, token string) error {
	vctx, cancel := context.WithTimeout(ctx, h.tune.OpTimeout)
	defer cancel()
	if _, err := auth.Verify(vctx, h.resolver, token, clock.NowMs()); err != nil {
		h.notify(conn, tokenRevokedNotice)
		_ = conn.Close(transport.ClosePolicyViolation, "revoked")
		return errors.Join(errRevokedInHandshake, err)
	}
	return nil
}
