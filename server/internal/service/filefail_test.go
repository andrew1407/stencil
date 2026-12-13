package service

// An upload whose existence check or final move fails stores nothing and leaves the row as it was.

import (
	"context"
	"errors"
	"strings"
	"testing"

	"stencil/server/internal/eventbus"
	"stencil/server/internal/protocol"
	"stencil/server/internal/testutil"
)

// blinkingStore answers every existence check with a store failure.
type blinkingStore struct{ *testutil.MemStore }

var errBlip = errors.New("connection reset")

func (blinkingStore) ProjectExists(context.Context, string) (bool, error) { return false, errBlip }

func TestStoreRefusesWhenTheExistenceCheckFails(t *testing.T) {
	for _, kind := range []string{protocol.KindOriginal, protocol.KindVideo} {
		st, files := testutil.NewMemStore(), &fakeFiles{}
		st.Seed(protocol.ProjectRecord{ID: "p_1"})
		svc := NewFiles(blinkingStore{st}, files, eventbus.NewInProc())
		if _, err := svc.Store(context.Background(), put(kind), strings.NewReader("bytes")); !errors.Is(err, errBlip) {
			t.Fatalf("%s: err = %v, want the store's failure", kind, err)
		}
		if len(files.kinds()) != 0 || st.SetFileCalls() != 0 {
			t.Fatalf("%s: a failed check still stored %v", kind, files.kinds())
		}
	}
}

func TestAFailedMoveRestoresTheRow(t *testing.T) {
	svc, st, files := fileSvc(t)
	st.Seed(protocol.ProjectRecord{ID: "p_1", OriginalPath: "projects/p_1/original.jpg", ImageW: 7, ImageH: 9, OriginalHash: "old"})
	files.commitErr = errors.New("rename: no space")
	if _, err := svc.Store(context.Background(), put(protocol.KindOriginal), strings.NewReader("bytes")); err == nil {
		t.Fatal("a failed move must fail the upload")
	}
	rec, _ := st.Project("p_1")
	if rec.OriginalPath != "projects/p_1/original.jpg" || rec.ImageW != 7 || rec.ImageH != 9 || rec.OriginalHash != "old" {
		t.Fatalf("row after a failed move = %+v, want the previous original", rec)
	}
	if len(files.discarded) != 1 {
		t.Fatalf("discarded = %v, want the staged upload", files.discarded)
	}
}

// A first original whose move fails leaves the project as imageless as it was, not flagged with an image
// no path names.
func TestAFailedFirstOriginalLeavesTheRowWithoutAnImage(t *testing.T) {
	svc, st, files := fileSvc(t)
	st.Seed(protocol.ProjectRecord{ID: "p_1", BlankColor: "#ffffff", Blank: true})
	files.commitErr = errors.New("rename: no space")
	if _, err := svc.Store(context.Background(), put(protocol.KindOriginal), strings.NewReader("bytes")); err == nil {
		t.Fatal("a failed move must fail the upload")
	}
	rec, _ := st.Project("p_1")
	if rec.HasImage || rec.OriginalPath != "" || rec.ImageW != 0 || rec.OriginalHash != "" {
		t.Fatalf("row after a failed first original = %+v, want no image", rec)
	}
	st.Seed(protocol.ProjectRecord{ID: "p_1", HasImage: true, OriginalPath: "projects/p_1/original.jpg"})
	if _, err := svc.Store(context.Background(), put(protocol.KindOriginal), strings.NewReader("bytes")); err == nil {
		t.Fatal("a failed move must fail the upload")
	}
	if rec, _ := st.Project("p_1"); !rec.HasImage || rec.OriginalPath != "projects/p_1/original.jpg" {
		t.Fatalf("row after a failed replace = %+v, want its image kept", rec)
	}
}
