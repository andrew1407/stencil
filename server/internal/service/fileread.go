package service

// Reading and removing one stored file: which path a kind's bytes live at (the project row for a recorded
// kind, the filestore's own lookup for the rest), and the existence check a removal makes first.

import (
	"context"
	"errors"
	"fmt"
	"os"
	"sync"

	"stencil/server/internal/filestore"
	"stencil/server/internal/protocol"
)

var (
	// ErrNoFileOfKind: the project holds no file of the asked kind.
	ErrNoFileOfKind = errors.New("service: no file of that kind")
	// ErrFileMissing: the path the project names holds no bytes.
	ErrFileMissing = errors.New("service: the stored file is missing")
	// ErrListFiles: the filestore could not say where a kind's bytes are.
	ErrListFiles = errors.New("service: could not list the project's files")
	// ErrReadFile: the bytes are there but could not be opened.
	ErrReadFile = errors.New("service: could not read the stored file")
	// ErrRemoveFile: the bytes could not be removed.
	ErrRemoveFile = errors.New("service: could not remove the stored file")
)

// Open answers the open bytes of one kind of a project and their filestore-relative path. A missing
// project is store.ErrNotFound; a row that could not be read is that store error, unwrapped.
func (s *FileService) Open(ctx context.Context, id, kind string) (*os.File, string, error) {
	var (
		rec            protocol.ProjectRecord
		recErr, relErr error
		rel            string
		wg             sync.WaitGroup
	)
	// The row is read for every kind: a missing project must answer as such, so recErr outranks relErr.
	wg.Add(1)
	go func() {
		defer wg.Done()
		rec, recErr = s.Projects.GetProjectMeta(ctx, id)
	}()
	if protocol.IsFilestoreOnlyKind(kind) {
		rel, relErr = s.Files.FindByKind(id, kind)
	}
	wg.Wait()
	if recErr != nil {
		return nil, "", recErr
	}
	switch kind {
	case protocol.KindOriginal:
		rel = rec.OriginalPath
	case protocol.KindResult:
		rel = rec.ResultPath
	default:
		if relErr != nil && !errors.Is(relErr, filestore.ErrNotFound) {
			return nil, "", fmt.Errorf("%w: %v", ErrListFiles, relErr)
		}
	}
	if rel == "" {
		return nil, "", ErrNoFileOfKind
	}
	f, err := s.Files.OpenByRelPath(rel)
	if errors.Is(err, filestore.ErrNotFound) {
		return nil, "", ErrFileMissing
	}
	if err != nil {
		return nil, "", fmt.Errorf("%w: %v", ErrReadFile, err)
	}
	return f, rel, nil
}

// Delete removes a project's bytes of one kind after checking the project exists: store.ErrNotFound for
// an id that names no row, the store's own error when it could not say, ErrRemoveFile when removal failed.
func (s *FileService) Delete(ctx context.Context, id, kind string) error {
	if err := exists(ctx, s.Projects, id); err != nil {
		return err
	}
	if err := s.Remove(ctx, id, kind); err != nil {
		return fmt.Errorf("%w: %v", ErrRemoveFile, err)
	}
	return nil
}
