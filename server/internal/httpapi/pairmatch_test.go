package httpapi

import "fmt"

// matchPartial is routes.json's matcher (common/fixtures/pair/_schema.md): every key named must match,
// arrays element for element, and "$absent", "$string", "$number" stand for an absent key or any value of
// that type. "$token" names a pair-minted token, which no server answer carries.
func matchPartial(at string, want, got any) []string {
	switch w := want.(type) {
	case string:
		switch w {
		case "$string":
			if _, ok := got.(string); !ok {
				return []string{fmt.Sprintf("%s: want a string, got %v", at, got)}
			}
			return nil
		case "$number":
			if _, ok := got.(float64); !ok {
				return []string{fmt.Sprintf("%s: want a number, got %v", at, got)}
			}
			return nil
		}
	case map[string]any:
		g, ok := got.(map[string]any)
		if !ok {
			return []string{fmt.Sprintf("%s: want an object, got %v", at, got)}
		}
		var diffs []string
		for k, wv := range w {
			gv, present := g[k]
			if wv == "$absent" {
				if present {
					diffs = append(diffs, fmt.Sprintf("%s.%s: want absent, got %v", at, k, gv))
				}
				continue
			}
			if !present {
				diffs = append(diffs, fmt.Sprintf("%s.%s: missing", at, k))
				continue
			}
			diffs = append(diffs, matchPartial(at+"."+k, wv, gv)...)
		}
		return diffs
	case []any:
		g, ok := got.([]any)
		if !ok || len(g) != len(w) {
			return []string{fmt.Sprintf("%s: want %d elements, got %v", at, len(w), got)}
		}
		var diffs []string
		for i := range w {
			diffs = append(diffs, matchPartial(fmt.Sprintf("%s[%d]", at, i), w[i], g[i])...)
		}
		return diffs
	}
	if fmt.Sprint(want) != fmt.Sprint(got) {
		return []string{fmt.Sprintf("%s: want %v, got %v", at, want, got)}
	}
	return nil
}
