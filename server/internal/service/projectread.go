package service

// Project reads: one record with its layout, its metadata alone, and a keyset page of the list. They add
// no policy; they are here so a transport reaches projects through the service and never the store.

import (
	"context"

	"stencil/server/internal/protocol"
	"stencil/server/internal/store"
)

// ProjectPage bounds one List call; a zero Limit lists every project.
type ProjectPage = store.ProjectPage

// ProjectCursor is a position in the list order; its String is the opaque `?after=` token.
type ProjectCursor = store.ProjectCursor

// ParseProjectCursor reads an `?after=` token back; "" is the start of the list.
func ParseProjectCursor(s string) (ProjectCursor, error) { return store.ParseProjectCursor(s) }

// Get answers a project with its layout; a missing row is ErrNotFound.
func (s *ProjectService) Get(ctx context.Context, id string) (protocol.ProjectRecord, error) {
	return s.Projects.GetProject(ctx, id)
}

// Meta answers a project's record without its layout; a missing row is ErrNotFound.
func (s *ProjectService) Meta(ctx context.Context, id string) (protocol.ProjectRecord, error) {
	return s.Projects.GetProjectMeta(ctx, id)
}

// List answers one page of project metadata, newest first.
func (s *ProjectService) List(ctx context.Context, page ProjectPage) ([]protocol.ProjectRecord, error) {
	return s.Projects.ListProjects(ctx, page)
}
