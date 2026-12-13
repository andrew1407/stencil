package httpapi

// The gate on every route at once. The tables are the ones Register mounts, so a route added to either
// is walked here unasked.

import (
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"

	"stencil/server/internal/protocol"
)

// pathOf is a mux pattern as a request: its method, and its path with the wildcards filled in.
func pathOf(pattern string) (method, path string) {
	method, path, _ = strings.Cut(pattern, " ")
	return method, strings.NewReplacer("{id}", "p_none_a", "{kind}", "original").Replace(path)
}

func wantUnauthorized(t *testing.T, what string, rec *httptest.ResponseRecorder) {
	t.Helper()
	var e protocol.ErrorResponse
	if err := jsonDecode(rec, &e); err != nil || rec.Code != http.StatusUnauthorized || e.Code != protocol.CodeUnauthorized {
		t.Errorf("%s: %d %s, want 401 %s", what, rec.Code, rec.Body.String(), protocol.CodeUnauthorized)
	}
}

// No bearer, an unknown one, and the admin token (which is no session) are each 401 on every guarded
// route, with the challenge a client needs to ask for a token.
func TestEveryGuardedRouteRefusesWithoutASession(t *testing.T) {
	api, _ := testAPI(t, "")
	routes := api.sessionRoutes()
	if len(routes) < 12 {
		t.Fatalf("the guard table holds %d routes", len(routes))
	}
	for pattern := range routes {
		method, path := pathOf(pattern)
		for name, bearer := range map[string]string{"no bearer": "", "an unknown token": "tok-unknown", "the admin token": testAdmin} {
			rec := do(t, api, method, path, bearer, []byte(`{"name":"x","hasImage":true}`))
			wantUnauthorized(t, pattern+" with "+name, rec)
			if rec.Header().Get("WWW-Authenticate") != "Bearer" {
				t.Errorf("%s with %s: no Bearer challenge", pattern, name)
			}
		}
	}
	if list := listProjects(t, api, issueToken(t, api, ""), ""); len(list.Projects) != 0 {
		t.Fatalf("a refused request wrote %d projects", len(list.Projects))
	}
}

// The admin's routes refuse everyone but the admin: nobody, a wrong token, and a live session's own.
func TestEveryAdminRouteRefusesWithoutTheAdminToken(t *testing.T) {
	api, _ := testAPI(t, "")
	session := issueToken(t, api, "")
	routes := api.adminRoutes()
	if len(routes) < 3 {
		t.Fatalf("the admin table holds %d routes", len(routes))
	}
	for pattern := range routes {
		method, path := pathOf(pattern)
		for name, bearer := range map[string]string{"no bearer": "", "a wrong token": "not-the-admin", "a session's token": session} {
			wantUnauthorized(t, pattern+" with "+name, do(t, api, method, path, bearer, nil))
		}
	}
	if rec := do(t, api, http.MethodGet, "/auth/session", session, nil); rec.Code != http.StatusOK {
		t.Fatalf("a refused revocation ended the session: %d", rec.Code)
	}
}
