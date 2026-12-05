package httpapi

import (
	_ "embed"
	"encoding/json"
	"errors"
	"net/http"
	"path"
	"strings"
	"time"

	"stencil/server/internal/auth"
	"stencil/server/internal/protocol"
	"stencil/server/internal/service"
	"stencil/server/internal/validate"
)

// handleGetFile streams a project file: original/result take their path from the project record, the
// filestore-only kinds (§9) from the filestore's own kind lookup. ServeContent gives Range for free.
func (a *API) handleGetFile(rw http.ResponseWriter, req *http.Request) {
	kind := req.PathValue("kind")
	if !protocol.IsFileKind(kind) {
		writeBadRequest(rw, msgUnknownFileKind)
		return
	}
	ctx, cancel := a.opCtx(req)
	defer cancel()
	f, rel, err := a.files.Open(ctx, req.PathValue("id"), kind)
	switch {
	case errors.Is(err, service.ErrNotFound):
		writeNotFound(rw, msgProjectNotFound)
		return
	case errors.Is(err, service.ErrNoFileOfKind):
		writeNotFound(rw, msgNoFileOfKind(kind))
		return
	case errors.Is(err, service.ErrFileMissing):
		writeNotFound(rw, msgFileMissing)
		return
	case errors.Is(err, service.ErrListFiles):
		writeInternalError(rw, msgListFiles)
		return
	case errors.Is(err, service.ErrReadFile):
		writeInternalError(rw, msgReadFile)
		return
	case err != nil:
		writeInternalError(rw, msgLoadProject)
		return
	}
	defer f.Close()
	rw.Header().Set("Content-Type", contentTypeForExt(path.Ext(rel)))
	// Client-uploaded bytes served from our own origin: pin the declared type, or a
	// browser may sniff an "image" as something scriptable and run it here.
	rw.Header().Set("X-Content-Type-Options", "nosniff")
	// The zero modtime suppresses Last-Modified/conditional handling, keeping
	// the response shape otherwise unchanged (plus Accept-Ranges).
	http.ServeContent(rw, req, "", time.Time{}, f)
}

// handlePutFile stores raw image bytes; the extension and (for originals) the pixel dimensions arrive as
// query params, since the server is codec-free and never decodes images — clients render and measure.
func (a *API) handlePutFile(rw http.ResponseWriter, req *http.Request) {
	id := req.PathValue("id")
	kind := req.PathValue("kind")
	if !protocol.IsFileKind(kind) {
		writeBadRequest(rw, msgUnknownFileKind)
		return
	}
	q := req.URL.Query()
	w, h, err := validate.ImageSize(q.Get("w"), q.Get("h"))
	if err != nil {
		writeBadRequest(rw, err.Error())
		return
	}
	put := service.FilePut{ID: id, Kind: kind, Ext: strings.TrimPrefix(q.Get("ext"), "."), W: w, H: h}
	if sess, ok := auth.SessionFromContext(req.Context()); ok {
		put.Writer = sess.ID
	}

	// The body streams straight to disk under the request's context; each store call takes its own op timeout.
	resp, err := a.files.Store(req.Context(), put, http.MaxBytesReader(rw, req.Body, a.deps.MaxBodyBytes))
	switch {
	case errors.Is(err, service.ErrNotFound):
		writeNotFound(rw, msgProjectNotFound)
		return
	case errors.Is(err, service.ErrRecordFile):
		writeInternalError(rw, msgRecordFile)
		return
	case err != nil:
		writeStoreFileErr(rw, err)
		return
	}
	writeJSON(rw, http.StatusCreated, resp)
}

// handleDeleteFile removes the bytes of a filestore-only kind (video/variantN/chat — §9); original/result
// belong to the project record and are rejected. An absent kind still answers 204, and no version bumps.
func (a *API) handleDeleteFile(rw http.ResponseWriter, req *http.Request) {
	id := req.PathValue("id")
	kind := req.PathValue("kind")
	if !protocol.IsFileKind(kind) {
		writeBadRequest(rw, msgUnknownFileKind)
		return
	}
	if !protocol.IsFilestoreOnlyKind(kind) {
		writeBadRequest(rw, msgKindGoesWithProject(kind))
		return
	}
	ctx, cancel := a.opCtx(req)
	defer cancel()
	switch err := a.files.Delete(ctx, id, kind); {
	case errors.Is(err, service.ErrNotFound):
		writeNotFound(rw, msgProjectNotFound)
	case errors.Is(err, service.ErrRemoveFile):
		writeInternalError(rw, msgDeleteFile)
	case err != nil:
		writeInternalError(rw, msgLoadProject)
	default:
		rw.WriteHeader(http.StatusNoContent)
	}
}

// writeStoreFileErr maps one failed upload onto its response.
func writeStoreFileErr(rw http.ResponseWriter, err error) {
	var unsafe service.ErrUnsafePath
	var tooBig *http.MaxBytesError
	switch {
	case errors.As(err, &tooBig):
		writeErr(rw, http.StatusRequestEntityTooLarge, protocol.CodeBadRequest, msgBodyTooLarge)
	case errors.Is(err, service.ErrEmpty):
		writeBadRequest(rw, msgEmptyBody)
	case errors.As(err, &unsafe):
		writeBadRequest(rw, msgRejectedPath)
	case errors.Is(err, service.ErrQuotaExceeded):
		// Any of the storage quotas: the server is full, not the request malformed.
		writeErr(rw, http.StatusInsufficientStorage, protocol.CodeInternal, msgQuotaExceeded)
	default:
		writeInternalError(rw, msgStoreFile)
	}
}

// A stored file's type, from common/config/mediaTypes.json `surfaces.server.image` (copy pinned by
// mediatypes_test.go): `mimeOverrides`, else image/<ext>; else octet-stream, so an SVG never runs.
//
//go:generate go run ../tools/syncassets ../../../common/config/mediaTypes.json assets/mediaTypes.json
//go:embed assets/mediaTypes.json
var mediaTypesAsset []byte

var servedTypes = loadServedTypes()

func loadServedTypes() map[string]string {
	var asset struct {
		MimeOverrides map[string]string `json:"mimeOverrides"`
		Surfaces      struct {
			Server struct {
				Image []string `json:"image"`
			} `json:"server"`
		} `json:"surfaces"`
	}
	if err := json.Unmarshal(mediaTypesAsset, &asset); err != nil || len(asset.Surfaces.Server.Image) == 0 {
		panic("httpapi: assets/mediaTypes.json has no surfaces.server.image list")
	}
	types := map[string]string{"json": "application/json"}
	for _, ext := range asset.Surfaces.Server.Image {
		types[ext] = "image/" + ext
		if t, ok := asset.MimeOverrides[ext]; ok {
			types[ext] = t
		}
	}
	return types
}

// contentTypeForExt maps a file extension to a content type without decoding.
func contentTypeForExt(ext string) string {
	if t, ok := servedTypes[strings.ToLower(strings.TrimPrefix(ext, "."))]; ok {
		return t
	}
	return "application/octet-stream"
}
