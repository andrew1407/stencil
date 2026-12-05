package lint

import (
	"go/parser"
	"go/token"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

// httpapi is transport only (ARCHITECTURE.md, Rules): it reaches persistence through service, so none of
// its source imports these packages.
var storageOnlyThroughService = []string{"store", "filestore"}

// httpapiStorageAllowance is frozen: an httpapi file listed here may still import the storage packages it
// names. It only shrinks, and it is empty.
var httpapiStorageAllowance = map[string][]string{}

func TestHTTPAPIImportsNoStorage(t *testing.T) {
	dir := filepath.Join(repoRoot(t), "server", "internal", "httpapi")
	entries, err := os.ReadDir(dir)
	if err != nil {
		t.Fatal(err)
	}
	fset := token.NewFileSet()
	scanned := 0
	used := map[string]bool{}
	for _, e := range entries {
		name := e.Name()
		if e.IsDir() || !strings.HasSuffix(name, ".go") || strings.HasSuffix(name, "_test.go") {
			continue
		}
		f, err := parser.ParseFile(fset, filepath.Join(dir, name), nil, parser.ImportsOnly)
		if err != nil {
			t.Fatal(err)
		}
		scanned++
		for _, imp := range f.Imports {
			p, _ := strconv.Unquote(imp.Path.Value)
			for _, pkg := range storageOnlyThroughService {
				if p != modulePrefix+pkg {
					continue
				}
				if allowed(httpapiStorageAllowance[name], pkg) {
					used[name+"/"+pkg] = true
					continue
				}
				t.Errorf("httpapi/%s imports %s; a handler reaches storage through internal/service", name, pkg)
			}
		}
	}
	if scanned == 0 {
		t.Fatal("scanned no httpapi source; the walk lost its folder")
	}
	for name, pkgs := range httpapiStorageAllowance {
		for _, pkg := range pkgs {
			if !used[name+"/"+pkg] {
				t.Errorf("httpapi/%s no longer imports %s; drop it from the frozen allowance", name, pkg)
			}
		}
	}
}

func allowed(pkgs []string, pkg string) bool {
	for _, p := range pkgs {
		if p == pkg {
			return true
		}
	}
	return false
}
