package testutil

// The shared server corpus, common/fixtures/server/ (its _schema.md): the REST exchanges and the events
// feed every client re-declares, as the httpapi and hub walkers decode them (canon.Fixture reads the files).

import "encoding/json"

// CorpusRequest is one request a client builds. Auth is "token" (the default), "admin", "wrong" or "none".
type CorpusRequest struct {
	Method  string            `json:"method"`
	Path    string            `json:"path"`
	Query   map[string]string `json:"query"`
	Auth    string            `json:"auth"`
	Headers map[string]string `json:"headers"`
	JSON    json.RawMessage   `json:"json"`
	BodyHex string            `json:"bodyHex"`
}

// CorpusResponse is the answer the server gives it: a JSON body, raw bytes, or none at all.
type CorpusResponse struct {
	Status  int               `json:"status"`
	Headers map[string]string `json:"headers"`
	JSON    json.RawMessage   `json:"json"`
	BodyHex string            `json:"bodyHex"`
}

type CorpusStep struct {
	Request  CorpusRequest  `json:"request"`
	Response CorpusResponse `json:"response"`
}

// CorpusServer is a case's server configuration: PageSize is PROJECTS_PAGE_SIZE, LLM false runs no proxy.
type CorpusServer struct {
	PageSize int   `json:"pageSize"`
	LLM      *bool `json:"llm"`
}

type CorpusCase struct {
	Name   string       `json:"name"`
	Server CorpusServer `json:"server"`
	Steps  []CorpusStep `json:"steps"`
}

type CorpusFile struct {
	Ext     string `json:"ext"`
	BodyHex string `json:"bodyHex"`
}

type CorpusSeed struct {
	Record json.RawMessage       `json:"record"`
	Layout json.RawMessage       `json:"layout"`
	Files  map[string]CorpusFile `json:"files"`
}

// Exchanges is exchanges.json: every case starts from Seed, with Token a live session (Session) and Admin
// the ADMIN_TOKEN.
type Exchanges struct {
	Token   string `json:"token"`
	Admin   string `json:"admin"`
	Session struct {
		ID        string `json:"id"`
		ExpiresAt int64  `json:"expiresAt"`
	} `json:"session"`
	Seed  []CorpusSeed `json:"seed"`
	Cases []CorpusCase `json:"cases"`
}

type FeedFrame struct {
	Name  string          `json:"name"`
	From  string          `json:"from"`
	Hello json.RawMessage `json:"hello"`
	State string          `json:"state"` // the server state a hello refusal depends on; "" = none
	Frame json.RawMessage `json:"frame"`
}

// Feed is feed.json: the hellos the server takes, the notices it refuses or leaves with, and the event
// each named exchange case sends.
type Feed struct {
	Token   string      `json:"token"`
	Hellos  []FeedFrame `json:"hellos"`
	Notices []FeedFrame `json:"notices"`
	Events  []FeedFrame `json:"events"`
}
