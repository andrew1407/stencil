package httpapi

import (
	"context"

	"stencil/server/internal/auth"
	"stencil/server/internal/protocol"
	"stencil/server/internal/service"
)

// ProjectStore is the project persistence the API composes its services over: only the service reads
// or writes through it, so a handler never meets the store's own types.
type ProjectStore = service.ProjectStore

// SessionStore issues and resolves sessions.
type SessionStore interface {
	auth.SessionResolver
	CreateSession(ctx context.Context, tokenHash []byte, label string, createdAt, expiresAt int64) (auth.Session, error)
	DeleteSession(ctx context.Context, id string) error
	DeleteAllSessions(ctx context.Context) (int, error)
}

// FileStore is the byte storage the API composes its services over. Nothing here holds a whole file in
// memory: reads go through FindByKind + OpenByRelPath, and PutStreamAs / StageStreamAs write the request
// body as it arrives.
type FileStore interface {
	service.UploadFiles
	service.ProjectFiles
}

// LLM proxies chat turns to the configured provider (llm-contract.md §6.3). nil means the proxy is
// disabled: /llm/info reports enabled=false and /llm/chat answers 503 llmDisabled.
type LLM interface {
	Chat(ctx context.Context, req protocol.LlmChatRequest) (protocol.LlmChatResponse, error)
	Model() string
}

// upstreamError is the llm package's classified-failure seam (*llm.UpstreamError): an error carrying a
// sanitized, client-safe reason for an upstream condition the user can act on.
type upstreamError interface {
	error
	ClientMessage() string
}
