package service

// The store and filestore failures a caller branches on, named here so a transport needs neither
// package: each is the same value the lower layer returns, so errors.Is and errors.As still match.

import (
	"stencil/server/internal/filestore"
	"stencil/server/internal/store"
)

var (
	// ErrNotFound: the project (or session) is gone.
	ErrNotFound = store.ErrNotFound
	// ErrConflict: a write named a stale version.
	ErrConflict = store.ErrConflict
	// ErrEmpty: an upload carried no bytes.
	ErrEmpty = filestore.ErrEmpty
	// ErrQuotaExceeded: a write would pass a storage quota.
	ErrQuotaExceeded = filestore.ErrQuotaExceeded
)

// ErrUnsafePath: an id, kind or extension failed the filestore's path validation.
type ErrUnsafePath = filestore.ErrUnsafePath

// Charge names who a stored file is charged to; Staged is an upload held until it is committed.
type (
	Charge = filestore.Charge
	Staged = filestore.Staged
)

// DefaultOpTimeout bounds one store operation when the caller names none.
const DefaultOpTimeout = store.DefaultOpTimeout
