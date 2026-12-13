package filestore

// Storage-quota accounting, kept apart from the byte moving: the store hands the meter each filesystem
// change together with how to measure it, and never touches a counter itself. With both quotas 0 the
// no-op meter is installed, so the unlimited case costs neither a lock nor a directory walk.

import (
	"io/fs"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"sync"
)

// usageMeter accounts the aggregate bytes held under the store root. A capped meter runs each change
// under its lock, measuring before and after, so two writes of one kind cannot both credit the old bytes.
type usageMeter interface {
	// ownedDirs asks owned for the owner's directories only when a per-owner quota needs them.
	ownedDirs(owned func() ([]string, error)) ([]string, error)
	// ownerKey names the lock a move of bytes inside dir takes; "" where no owner is counted.
	ownerKey(dir string, owned []string) string
	// commit runs swap, which replaces whatever (dir, kind) held with n new bytes; refused past a quota.
	// owned lists the directories of every project dir's owner holds (nil = no owner).
	commit(dir, kind string, n int64, owned []string, swap func() error) error
	// free runs remove, crediting what measure reports it freed; under owner's lock when it names one.
	free(owner string, measure func() int64, remove func() error) error
}

// unmetered is the quota-off meter: every write fits, nothing is counted.
type unmetered struct{}

func (unmetered) ownedDirs(func() ([]string, error)) ([]string, error) { return nil, nil }
func (unmetered) commit(_, _ string, _ int64, _ []string, swap func() error) error {
	return swap()
}
func (unmetered) free(_ string, _ func() int64, remove func() error) error { return remove() }
func (unmetered) ownerKey(string, []string) string                         { return "" }

// capped meters against the aggregate cap, one owner's cap, or both; a zero quota is no cap. An owner's
// directories are walked under their own locks alone, so the process-wide mu spans one directory read.
type capped struct {
	quota    int64
	perOwner int64
	owners   KeyLock // keyed by directory: a walk holds every one it reads, a move the one it moves in
	mu       sync.Mutex
	usage    int64 // total bytes under root, guarded by mu; kept only under an aggregate quota
}

// newCapped starts the counter by walking the root once; commit/free keep it current after that.
func newCapped(root string, q Quotas) (*capped, error) {
	c := &capped{quota: q.Total, perOwner: q.PerOwner}
	if q.Total > 0 {
		usage, err := dirSize(root)
		if err != nil {
			return nil, err
		}
		c.usage = usage
	}
	return c, nil
}

func (c *capped) ownedDirs(owned func() ([]string, error)) ([]string, error) {
	if c.perOwner <= 0 || owned == nil {
		return nil, nil
	}
	return owned()
}

func (c *capped) ownerKey(dir string, dirs []string) string {
	if len(dirs) == 0 {
		return ""
	}
	return dir
}

// lockOwned takes the lock of dir and of every directory in dirs, in one order so two walks cannot
// deadlock: two uploads of an owner exclude each other whichever of its projects has since gone.
func (c *capped) lockOwned(dir string, dirs []string) func() {
	keys := append([]string{dir}, dirs...)
	slices.Sort(keys)
	keys = slices.Compact(keys)
	unlocks := make([]func(), 0, len(keys))
	for _, key := range keys {
		unlocks = append(unlocks, c.owners.Lock(key))
	}
	return func() {
		for _, unlock := range unlocks {
			unlock()
		}
	}
}

func (c *capped) commit(dir, kind string, n int64, dirs []string, swap func() error) error {
	if len(dirs) > 0 {
		defer c.lockOwned(dir, dirs)()
		if ownedBytes(dir, dirs)+n-kindBytes(dir, kind) > c.perOwner {
			return ErrQuotaExceeded
		}
	}
	c.mu.Lock()
	defer c.mu.Unlock()
	before := kindBytes(dir, kind)
	if c.quota > 0 && c.usage+n-before > c.quota {
		return ErrQuotaExceeded
	}
	if err := swap(); err != nil {
		return err
	}
	c.usage += kindBytes(dir, kind) - before // exact even when a stale sibling could not be removed
	return nil
}

// A rename inside an owner's walk hides the file from the walk's directory read, so the owner's count
// comes up short by it: a move inside a directory waits for the walk that holds it.
func (c *capped) free(owner string, measure func() int64, remove func() error) error {
	if owner != "" {
		defer c.owners.Lock(owner)()
	}
	c.mu.Lock()
	defer c.mu.Unlock()
	before := measure()
	err := remove()
	c.usage -= before - measure()
	return err
}

// kindBytes sums the bytes currently held for kind (any extension) in dir.
func kindBytes(dir, kind string) int64 {
	var n int64
	if entries, err := os.ReadDir(dir); err == nil {
		for _, e := range entries {
			if strings.HasPrefix(e.Name(), kind+".") {
				if info, err := e.Info(); err == nil {
					n += info.Size()
				}
			}
		}
	}
	return n
}

// ownedBytes sums the committed bytes of dir and every directory in dirs, each once; an upload's temp
// file is not yet stored, so it counts against nobody.
func ownedBytes(dir string, dirs []string) int64 {
	seen := map[string]bool{}
	var n int64
	for _, d := range append([]string{dir}, dirs...) {
		if seen[d] {
			continue
		}
		seen[d] = true
		if entries, err := os.ReadDir(d); err == nil {
			for _, e := range entries {
				if e.IsDir() || strings.HasPrefix(e.Name(), tmpPrefix) {
					continue
				}
				if info, err := e.Info(); err == nil {
					n += info.Size()
				}
			}
		}
	}
	return n
}

// dirSize sums the sizes of every regular file under dir (0 when it does not exist).
func dirSize(dir string) (int64, error) {
	var n int64
	err := filepath.WalkDir(dir, func(_ string, d fs.DirEntry, err error) error {
		if err != nil || d.IsDir() {
			return err
		}
		info, err := d.Info()
		if err != nil {
			return err
		}
		n += info.Size()
		return nil
	})
	if os.IsNotExist(err) {
		return 0, nil
	}
	return n, err
}
