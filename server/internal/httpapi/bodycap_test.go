package httpapi

// MAX_BODY_BYTES is the one per-request bound on what a client may send: a JSON body over it is a 400
// naming the cap, an upload over it a 413 that stores nothing, and a body exactly at it is taken.

import (
	"bytes"
	"errors"
	"net/http"
	"strings"
	"testing"

	"stencil/server/internal/filestore"
	"stencil/server/internal/protocol"
	"stencil/server/internal/testutil"
)

const bodyCap = 96

func TestAJSONBodyOverTheCapIsRefused(t *testing.T) {
	api := apiWith(t, Deps{MaxBodyBytes: bodyCap, LLM: &testutil.EchoLLM{}})
	tok := issueToken(t, api, "")
	id := createOwned(t, api, tok)
	pad := strings.Repeat("x", bodyCap)
	for _, r := range []struct{ method, path, bearer, body string }{
		{http.MethodPost, "/auth/token", testAdmin, `{"label":"` + pad + `"}`},
		{http.MethodPost, "/projects", tok, `{"hasImage":true,"name":"` + pad + `"}`},
		{http.MethodPut, "/projects/" + id, tok, `{"version":0,"name":"` + pad + `"}`},
		{http.MethodPost, "/llm/chat", tok, `{"messages":[{"role":"user","text":"` + pad + `"}]}`},
	} {
		rec := do(t, api, r.method, r.path, r.bearer, []byte(r.body))
		var e protocol.ErrorResponse
		_ = jsonDecode(rec, &e)
		if rec.Code != http.StatusBadRequest || e.Code != protocol.CodeBadRequest || !strings.HasSuffix(e.Message, "the body is over MAX_BODY_BYTES") {
			t.Errorf("%s %s over the cap: %d %s, want the 400 naming MAX_BODY_BYTES", r.method, r.path, rec.Code, rec.Body.String())
		}
	}
	if list := listProjects(t, api, tok, ""); len(list.Projects) != 1 || list.Projects[0].Name != "Q" {
		t.Fatalf("an over-cap body wrote: %+v", list.Projects)
	}
}

func TestAnUploadIsHeldToTheCap(t *testing.T) {
	fs := quotaStore(t, filestore.Quotas{})
	api := apiWith(t, Deps{MaxBodyBytes: bodyCap, Files: fs})
	tok := issueToken(t, api, "")
	id := createOwned(t, api, tok)
	up := func(kind string, n int) (int, protocol.ErrorResponse) {
		rec := do(t, api, http.MethodPost, "/projects/"+id+"/files/"+kind+"?ext=png", tok, bytes.Repeat([]byte{'a' + byte(n%2)}, n))
		var e protocol.ErrorResponse
		_ = jsonDecode(rec, &e)
		return rec.Code, e
	}
	if code, e := up("original", bodyCap); code != http.StatusCreated {
		t.Fatalf("a body at the cap: %d %+v", code, e)
	}
	for _, kind := range []string{"original", "variant1"} {
		if code, e := up(kind, bodyCap+1); code != http.StatusRequestEntityTooLarge || e.Code != protocol.CodeBadRequest || e.Message != msgBodyTooLarge {
			t.Errorf("%s one byte over the cap: %d %+v, want 413", kind, code, e)
		}
	}
	if code, e := up("variant1", 0); code != http.StatusBadRequest || e.Message != msgEmptyBody {
		t.Errorf("an empty upload: %d %+v, want 400 %q", code, e, msgEmptyBody)
	}
	if _, err := fs.FindByKind(id, "variant1"); !errors.Is(err, filestore.ErrNotFound) {
		t.Errorf("a refused upload left a file: %v", err)
	}
	kept := do(t, api, http.MethodGet, "/projects/"+id+"/files/original", tok, nil)
	if kept.Body.Len() != bodyCap || kept.Body.Bytes()[0] != 'a'+byte(bodyCap%2) {
		t.Errorf("a refused replacement moved the stored original: %d bytes", kept.Body.Len())
	}
}
