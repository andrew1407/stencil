// Package httpapi is the REST surface of the server: token issuance, project
// CRUD, and file upload/download. It is built on net/http's method+pattern
// ServeMux (no router dependency). Handlers depend on narrow interfaces
// (ProjectStore, SessionStore, FileStore, eventbus.Bus) so they can be unit-tested
// without a live database.
package httpapi

import (
	"context"
	"encoding/json"
	"errors"
	"io"
	"net/http"
	"net/netip"
	"strconv"
	"strings"
	"time"

	"stencil/server/internal/auth"
	"stencil/server/internal/eventbus"
	"stencil/server/internal/protocol"
	"stencil/server/internal/ratelimit"
	"stencil/server/internal/service"
)

// Deps bundles everything the API handlers require.
type Deps struct {
	Projects     ProjectStore
	Sessions     SessionStore
	Files        FileStore
	Charges      service.ChargeLedger // optional: the per-session ledger, touched only under SessionQuotaBytes
	LLM          LLM                  // optional: Anthropic proxy; nil = LLM routes disabled
	Bus          eventbus.Bus
	TokenTTL     time.Duration
	ProjectTTL   time.Duration // default project lifetime; 0 = no expiry (off)
	MaxBodyBytes int64
	// STORAGE_QUOTA_PER_SESSION_BYTES: what one session may write across every project; 0 = off.
	SessionQuotaBytes int64
	AdminToken        string // when set, gates POST /auth/token
	AuthOpen          bool   // opt-in open issuance: POST /auth/token needs no admin bearer
	// Spend controls for /llm/chat (llmlimit.go); 0 = unlimited.
	LLMRatePerMin  int // per-session turns per minute
	LLMMaxInFlight int // concurrent upstream calls, server-wide
	// Abuse guards for the non-LLM writes (ratelimit.go); 0 = off.
	AuthRatePerMin  int // POST /auth/token attempts per minute, per client IP
	WriteRatePerMin int // project and file writes (create, update, delete, upload) per minute, per session
	// Retry-After on a rate-limited answer, and on /llm/chat over the in-flight cap; 0 = 60 s and 5 s.
	RetryAfter     time.Duration
	BusyRetryAfter time.Duration
	// Rows in a GET /projects that names no ?limit=; 0 lists every project.
	ProjectsPageSize int
	// Peers whose X-Forwarded-For is believed when keying a per-IP limiter;
	// empty (the default) ignores the header entirely.
	TrustedProxies []netip.Prefix
	OpTimeout      time.Duration // deadline around ONE store operation
}

// API holds the resolved dependencies and serves HTTP. The project and file policy it enforces lives in
// internal/service, composed here from Deps so the handlers stay transport-only.
type API struct {
	deps      Deps
	projects  *service.ProjectService
	files     *service.FileService
	llmRate   *ratelimit.Limiter // per-session, POST /llm/chat
	llmGate   *llmGate
	authRate  *ratelimit.Limiter // per-IP, POST /auth/token
	writeRate *ratelimit.Limiter // per-session, every project and file write
}

// New constructs the API handler set.
func New(deps Deps) *API {
	if deps.MaxBodyBytes == 0 {
		deps.MaxBodyBytes = 32 << 20
	}
	if deps.TokenTTL == 0 {
		deps.TokenTTL = 7 * 24 * time.Hour
	}
	if deps.OpTimeout <= 0 {
		deps.OpTimeout = service.DefaultOpTimeout
	}
	if deps.RetryAfter <= 0 {
		deps.RetryAfter = defaultRetryAfter
	}
	if deps.BusyRetryAfter <= 0 {
		deps.BusyRetryAfter = defaultBusyRetryAfter
	}
	files := service.NewFiles(deps.Projects, deps.Files, deps.Bus)
	files.Charges, files.SessionQuota, files.OpTimeout = deps.Charges, deps.SessionQuotaBytes, deps.OpTimeout
	projects := service.NewProjects(deps.Projects, deps.Files, deps.Bus, deps.ProjectTTL)
	projects.Originals = files
	return &API{
		deps:      deps,
		projects:  projects,
		files:     files,
		llmRate:   ratelimit.New(deps.LLMRatePerMin),
		llmGate:   newLLMGate(deps.LLMMaxInFlight),
		authRate:  ratelimit.New(deps.AuthRatePerMin),
		writeRate: ratelimit.New(deps.WriteRatePerMin),
	}
}

// The fallbacks for Deps.RetryAfter and BusyRetryAfter (config sets both).
const (
	defaultRetryAfter     = time.Minute // a bucket holds a minute's spend
	defaultBusyRetryAfter = 5 * time.Second
)

// opCtx bounds one store operation: the request context alone runs to the server's 5-minute write
// timeout, a long time to pin a pool connection. Streaming a download still uses the request itself.
func (a *API) opCtx(req *http.Request) (context.Context, context.CancelFunc) {
	return context.WithTimeout(req.Context(), a.deps.OpTimeout)
}

