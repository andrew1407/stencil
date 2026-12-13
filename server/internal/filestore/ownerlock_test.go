package filestore

// The locks under the per-owner quota: a walk holds every directory it reads and a move the one it moves
// in, so an owner's uploads exclude each other, stall no other owner, and survive a deleted project.

import (
	"bytes"
	"errors"
	"os"
	"path/filepath"
	"testing"
	"time"

	"stencil/server/internal/protocol"
)

// One owner's walk holds only that owner's lock: another owner's upload and an ownerless one go through.
func TestOwnerWalkStallsNoOtherOwner(t *testing.T) {
	s := newOwnerStore(t, Quotas{PerOwner: 100, Total: 1000})
	ownerDir, err := s.projectDir(ownedA)
	if err != nil {
		t.Fatal(err)
	}
	held := s.usage.(*capped).owners.Lock(ownerDir)
	defer held()
	done := make(chan error, 2)
	go func() { done <- putAs(s, other, protocol.KindOriginal, 10, peersOf(other)) }()
	go func() { done <- putAs(s, "p_noowner_1", protocol.KindOriginal, 10, peersOf()) }()
	for range 2 {
		select {
		case err := <-done:
			if err != nil {
				t.Fatal(err)
			}
		case <-time.After(2 * time.Second):
			t.Fatal("an upload waited on another owner's walk")
		}
	}
}

// A staged upload moves into place under its owner's lock: renamed inside the owner's walk it is missed by the
// walk's directory read, and one upload too many fits the quota.
func TestStagedCommitWaitsOnItsOwnersWalk(t *testing.T) {
	s := newOwnerStore(t, Quotas{PerOwner: 100})
	st, err := s.StageStreamAs(ownedB, protocol.KindOriginal, "png", bytes.NewReader(make([]byte, 30)),
		Charge{Peers: peersOf(ownedA, ownedB)})
	if err != nil {
		t.Fatal(err)
	}
	dirB, err := s.projectDir(ownedB)
	if err != nil {
		t.Fatal(err)
	}
	held := s.usage.(*capped).owners.Lock(dirB) // a walk of the owner holds every directory it reads
	done := make(chan error, 1)
	go func() { done <- st.Commit() }()
	select {
	case <-done:
		held()
		t.Fatal("the staged bytes moved inside their owner's walk")
	case <-time.After(100 * time.Millisecond):
	}
	held()
	if err := <-done; err != nil {
		t.Fatal(err)
	}
	if _, err := s.FindByKind(ownedB, protocol.KindOriginal); err != nil {
		t.Fatalf("the upload is not in place once the walk let go: %v", err)
	}
}

// Two uploads of one owner exclude each other even when their snapshots of its projects differ: the
// project that sorted first was deleted between them, so no single directory names the owner.
func TestOwnerQuotaHoldsAcrossADeletedLeastProject(t *testing.T) {
	s := newOwnerStore(t, Quotas{PerOwner: 100})
	c := s.usage.(*capped)
	dirs := map[string]string{}
	for _, id := range []string{"p_del_1", "p_del_2", "p_del_3"} {
		dir, err := s.projectDir(id)
		if err != nil {
			t.Fatal(err)
		}
		if err := os.MkdirAll(dir, 0o755); err != nil {
			t.Fatal(err)
		}
		dirs[id] = dir
	}
	entered, release := make(chan struct{}), make(chan struct{})
	first := make(chan error, 1)
	go func() {
		before := []string{dirs["p_del_1"], dirs["p_del_2"], dirs["p_del_3"]}
		first <- c.commit(dirs["p_del_2"], protocol.KindOriginal, 60, before, func() error {
			close(entered)
			<-release
			return os.WriteFile(filepath.Join(dirs["p_del_2"], "original.png"), make([]byte, 60), 0o644)
		})
	}()
	<-entered
	second := make(chan error, 1)
	go func() {
		after := []string{dirs["p_del_2"], dirs["p_del_3"]} // p_del_1 is gone from the owner's list
		second <- c.commit(dirs["p_del_3"], protocol.KindOriginal, 60, after, func() error {
			return os.WriteFile(filepath.Join(dirs["p_del_3"], "original.png"), make([]byte, 60), 0o644)
		})
	}()
	select {
	case err := <-second:
		t.Fatalf("the second upload did not wait for the first's check and write: %v", err)
	case <-time.After(100 * time.Millisecond):
	}
	close(release)
	if err := <-first; err != nil {
		t.Fatal(err)
	}
	if err := <-second; !errors.Is(err, ErrQuotaExceeded) {
		t.Fatalf("60 B after the owner's 60 B under a 100 B quota: %v, want ErrQuotaExceeded", err)
	}
}
