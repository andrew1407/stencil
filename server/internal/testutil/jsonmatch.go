package testutil

import (
	"bytes"
	"encoding/json"
	"fmt"
	"reflect"
	"sort"
)

// MatchJSON compares got to want exactly: the same keys, the same array lengths, the same values; a key loose
// names only has to hold a value of the same JSON type. It answers one line per difference.
func MatchJSON(want, got []byte, loose func(key string) bool) []string {
	w, err := decodeJSON(want)
	if err != nil {
		return []string{"corpus JSON: " + err.Error()}
	}
	g, err := decodeJSON(got)
	if err != nil {
		return []string{fmt.Sprintf("body is no JSON (%v): %q", err, got)}
	}
	var diffs []string
	matchValue("$", w, g, loose, &diffs)
	return diffs
}

func decodeJSON(raw []byte) (any, error) {
	dec := json.NewDecoder(bytes.NewReader(raw))
	dec.UseNumber()
	var v any
	err := dec.Decode(&v)
	return v, err
}

func jsonType(v any) string {
	switch v.(type) {
	case nil:
		return "null"
	case map[string]any:
		return "object"
	case []any:
		return "array"
	case json.Number:
		return "number"
	default:
		return reflect.TypeOf(v).Kind().String()
	}
}

func matchValue(at string, want, got any, loose func(string) bool, diffs *[]string) {
	if jsonType(want) != jsonType(got) {
		*diffs = append(*diffs, fmt.Sprintf("%s: want %s %v, got %s %v", at, jsonType(want), want, jsonType(got), got))
		return
	}
	switch w := want.(type) {
	case map[string]any:
		g := got.(map[string]any)
		keys := make([]string, 0, len(w)+len(g))
		for k := range w {
			keys = append(keys, k)
		}
		for k := range g {
			if _, ok := w[k]; !ok {
				keys = append(keys, k)
			}
		}
		sort.Strings(keys)
		for _, k := range keys {
			wv, inW := w[k]
			gv, inG := g[k]
			switch {
			case !inG:
				*diffs = append(*diffs, fmt.Sprintf("%s.%s: missing", at, k))
			case !inW:
				*diffs = append(*diffs, fmt.Sprintf("%s.%s: unexpected %v", at, k, gv))
			case loose != nil && loose(k):
				if jsonType(wv) != jsonType(gv) {
					*diffs = append(*diffs, fmt.Sprintf("%s.%s: want a %s, got %v", at, k, jsonType(wv), gv))
				}
			default:
				matchValue(at+"."+k, wv, gv, loose, diffs)
			}
		}
	case []any:
		g := got.([]any)
		if len(w) != len(g) {
			*diffs = append(*diffs, fmt.Sprintf("%s: want %d elements, got %d", at, len(w), len(g)))
			return
		}
		for i := range w {
			matchValue(fmt.Sprintf("%s[%d]", at, i), w[i], g[i], loose, diffs)
		}
	default:
		if want != got {
			*diffs = append(*diffs, fmt.Sprintf("%s: want %v, got %v", at, want, got))
		}
	}
}