// Register mounts the REST routes onto mux. Project/file routes are gated by the
// auth middleware; the token and revocation routes have their own admin gate.
func (a *API) Register(mux *http.ServeMux) {
	for pattern, h := range a.adminRoutes() {
		mux.HandleFunc(pattern, a.limitByIP(a.authRate, h))
	}
	guard := auth.Middleware(a.deps.Sessions, a.deps.OpTimeout)
	for pattern, h := range a.sessionRoutes() {
		mux.Handle(pattern, guard(h))
	}
}

// adminRoutes are the routes a session cannot open: each checks the admin token itself, and Register
// meters them all by client IP.
func (a *API) adminRoutes() map[string]http.HandlerFunc {
	return map[string]http.HandlerFunc{
		"POST /auth/token":           a.handleIssueToken,
		"DELETE /auth/sessions/{id}": a.handleRevokeSession,
		"DELETE /auth/sessions":      a.handleRevokeAllSessions,
	}
}

// sessionRoutes are the routes Register mounts behind the bearer guard.
func (a *API) sessionRoutes() map[string]http.HandlerFunc {
	write := func(h http.HandlerFunc) http.HandlerFunc { return a.limitBySession(a.writeRate, h) }
	return map[string]http.HandlerFunc{
		"GET /auth/session":                  a.handleSession,
		"DELETE /auth/session":               a.handleRevokeOwnSession,
		"GET /projects":                      a.handleListProjects,
		"POST /projects":                     write(a.handleCreateProject),
		"GET /projects/{id}":                 a.handleGetProject,
		"PUT /projects/{id}":                 write(a.handleUpdateProject),
		"DELETE /projects/{id}":              write(a.handleDeleteProject),
		"GET /projects/{id}/files/{kind}":    a.handleGetFile,
		"POST /projects/{id}/files/{kind}":   write(a.handlePutFile),
		"DELETE /projects/{id}/files/{kind}": write(a.handleDeleteFile),
		"GET /llm/info":                      a.handleLLMInfo,
		"POST /llm/chat":                     a.handleLLMChat,
	}
}

func (a *API) Handler() *http.ServeMux {
	mux := http.NewServeMux()
	a.Register(mux)
	return mux
}

// ----- shared response helpers -----

func writeJSON(rw http.ResponseWriter, status int, v any) {
	rw.Header().Set("Content-Type", "application/json")
	rw.WriteHeader(status)
	_ = json.NewEncoder(rw).Encode(v)
}

func writeErr(rw http.ResponseWriter, status int, code, msg string) {
	writeJSON(rw, status, protocol.ErrorResponse{Code: code, Message: msg})
}

func writeBadRequest(rw http.ResponseWriter, msg string) {
	writeErr(rw, http.StatusBadRequest, protocol.CodeBadRequest, msg)
}

func writeNotFound(rw http.ResponseWriter, msg string) {
	writeErr(rw, http.StatusNotFound, protocol.CodeNotFound, msg)
}

func writeInternalError(rw http.ResponseWriter, msg string) {
	writeErr(rw, http.StatusInternalServerError, protocol.CodeInternal, msg)
}

// decodeJSON reads a JSON body with a size cap and strict unknown-field
// rejection.
func (a *API) decodeJSON(rw http.ResponseWriter, req *http.Request, dst any) bool {
	req.Body = http.MaxBytesReader(rw, req.Body, a.deps.MaxBodyBytes)
	dec := json.NewDecoder(req.Body)
	dec.DisallowUnknownFields()
	if err := dec.Decode(dst); err != nil {
		writeBadRequest(rw, msgInvalidJSONPre+jsonReason(err))
		return false
	}
	return true
}

// jsonReason says why a body would not decode in the API's own words, never the decoder's text.
func jsonReason(err error) string {
	var tooBig *http.MaxBytesError
	var syntax *json.SyntaxError
	var typed *json.UnmarshalTypeError
	switch {
	case errors.As(err, &tooBig):
		return "the body is over MAX_BODY_BYTES"
	case errors.Is(err, io.EOF), errors.Is(err, io.ErrUnexpectedEOF):
		return "the body ends early"
	case errors.As(err, &syntax):
		return "malformed JSON at byte " + strconv.FormatInt(syntax.Offset, 10)
	case errors.As(err, &typed):
		return "field " + strconv.Quote(clip(typed.Field)) + " has the wrong type"
	case strings.HasPrefix(err.Error(), "json: unknown field "):
		name, _ := strconv.Unquote(strings.TrimPrefix(err.Error(), "json: unknown field "))
		return "unknown field " + strconv.Quote(clip(name))
	default:
		return "unreadable JSON"
	}
}

// clip bounds a client-supplied name echoed in an error.
func clip(s string) string {
	if len(s) > 64 {
		return s[:64] + "…"
	}
	return s
}
