package validate

// Per-field caps on project metadata. A field rides every feed event, Redis publish
// and list page, so each is bounded on its own rather than by the body cap alone.

import (
	_ "embed"
	"encoding/json"
	"errors"
	"regexp"
	"strconv"
	"unicode/utf8"

	"stencil/server/internal/protocol"
)

const (
	// MaxNameChars is the browser's validateName and the core's ProjectsStore::MAX_NAME_LENGTH.
	MaxNameChars = 80
	// MaxDescriptionChars bounds the free-text description.
	MaxDescriptionChars = 2000
	// MaxURLChars bounds source and resource, the provenance URLs.
	MaxURLChars = 2048
	// MaxKeywords and MaxKeywordChars bound the search keywords, count and each.
	MaxKeywords     = 32
	MaxKeywordChars = 64
	// MaxTokenLabelChars bounds the label POST /auth/token stores on the session.
	MaxTokenLabelChars = 200
	// MaxExpiryMs is Number.MAX_SAFE_INTEGER: the largest whole ms a client reading JSON as doubles holds exactly.
	MaxExpiryMs = 1<<53 - 1
)

// constantsAsset is a generated, gitignored copy of common/config/constants.json (fields_test.go pins it).
//
//go:generate go run ../tools/syncassets ../../../common/config/constants.json assets/constants.json
//go:embed assets/constants.json
var constantsAsset []byte

// MaxLayoutBytes bounds the opaque layout JSON a create or update stores: LIMITS.layoutBytesMax, the
// cap every surface reads a layout under; the storage quotas bound what one session writes in total.
var MaxLayoutBytes = layoutBytesMax()

func layoutBytesMax() int {
	var asset struct {
		Limits struct {
			LayoutBytesMax int `json:"layoutBytesMax"`
		} `json:"LIMITS"`
	}
	if err := json.Unmarshal(constantsAsset, &asset); err != nil || asset.Limits.LayoutBytesMax <= 0 {
		panic("validate: assets/constants.json has no LIMITS.layoutBytesMax")
	}
	return asset.Limits.LayoutBytesMax
}

// colorPattern is the one colour shape the clients write: "#rrggbb".
var colorPattern = regexp.MustCompile(`^#[0-9a-fA-F]{6}$`)

// Name refuses a project name past MaxNameChars; empty is allowed (the server names it).
func Name(name string) error { return capped("name", name, MaxNameChars) }

// TokenLabel refuses a session label past MaxTokenLabelChars.
func TokenLabel(label string) error { return capped("label", label, MaxTokenLabelChars) }

// CreateProject refuses a create whose metadata overruns a field cap.
func CreateProject(req protocol.CreateProjectRequest) error {
	return firstErr(
		Name(req.Name),
		capped("description", req.Description, MaxDescriptionChars),
		capped("source", req.Source, MaxURLChars),
		capped("resource", req.Resource, MaxURLChars),
		color("color", req.Color),
		color("blankColor", req.BlankColor),
		keywords(req.Keywords),
		imageSide("imageW", req.ImageW),
		imageSide("imageH", req.ImageH),
		layout(req.Layout),
		expiry(req.ExpiresAt),
	)
}

// UpdateProject refuses an update whose named fields overrun a cap; an absent field is unchanged.
func UpdateProject(req protocol.UpdateProjectRequest) error {
	errs := []error{Version(req.Version), layout(req.Layout)}
	if req.ExpiresAt != nil {
		errs = append(errs, expiry(*req.ExpiresAt))
	}
	if req.Name != nil {
		errs = append(errs, Name(*req.Name))
	}
	if req.Description != nil {
		errs = append(errs, capped("description", *req.Description, MaxDescriptionChars))
	}
	if req.Color != nil {
		errs = append(errs, color("color", *req.Color))
	}
	if req.BlankColor != nil {
		errs = append(errs, color("blankColor", *req.BlankColor))
	}
	if req.Keywords != nil {
		errs = append(errs, keywords(*req.Keywords))
	}
	return firstErr(errs...)
}

func capped(field, value string, maxChars int) error {
	if utf8.RuneCountInString(value) > maxChars {
		return errors.New(field + " must be at most " + strconv.Itoa(maxChars) + " characters")
	}
	return nil
}

func color(field, value string) error {
	if value != "" && !colorPattern.MatchString(value) {
		return errors.New(field + " must be #rrggbb")
	}
	return nil
}

func layout(raw []byte) error {
	if len(raw) > MaxLayoutBytes {
		return errors.New("layout must be at most " + strconv.Itoa(MaxLayoutBytes) + " bytes")
	}
	return nil
}

// expiry refuses a negative epoch, or one past MaxExpiryMs; 0 means "never".
func expiry(ms int64) error {
	if ms < 0 {
		return errors.New("expiresAt must not be negative")
	}
	if ms > MaxExpiryMs {
		return errors.New("expiresAt must be at most 2^53 - 1")
	}
	return nil
}

func keywords(list []string) error {
	if len(list) > MaxKeywords {
		return errors.New("keywords must be at most " + strconv.Itoa(MaxKeywords) + " entries")
	}
	for _, k := range list {
		if err := capped("keyword", k, MaxKeywordChars); err != nil {
			return err
		}
	}
	return nil
}

func firstErr(errs ...error) error {
	for _, err := range errs {
		if err != nil {
			return err
		}
	}
	return nil
}
