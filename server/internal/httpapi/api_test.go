package httpapi

// Shared REST test harness: one API over fakes plus a real filestore, a token,
// and a request helper. The route suites live beside this file.

import (
	"bytes"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"testing"

	"stencil/server/internal/eventbus"
	"stencil/server/internal/filestore"
	"stencil/server/internal/protocol"
	"stencil/server/internal/testutil"
)

// testAdmin is the admin token every test API runs with: issuance is always
// gated now (empty AdminToken = closed, not open), so the helpers default to it.
const testAdmin = "test-admin-token"

// apiWith builds an API from the Deps a test cares about. What it leaves unset is filled in: one MemStore
// for projects and sessions, a filestore in a temp dir, an in-process bus, the testAdmin token.
func apiWith(t *testing.T, d Deps) *API {
	t.Helper()
	if d.Projects == nil || d.Sessions == nil {
		st := testutil.NewMemStore()
		if d.Projects == nil {
			d.Projects = st
		}
		if d.Sessions == nil {
			d.Sessions = st
		}
	}
	if d.Files == nil {
		d.Files = quotaStore(t, filestore.Quotas{})
	}
	if d.Bus == nil {
		d.Bus = eventbus.NewInProc()
	}
	if d.AdminToken == "" {
		d.AdminToken = testAdmin
	}
	return New(d)
}

// quotaStore is a filestore in a temp dir under q (the zero Quotas meter nothing).
func quotaStore(t *testing.T, q filestore.Quotas) *filestore.Store {
	t.Helper()
	fs, err := filestore.NewWithQuotas(t.TempDir(), q)
	if err != nil {
		t.Fatal(err)
	}
	return fs
}

// testAPI is apiWith over a MemStore the test keeps; an empty adminToken means the shared testAdmin.
func testAPI(t *testing.T, adminToken string) (*API, *testutil.MemStore) {
	t.Helper()
	st := testutil.NewMemStore()
	return apiWith(t, Deps{Projects: st, Sessions: st, AdminToken: adminToken}), st
}

// issueToken mints a token via the API and returns it. An empty admin defaults
// to the shared testAdmin.
func issueToken(t *testing.T, api *API, admin string) string {
	t.Helper()
	if admin == "" {
		admin = testAdmin
	}
	req := httptest.NewRequest(http.MethodPost, "/auth/token", nil)
	req.Header.Set("X-Admin-Token", admin)
	rec := httptest.NewRecorder()
	api.Handler().ServeHTTP(rec, req)
	if rec.Code != http.StatusOK {
		t.Fatalf("issue token: code %d body %s", rec.Code, rec.Body.String())
	}
	var resp protocol.TokenResponse
	json.Unmarshal(rec.Body.Bytes(), &resp)
	return resp.Token
}

func do(t *testing.T, api *API, method, path, token string, body []byte) *httptest.ResponseRecorder {
	t.Helper()
	var req *http.Request
	if body != nil {
		req = httptest.NewRequest(method, path, bytes.NewReader(body))
	} else {
		req = httptest.NewRequest(method, path, nil)
	}
	if token != "" {
		req.Header.Set("Authorization", "Bearer "+token)
	}
	rec := httptest.NewRecorder()
	api.Handler().ServeHTTP(rec, req)
	return rec
}
