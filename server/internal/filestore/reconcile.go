package filestore

import (
	"context"
	"errors"
	"log"
	"os"
	"path/filepath"
	"strings"
	"time"

	"stencil/server/internal/validate"
)

// Reconciled counts what one Reconcile pass removed.
type Reconciled struct {
	Orphans int // project directories no row owns
	Temps   int // upload temp and staged files past their age
}

// Owners reports which of ids have a project row; one call answers a whole batch.
type Owners func(ctx context.Context, ids []string) (map[string]bool, error)

// reconcileBatch is how many directories one Owners call judges.
var reconcileBatch = 500

// Reconcile removes what a crash or a failed removal left behind: upload temp files older than tmpMaxAge,
// and every project directory owns reports has no row. A batch whose check fails is kept whole.
func (s *Store) Reconcile(ctx context.Context, owns Owners, tmpMaxAge time.Duration) (Reconciled, error) {
	var got Reconciled
	entries, err := os.ReadDir(filepath.Join(s.root, "projects"))
	if errors.Is(err, os.ErrNotExist) {
		return got, nil
	}
	if err != nil {
		return got, err
	}
	cutoff := time.Now().Add(-tmpMaxAge)
	var batch []string
	for i, e := range entries {
		if err := ctx.Err(); err != nil {
			return got, err
		}
		id := e.Name()
		if e.IsDir() && validate.ProjectID(id) { // the store only ever writes id-shaped directories
			if dir, err := s.projectDir(id); err == nil {
				got.Temps += s.dropStaleTemps(dir, cutoff)
				batch = append(batch, id)
			}
		}
		if len(batch) > 0 && (len(batch) == reconcileBatch || i == len(entries)-1) {
			got.Orphans += s.dropUnowned(ctx, owns, batch)
			batch = batch[:0]
		}
	}
	return got, nil
}

// dropUnowned removes every directory of ids no row owns, answering how many went.
func (s *Store) dropUnowned(ctx context.Context, owns Owners, ids []string) int {
	owned, err := owns(ctx, ids)
	if err != nil {
		log.Printf("filestore: reconcile %d dir(s) from %s: %v", len(ids), ids[0], err)
		return 0
	}
	n := 0
	for _, id := range ids {
		if owned[id] {
			continue
		}
		if err := s.Remove(id); err != nil {
			log.Printf("filestore: reconcile %s: %v", id, err)
			continue
		}
		n++
	}
	return n
}

// dropStaleTemps removes dir's upload temp and staged files last written before cutoff; a live upload's
// is newer.
func (s *Store) dropStaleTemps(dir string, cutoff time.Time) int {
	entries, err := os.ReadDir(dir)
	if err != nil {
		return 0
	}
	n := 0
	for _, e := range entries {
		info, err := e.Info()
		if err != nil || !(strings.HasPrefix(e.Name(), tmpPrefix) || isStaged(e.Name())) || !info.ModTime().Before(cutoff) {
			continue
		}
		tmp := filepath.Join(dir, e.Name())
		if err := s.usage.free("", func() int64 { return fileSize(tmp) }, func() error { return removeIfPresent(tmp) }); err != nil {
			log.Printf("filestore: stale temp %s: %v", tmp, err)
			continue
		}
		n++
	}
	return n
}
